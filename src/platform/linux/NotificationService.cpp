#include "platform/linux/NotificationService.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QStringList>
#include <QVariantMap>

namespace jellyfinqt::platform::linux_desktop {

NotificationService::NotificationService(QObject *parent)
    : QObject(parent)
{
}

void NotificationService::notify(const QString &summary, const QString &body, int timeoutMs)
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return;
    }

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"),
        QStringLiteral("Notify"));

    msg << QStringLiteral("JellyfinQt")
        << static_cast<uint>(0)
        << QStringLiteral("org.jellyfinqt.JellyfinQt")
        << summary
        << body
        << QStringList()
        << QVariantMap()
        << timeoutMs;

    bus.asyncCall(msg);
}

} // namespace jellyfinqt::platform::linux_desktop
