#include "ui/models/SettingsViewModel.hpp"

#include <utility>

namespace jellyfinqt::ui {

SettingsViewModel::SettingsViewModel(core::config::AppConfig &config,
                                     core::playback::PlaybackController &playbackController,
                                     core::cache::ImageCache &imageCache,
                                     core::cache::MetadataCache &metadataCache,
                                     QString idleInhibitorBackend,
                                     QString mprisBusName,
                                     QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_playback(playbackController)
    , m_imageCache(imageCache)
    , m_metadataCache(metadataCache)
    , m_idleInhibitorBackend(std::move(idleInhibitorBackend))
    , m_mprisBusName(std::move(mprisBusName))
{
}

bool SettingsViewModel::hardwareDecodingEnabled() const
{
    return m_config.hardwareDecodingEnabled();
}

int SettingsViewModel::maxStreamingBitrate() const
{
    return m_config.maxStreamingBitrate();
}

bool SettingsViewModel::inhibitIdleDuringPlayback() const
{
    return m_config.inhibitIdleDuringPlayback();
}

bool SettingsViewModel::discordRpcEnabled() const
{
    return m_config.discordRpcEnabled();
}

QString SettingsViewModel::discordClientId() const
{
    return m_config.discordClientId();
}

QString SettingsViewModel::imgurClientId() const
{
    return m_config.imgurClientId();
}

QString SettingsViewModel::discordStatus() const
{
    return m_discordStatus;
}

void SettingsViewModel::setDiscordStatus(const QString &status)
{
    if (m_discordStatus == status) {
        return;
    }
    m_discordStatus = status;
    emit discordStatusChanged();
}

QString SettingsViewModel::imageCacheSizeText() const
{
    return formatBytes(m_imageCache.totalDiskBytes());
}

QString SettingsViewModel::idleInhibitorBackend() const
{
    return m_idleInhibitorBackend;
}

QString SettingsViewModel::mprisBusName() const
{
    return m_mprisBusName;
}

QString SettingsViewModel::statusNotice() const
{
    return m_statusNotice;
}

void SettingsViewModel::setHardwareDecodingEnabled(bool enabled)
{
    if (m_config.hardwareDecodingEnabled() == enabled) {
        return;
    }
    m_config.setHardwareDecodingEnabled(enabled);
    m_config.save();
    m_playback.setHardwareDecodingEnabled(enabled);
    emit settingsChanged();
}

void SettingsViewModel::setMaxStreamingBitrate(int bitrate)
{
    if (m_config.maxStreamingBitrate() == bitrate || bitrate <= 0) {
        return;
    }
    m_config.setMaxStreamingBitrate(bitrate);
    m_config.save();
    m_playback.setMaxStreamingBitrate(bitrate);
    emit settingsChanged();
}

void SettingsViewModel::setInhibitIdleDuringPlayback(bool inhibit)
{
    if (m_config.inhibitIdleDuringPlayback() == inhibit) {
        return;
    }
    m_config.setInhibitIdleDuringPlayback(inhibit);
    m_config.save();
    emit settingsChanged();
    emit inhibitIdleDuringPlaybackChanged(inhibit);
}

void SettingsViewModel::setDiscordRpcEnabled(bool enabled)
{
    if (m_config.discordRpcEnabled() == enabled) {
        return;
    }
    m_config.setDiscordRpcEnabled(enabled);
    m_config.save();
    emit settingsChanged();
    emit discordRpcSettingsChanged();
}

void SettingsViewModel::setDiscordClientId(const QString &clientId)
{
    const QString previous = m_config.discordClientId();
    m_config.setDiscordClientId(clientId);
    if (m_config.discordClientId() == previous) {
        return;
    }
    m_config.save();
    m_statusNotice = QStringLiteral("Updated Discord Application ID.");
    emit settingsChanged();
    emit discordRpcSettingsChanged();
    emit statusNoticeChanged();
}

void SettingsViewModel::setImgurClientId(const QString &clientId)
{
    const QString previous = m_config.imgurClientId();
    m_config.setImgurClientId(clientId);
    if (m_config.imgurClientId() == previous) {
        return;
    }
    m_config.save();
    m_statusNotice = m_config.imgurClientId().isEmpty()
        ? QStringLiteral("Disabled Imgur cover uploads.")
        : QStringLiteral("Updated Imgur Client ID.");
    emit settingsChanged();
    emit discordRpcSettingsChanged();
    emit statusNoticeChanged();
}

void SettingsViewModel::clearImgurClientId()
{
    setImgurClientId({});
}

void SettingsViewModel::refreshStats()
{
    emit statsChanged();
}

void SettingsViewModel::clearImageCache()
{
    m_imageCache.clear();
    m_statusNotice = QStringLiteral("Cleared artwork cache.");
    emit statsChanged();
    emit statusNoticeChanged();
}

void SettingsViewModel::clearMetadataCache()
{
    m_metadataCache.clearAll();
    m_statusNotice = QStringLiteral("Cleared metadata cache.");
    emit statusNoticeChanged();
}

void SettingsViewModel::clearStatusNotice()
{
    if (m_statusNotice.isEmpty()) {
        return;
    }
    m_statusNotice.clear();
    emit statusNoticeChanged();
}

QString SettingsViewModel::formatBytes(qint64 bytes)
{
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    const double kib = static_cast<double>(bytes) / 1024.0;
    if (kib < 1024.0) {
        return QStringLiteral("%1 KiB").arg(kib, 0, 'f', 1);
    }
    const double mib = kib / 1024.0;
    return QStringLiteral("%1 MiB").arg(mib, 0, 'f', 1);
}

} // namespace jellyfinqt::ui
