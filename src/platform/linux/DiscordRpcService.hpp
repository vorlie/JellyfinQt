#pragma once

#include "core/cache/MetadataCache.hpp"
#include "core/config/AppConfig.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/playback/PlaybackController.hpp"

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QLocalSocket>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>

#include <cstdint>

namespace jellyfinqt::platform::linux_desktop {

class DiscordRpcService final : public QObject {
    Q_OBJECT

public:
    struct ActivitySnapshot {
        bool active = false;
        core::playback::PlaybackState state = core::playback::PlaybackState::Idle;
        QString mediaType;
        QString title;
        QString seriesName;
        int seasonNumber = 0;
        int episodeNumber = 0;
        int productionYear = 0;
        QString chapterTitle;
        QString artworkUrl;
        QString clientId;
        double positionSeconds = 0.0;
        double durationSeconds = 0.0;
    };

    explicit DiscordRpcService(core::playback::PlaybackController &controller,
                               core::jellyfin::JellyfinClient *jellyfinClient = nullptr,
                               core::cache::MetadataCache *metadataCache = nullptr,
                               QObject *parent = nullptr);
    ~DiscordRpcService() override;

    void setEnabled(bool enabled);
    bool isEnabled() const;

    void setClientId(const QString &clientId);
    QString clientId() const;

    void setImgurClientId(const QString &clientId);
    QString imgurClientId() const;

    bool isConnected() const;
    QString statusText() const;

    void setSocketPathsOverride(const QStringList &paths);
    void setImgurUploadUrlOverride(const QUrl &url);
    void shutdown();

    static QByteArray encodeFrame(std::uint32_t opcode, const QJsonObject &payload);
    static QJsonObject buildActivityObject(const ActivitySnapshot &snapshot, qint64 nowEpochSeconds);

signals:
    void statusChanged();

private slots:
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(QLocalSocket::LocalSocketError error);
    void onSocketReadyRead();
    void onReconnectTimer();
    void flushActivityUpdate();

private:
    void scheduleActivityUpdate();
    void tryConnectNext();
    void closeSocket();
    void sendHandshake();
    void sendSetActivity(const QJsonObject &activity, bool flushSync = false);
    void clearActivity(bool flushSync = false);
    void handleIncomingFrame(std::uint32_t opcode, const QByteArray &payload);
    QString resolveCoverUrl(const QString &cacheKey, const QString &localCoverUrl);
    void uploadCoverToImgur(const QString &cacheKey, const QString &localCoverUrl);
    QStringList candidateSocketPaths() const;
    ActivitySnapshot captureSnapshot() const;

    core::playback::PlaybackController &m_controller;
    core::jellyfin::JellyfinClient *m_jellyfinClient = nullptr;
    core::cache::MetadataCache *m_metadataCache = nullptr;

    QLocalSocket m_socket;
    QNetworkAccessManager m_nam;
    QTimer m_reconnectTimer;
    QTimer m_debounceTimer;

    bool m_enabled = false;
    bool m_handshakeSent = false;
    bool m_ready = false;
    bool m_shuttingDown = false;
    QString m_clientId = QString::fromLatin1(core::config::AppConfig::kDefaultDiscordClientId);
    QString m_imgurClientId;
    QUrl m_imgurUploadUrl = QUrl(QStringLiteral("https://api.imgur.com/3/image"));
    QStringList m_socketPathsOverride;
    QStringList m_probeQueue;
    QByteArray m_readBuffer;

    QHash<QString, QString> m_imgurUrlCache;
    QSet<QString> m_inFlightUploads;
    QSet<QString> m_failedUploads;
};

} // namespace jellyfinqt::platform::linux_desktop
