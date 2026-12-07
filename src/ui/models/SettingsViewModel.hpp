#pragma once

#include "core/cache/ImageCache.hpp"
#include "core/cache/MetadataCache.hpp"
#include "core/config/AppConfig.hpp"
#include "core/playback/PlaybackController.hpp"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace jellyfinqt::ui {

class SettingsViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by AppViewModel")

    Q_PROPERTY(bool hardwareDecodingEnabled READ hardwareDecodingEnabled NOTIFY settingsChanged)
    Q_PROPERTY(int maxStreamingBitrate READ maxStreamingBitrate NOTIFY settingsChanged)
    Q_PROPERTY(bool inhibitIdleDuringPlayback READ inhibitIdleDuringPlayback NOTIFY settingsChanged)
    Q_PROPERTY(bool discordRpcEnabled READ discordRpcEnabled NOTIFY settingsChanged)
    Q_PROPERTY(QString discordClientId READ discordClientId NOTIFY settingsChanged)
    Q_PROPERTY(QString imgurClientId READ imgurClientId NOTIFY settingsChanged)
    Q_PROPERTY(QString discordStatus READ discordStatus NOTIFY discordStatusChanged)
    Q_PROPERTY(QString imageCacheSizeText READ imageCacheSizeText NOTIFY statsChanged)
    Q_PROPERTY(QString idleInhibitorBackend READ idleInhibitorBackend CONSTANT)
    Q_PROPERTY(QString mprisBusName READ mprisBusName CONSTANT)
    Q_PROPERTY(QString statusNotice READ statusNotice NOTIFY statusNoticeChanged)

public:
    SettingsViewModel(core::config::AppConfig &config,
                      core::playback::PlaybackController &playbackController,
                      core::cache::ImageCache &imageCache,
                      core::cache::MetadataCache &metadataCache,
                      QString idleInhibitorBackend,
                      QString mprisBusName,
                      QObject *parent = nullptr);

    bool hardwareDecodingEnabled() const;
    int maxStreamingBitrate() const;
    bool inhibitIdleDuringPlayback() const;
    bool discordRpcEnabled() const;
    QString discordClientId() const;
    QString imgurClientId() const;
    QString discordStatus() const;
    void setDiscordStatus(const QString &status);
    QString imageCacheSizeText() const;
    QString idleInhibitorBackend() const;
    QString mprisBusName() const;
    QString statusNotice() const;

    Q_INVOKABLE void setHardwareDecodingEnabled(bool enabled);
    Q_INVOKABLE void setMaxStreamingBitrate(int bitrate);
    Q_INVOKABLE void setInhibitIdleDuringPlayback(bool inhibit);
    Q_INVOKABLE void setDiscordRpcEnabled(bool enabled);
    Q_INVOKABLE void setDiscordClientId(const QString &clientId);
    Q_INVOKABLE void setImgurClientId(const QString &clientId);
    Q_INVOKABLE void clearImgurClientId();
    Q_INVOKABLE void refreshStats();
    Q_INVOKABLE void clearImageCache();
    Q_INVOKABLE void clearMetadataCache();
    Q_INVOKABLE void clearStatusNotice();

signals:
    void settingsChanged();
    void inhibitIdleDuringPlaybackChanged(bool inhibit);
    void discordRpcSettingsChanged();
    void discordStatusChanged();
    void statsChanged();
    void statusNoticeChanged();

private:
    static QString formatBytes(qint64 bytes);

    core::config::AppConfig &m_config;
    core::playback::PlaybackController &m_playback;
    core::cache::ImageCache &m_imageCache;
    core::cache::MetadataCache &m_metadataCache;
    QString m_idleInhibitorBackend;
    QString m_mprisBusName;
    QString m_discordStatus = QStringLiteral("Disabled");
    QString m_statusNotice;
};

} // namespace jellyfinqt::ui
