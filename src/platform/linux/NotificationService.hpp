#pragma once

#include <QObject>
#include <QString>

namespace jellyfinqt::platform::linux_desktop {

class NotificationService final : public QObject {
    Q_OBJECT

public:
    explicit NotificationService(QObject *parent = nullptr);

    void notify(const QString &summary, const QString &body, int timeoutMs = 4000);
};

} // namespace jellyfinqt::platform::linux_desktop
