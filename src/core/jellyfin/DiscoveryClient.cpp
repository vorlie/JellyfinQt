#include "core/jellyfin/DiscoveryClient.hpp"

#include <QJsonDocument>
#include <QJsonObject>

namespace jellyfinqt::core::jellyfin {

DiscoveryClient::DiscoveryClient(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    connect(&m_socket, &QUdpSocket::readyRead, this, &DiscoveryClient::onReadyRead);
    connect(&m_timer, &QTimer::timeout, this, &DiscoveryClient::onTimeout);
}

void DiscoveryClient::discover(int timeoutMs, const QHostAddress &targetAddress, std::uint16_t targetPort)
{
    cancel();

    m_servers.clear();
    m_seenIds.clear();

    if (!m_socket.bind(QHostAddress::AnyIPv4, 0, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        emit errorOccurred(m_socket.errorString());
        emit finished({});
        return;
    }

    m_running = true;
    static const QByteArray probe("Who is JellyfinServer?");
    const qint64 sent = m_socket.writeDatagram(probe, targetAddress, targetPort);
    if (sent < 0) {
        const QString err = m_socket.errorString();
        cancel();
        emit errorOccurred(err);
        emit finished({});
        return;
    }

    m_timer.start(timeoutMs > 0 ? timeoutMs : kDefaultTimeoutMs);
}

void DiscoveryClient::cancel()
{
    m_timer.stop();
    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.close();
    }
    m_running = false;
}

bool DiscoveryClient::isRunning() const
{
    return m_running;
}

void DiscoveryClient::onReadyRead()
{
    while (m_socket.hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(static_cast<qsizetype>(m_socket.pendingDatagramSize()));
        QHostAddress sender;
        quint16 senderPort = 0;
        const qint64 bytesRead = m_socket.readDatagram(datagram.data(), datagram.size(), &sender, &senderPort);
        if (bytesRead <= 0) {
            continue;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(datagram);
        if (!doc.isObject()) {
            continue;
        }

        DiscoveredServer server = DiscoveredServer::fromJson(doc.object());
        if (server.address.isEmpty() && !sender.isNull()) {
            server.address = QStringLiteral("http://%1:8096").arg(sender.toString());
        }

        const QString dedupKey = server.id.isEmpty() ? server.address : server.id;
        if (dedupKey.isEmpty() || m_seenIds.contains(dedupKey)) {
            continue;
        }

        m_seenIds.insert(dedupKey);
        m_servers.push_back(server);
        emit serverDiscovered(server);
    }
}

void DiscoveryClient::onTimeout()
{
    const auto results = m_servers;
    cancel();
    emit finished(results);
}

} // namespace jellyfinqt::core::jellyfin
