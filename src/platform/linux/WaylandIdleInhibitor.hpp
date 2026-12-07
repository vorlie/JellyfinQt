#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QWindow>

struct wl_display;
struct wl_registry;
struct zwp_idle_inhibit_manager_v1;
struct zwp_idle_inhibitor_v1;

namespace jellyfinqt::platform::linux_desktop {

class WaylandIdleInhibitor final : public QObject {
    Q_OBJECT

public:
    explicit WaylandIdleInhibitor(QObject *parent = nullptr);
    ~WaylandIdleInhibitor() override;

    WaylandIdleInhibitor(const WaylandIdleInhibitor &) = delete;
    WaylandIdleInhibitor &operator=(const WaylandIdleInhibitor &) = delete;

    void setWindow(QWindow *window);
    void setInhibited(bool inhibited);

    bool isInhibited() const;
    QString backendName() const;

private:
    void initWaylandRegistry();
    void updateInhibitor();
    void acquireWaylandInhibitor();
    void releaseWaylandInhibitor();
    void acquireDbusInhibitor();
    void releaseDbusInhibitor();

    static void handleRegistryGlobal(void *data,
                                     wl_registry *registry,
                                     uint32_t name,
                                     const char *interface,
                                     uint32_t version);
    static void handleRegistryRemove(void *data, wl_registry *registry, uint32_t name);

    QPointer<QWindow> m_window;
    bool m_requested = false;
    bool m_inhibited = false;

    wl_display *m_display = nullptr;
    wl_registry *m_registry = nullptr;
    zwp_idle_inhibit_manager_v1 *m_idleManager = nullptr;
    uint32_t m_idleManagerName = 0;
    zwp_idle_inhibitor_v1 *m_inhibitor = nullptr;

    uint32_t m_dbusCookie = 0;
    bool m_dbusActive = false;
};

} // namespace jellyfinqt::platform::linux_desktop
