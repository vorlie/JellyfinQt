#pragma once

#include "core/jellyfin/JellyfinTypes.hpp"

#include <QHostAddress>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QUdpSocket>
#include <QVector>

#include <cstdint>

namespace jellyfinqt::core::jellyfin {

class DiscoveryClient final : public QObject {
    Q_OBJECT

public:
    static constexpr std::uint16_t kDefaultDiscoveryPort = 7359;
    static constexpr int kDefaultTimeoutMs = 1500;

    explicit DiscoveryClient(QObject *parent = nullptr);

    void discover(int timeoutMs = kDefaultTimeoutMs,
                  const QHostAddress &targetAddress = QHostAddress::Broadcast,
                  std::uint16_t targetPort = kDefaultDiscoveryPort);
    void cancel();
    bool isRunning() const;

signals:
    void serverDiscovered(const jellyfinqt::core::jellyfin::DiscoveredServer &server);
    void finished(const QVector<jellyfinqt::core::jellyfin::DiscoveredServer> &servers);
    void errorOccurred(const QString &message);

private slots:
    void onReadyRead();
    void onTimeout();

private:
    QUdpSocket m_socket;
    QTimer m_timer;
    QVector<DiscoveredServer> m_servers;
    QSet<QString> m_seenIds;
    bool m_running = false;
};

} // namespace jellyfinqt::core::jellyfin
