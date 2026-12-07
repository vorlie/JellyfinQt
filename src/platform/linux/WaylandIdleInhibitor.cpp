#include "platform/linux/WaylandIdleInhibitor.hpp"
#include "idle-inhibit-unstable-v1-client-protocol.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QGuiApplication>
#include <qguiapplication_platform.h>
#include <qpa/qplatformwindow_p.h>

#include <wayland-client.h>

#include <cstring>

namespace jellyfinqt::platform::linux_desktop {

WaylandIdleInhibitor::WaylandIdleInhibitor(QObject *parent)
    : QObject(parent)
{
    initWaylandRegistry();
}

WaylandIdleInhibitor::~WaylandIdleInhibitor()
{
    setInhibited(false);
    if (m_idleManager) {
        zwp_idle_inhibit_manager_v1_destroy(m_idleManager);
        m_idleManager = nullptr;
    }
    if (m_registry) {
        wl_registry_destroy(m_registry);
        m_registry = nullptr;
    }
}

void WaylandIdleInhibitor::handleRegistryGlobal(void *data,
                                                wl_registry *registry,
                                                uint32_t name,
                                                const char *interface,
                                                uint32_t version)
{
    auto *self = static_cast<WaylandIdleInhibitor *>(data);
    if (interface && std::strcmp(interface, zwp_idle_inhibit_manager_v1_interface.name) == 0) {
        self->m_idleManager = static_cast<zwp_idle_inhibit_manager_v1 *>(
            wl_registry_bind(registry, name, &zwp_idle_inhibit_manager_v1_interface, qMin<uint32_t>(version, 1)));
        self->m_idleManagerName = name;
    }
}

void WaylandIdleInhibitor::handleRegistryRemove(void *data, wl_registry *, uint32_t name)
{
    auto *self = static_cast<WaylandIdleInhibitor *>(data);
    if (self->m_idleManager && self->m_idleManagerName == name) {
        self->releaseWaylandInhibitor();
        zwp_idle_inhibit_manager_v1_destroy(self->m_idleManager);
        self->m_idleManager = nullptr;
        self->m_idleManagerName = 0;
    }
}

void WaylandIdleInhibitor::initWaylandRegistry()
{
    if (!qGuiApp) {
        return;
    }
    if (auto *waylandApp = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()) {
        m_display = waylandApp->display();
        if (m_display) {
            m_registry = wl_display_get_registry(m_display);
            if (m_registry) {
                static const wl_registry_listener kListener = {
                    &WaylandIdleInhibitor::handleRegistryGlobal,
                    &WaylandIdleInhibitor::handleRegistryRemove,
                };
                wl_registry_add_listener(m_registry, &kListener, this);
                wl_display_roundtrip(m_display);
            }
        }
    }
}

void WaylandIdleInhibitor::setWindow(QWindow *window)
{
    if (m_window == window) {
        return;
    }
    releaseWaylandInhibitor();
    m_window = window;
    updateInhibitor();
}

void WaylandIdleInhibitor::setInhibited(bool inhibited)
{
    if (m_requested == inhibited) {
        return;
    }
    m_requested = inhibited;
    updateInhibitor();
}

bool WaylandIdleInhibitor::isInhibited() const
{
    return m_inhibited;
}

QString WaylandIdleInhibitor::backendName() const
{
    if (m_idleManager) {
        return QStringLiteral("wayland-idle-inhibit");
    }
    if (QDBusConnection::sessionBus().isConnected()) {
        return QStringLiteral("dbus-screensaver");
    }
    return QStringLiteral("none");
}

void WaylandIdleInhibitor::updateInhibitor()
{
    if (!m_requested) {
        releaseWaylandInhibitor();
        releaseDbusInhibitor();
        m_inhibited = false;
        return;
    }

    if (m_idleManager && m_window) {
        acquireWaylandInhibitor();
        if (m_inhibitor) {
            releaseDbusInhibitor();
            m_inhibited = true;
            return;
        }
    }

    acquireDbusInhibitor();
    m_inhibited = m_dbusActive;
}

void WaylandIdleInhibitor::acquireWaylandInhibitor()
{
    if (m_inhibitor || !m_idleManager || !m_window) {
        return;
    }
    auto *waylandWin = m_window->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
    if (!waylandWin) {
        return;
    }
    wl_surface *surface = waylandWin->surface();
    if (!surface) {
        return;
    }
    m_inhibitor = zwp_idle_inhibit_manager_v1_create_inhibitor(m_idleManager, surface);
    if (m_display) {
        wl_display_flush(m_display);
    }
}

void WaylandIdleInhibitor::releaseWaylandInhibitor()
{
    if (!m_inhibitor) {
        return;
    }
    zwp_idle_inhibitor_v1_destroy(m_inhibitor);
    m_inhibitor = nullptr;
    if (m_display) {
        wl_display_flush(m_display);
    }
}

void WaylandIdleInhibitor::acquireDbusInhibitor()
{
    if (m_dbusActive || !QDBusConnection::sessionBus().isConnected()) {
        return;
    }
    QDBusInterface iface(QStringLiteral("org.freedesktop.ScreenSaver"),
                         QStringLiteral("/org/freedesktop/ScreenSaver"),
                         QStringLiteral("org.freedesktop.ScreenSaver"),
                         QDBusConnection::sessionBus());
    if (!iface.isValid()) {
        return;
    }
    const QDBusReply<uint32_t> reply = iface.call(
        QStringLiteral("Inhibit"),
        QStringLiteral("JellyfinQt"),
        QStringLiteral("Playing media"));
    if (reply.isValid()) {
        m_dbusCookie = reply.value();
        m_dbusActive = true;
    }
}

void WaylandIdleInhibitor::releaseDbusInhibitor()
{
    if (!m_dbusActive || !QDBusConnection::sessionBus().isConnected()) {
        m_dbusActive = false;
        return;
    }
    QDBusInterface iface(QStringLiteral("org.freedesktop.ScreenSaver"),
                         QStringLiteral("/org/freedesktop/ScreenSaver"),
                         QStringLiteral("org.freedesktop.ScreenSaver"),
                         QDBusConnection::sessionBus());
    if (iface.isValid()) {
        iface.call(QStringLiteral("UnInhibit"), m_dbusCookie);
    }
    m_dbusCookie = 0;
    m_dbusActive = false;
}

} // namespace jellyfinqt::platform::linux_desktop
