#pragma once

#include <QByteArray>
#include <QHash>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTcpServer>
#include <QVector>

#include <cstdint>

class QTcpSocket;

namespace jellyfinqt::tests {

struct RecordedRequest {
    QString method;
    QString path;
    QString query;
    QMap<QString, QString> headers;
    QByteArray body;
};

class MockJellyfinServer final : public QObject {
    Q_OBJECT

public:
    explicit MockJellyfinServer(QObject *parent = nullptr);
    ~MockJellyfinServer() override;

    bool start();
    void stop();
    std::uint16_t port() const;
    QString baseUrl() const;

    void setServerId(const QString &id);
    void setServerName(const QString &name);
    void setServerVersion(const QString &version);
    void setQuickConnectEnabled(bool enabled);
    void setQuickConnectAuthorized(bool authorized);
    void setValidPassword(const QString &username, const QString &password);
    void setValidToken(const QString &token, const QString &userId, const QString &username);
    void setForceTranscode(bool forceTranscode);

    const QVector<RecordedRequest> &requests() const;
    void clearRequests();

private slots:
    void onNewConnection();

private:
    void handleSocketData(QTcpSocket *socket);
    void dispatchRequest(QTcpSocket *socket, const RecordedRequest &req);
    static void writeJsonResponse(QTcpSocket *socket, int statusCode, const QByteArray &body);
    static void writeBytesResponse(QTcpSocket *socket,
                                   int statusCode,
                                   const QByteArray &contentType,
                                   const QByteArray &body);
    static void writeStatusResponse(QTcpSocket *socket, int statusCode, const QByteArray &body = {});
    static QString extractMediaBrowserToken(const QString &authHeader);

    QTcpServer m_server;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QVector<RecordedRequest> m_requests;

    QString m_serverId = QStringLiteral("srv-local-123");
    QString m_serverName = QStringLiteral("Test Jellyfin");
    QString m_serverVersion = QStringLiteral("10.11.0");
    bool m_quickConnectEnabled = true;
    bool m_quickConnectAuthorized = false;
    QString m_quickConnectSecret = QStringLiteral("qc-secret-xyz");
    QString m_quickConnectCode = QStringLiteral("482910");

    QString m_validUsername = QStringLiteral("alice");
    QString m_validPassword = QStringLiteral("secret");
    QString m_activeToken = QStringLiteral("tok-initial-999");
    QString m_activeUserId = QStringLiteral("user-alice-001");

    QSet<QString> m_playedItems;
    QSet<QString> m_favoriteItems;
    bool m_forceTranscode = false;
};

} // namespace jellyfinqt::tests
