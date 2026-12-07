#pragma once

#include <QString>
#include <QVector>

#include <optional>

namespace jellyfinqt::core::config {

struct SavedServer {
    QString id;
    QString name;
    QString url;
    QString lastUserId;
    QString lastUsername;
};

class AppConfig {
public:
    static constexpr int kDefaultMaxStreamingBitrate = 120'000'000;
    static constexpr auto kDefaultDiscordClientId = "1275858198590394378";

    AppConfig();
    explicit AppConfig(QString configDirPath);

    bool load();
    bool save() const;

    QString configFilePath() const;
    QString deviceId() const;

    const QVector<SavedServer> &savedServers() const;
    std::optional<SavedServer> findServer(const QString &serverId) const;
    void upsertServer(const SavedServer &server);
    bool removeServer(const QString &serverId);

    QString activeServerId() const;
    void setActiveServerId(const QString &serverId);

    bool hardwareDecodingEnabled() const;
    void setHardwareDecodingEnabled(bool enabled);

    int maxStreamingBitrate() const;
    void setMaxStreamingBitrate(int bitrate);

    bool inhibitIdleDuringPlayback() const;
    void setInhibitIdleDuringPlayback(bool inhibit);

    bool discordRpcEnabled() const;
    void setDiscordRpcEnabled(bool enabled);

    QString discordClientId() const;
    void setDiscordClientId(const QString &clientId);

    QString imgurClientId() const;
    void setImgurClientId(const QString &clientId);

private:
    QString m_configDirPath;
    QString m_deviceId;
    QString m_activeServerId;
    QVector<SavedServer> m_servers;

    bool m_hardwareDecodingEnabled = true;
    int m_maxStreamingBitrate = kDefaultMaxStreamingBitrate;
    bool m_inhibitIdleDuringPlayback = true;
    bool m_discordRpcEnabled = true;
    QString m_discordClientId = QString::fromLatin1(kDefaultDiscordClientId);
    QString m_imgurClientId;

    static QString generateDeviceId();
};

} // namespace jellyfinqt::core::config
