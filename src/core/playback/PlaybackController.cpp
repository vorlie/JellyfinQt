#include "core/playback/PlaybackController.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <utility>

namespace jellyfinqt::core::playback {

namespace {

QString normalizePrefString(const QString &value)
{
    return value.trimmed().toLower();
}

QString streamPrefTitle(const jellyfin::MediaStreamSummary &stream)
{
    return !stream.title.isEmpty() ? stream.title : stream.displayTitle;
}

struct SavedAudioPreference {
    QString language;
    QString title;
    QString codec;
    bool isDefault = false;
    bool isForced = false;

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("language"), language);
        obj.insert(QStringLiteral("title"), title);
        obj.insert(QStringLiteral("codec"), codec);
        obj.insert(QStringLiteral("isDefault"), isDefault);
        obj.insert(QStringLiteral("isForced"), isForced);
        return obj;
    }

    static SavedAudioPreference fromJson(const QJsonObject &obj)
    {
        SavedAudioPreference pref;
        pref.language = obj.value(QStringLiteral("language")).toString();
        pref.title = obj.value(QStringLiteral("title")).toString();
        pref.codec = obj.value(QStringLiteral("codec")).toString();
        pref.isDefault = obj.value(QStringLiteral("isDefault")).toBool(false);
        pref.isForced = obj.value(QStringLiteral("isForced")).toBool(false);
        return pref;
    }
};

struct SavedSubtitlePreference {
    bool disabled = false;
    QString language;
    QString title;
    QString codec;
    bool isDefault = false;
    bool isForced = false;
    bool isExternal = false;

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("disabled"), disabled);
        obj.insert(QStringLiteral("language"), language);
        obj.insert(QStringLiteral("title"), title);
        obj.insert(QStringLiteral("codec"), codec);
        obj.insert(QStringLiteral("isDefault"), isDefault);
        obj.insert(QStringLiteral("isForced"), isForced);
        obj.insert(QStringLiteral("isExternal"), isExternal);
        return obj;
    }

    static SavedSubtitlePreference fromJson(const QJsonObject &obj)
    {
        SavedSubtitlePreference pref;
        pref.disabled = obj.value(QStringLiteral("disabled")).toBool(false);
        pref.language = obj.value(QStringLiteral("language")).toString();
        pref.title = obj.value(QStringLiteral("title")).toString();
        pref.codec = obj.value(QStringLiteral("codec")).toString();
        pref.isDefault = obj.value(QStringLiteral("isDefault")).toBool(false);
        pref.isForced = obj.value(QStringLiteral("isForced")).toBool(false);
        pref.isExternal = obj.value(QStringLiteral("isExternal")).toBool(false);
        return pref;
    }
};

QJsonObject readTrackPreferencesJson(const cache::MetadataCache *cache, const QString &key)
{
    if (!cache || !cache->isOpen() || key.isEmpty()) {
        return {};
    }
    const auto payload = cache->get(key);
    if (!payload.has_value()) {
        return {};
    }
    const QJsonDocument doc = QJsonDocument::fromJson(*payload);
    return doc.isObject() ? doc.object() : QJsonObject{};
}

void writeTrackPreferencesJson(cache::MetadataCache *cache, const QString &key, const QJsonObject &obj)
{
    if (!cache || !cache->isOpen() || key.isEmpty()) {
        return;
    }
    cache->put(key, QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

} // namespace

PlaybackController::PlaybackController(jellyfin::JellyfinClient &client,
                                       IPlaybackBackend &backend,
                                       cache::MetadataCache *metadataCache,
                                       QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_backend(backend)
    , m_metadataCache(metadataCache)
{
    m_progressTimer.setInterval(kDefaultProgressIntervalMs);
    connect(&m_progressTimer, &QTimer::timeout, this, &PlaybackController::onProgressTimerTick);

    connect(&m_backend, &IPlaybackBackend::stateChanged, this, &PlaybackController::onBackendStateChanged);
    connect(&m_backend, &IPlaybackBackend::positionChanged, this, &PlaybackController::onBackendPositionChanged);
    connect(&m_backend, &IPlaybackBackend::durationChanged, this, &PlaybackController::onBackendDurationChanged);
    connect(&m_backend, &IPlaybackBackend::volumeChanged, this, &PlaybackController::volumeChanged);
    connect(&m_backend, &IPlaybackBackend::mutedChanged, this, &PlaybackController::mutedChanged);
    connect(&m_backend, &IPlaybackBackend::tracksChanged, this, &PlaybackController::onBackendTracksChanged);
    connect(&m_backend, &IPlaybackBackend::chaptersChanged, this, &PlaybackController::onBackendChaptersChanged);
    connect(&m_backend, &IPlaybackBackend::activeAudioTrackChanged,
            this, [this](int) { emit activeTracksChanged(); });
    connect(&m_backend, &IPlaybackBackend::activeSubtitleTrackChanged,
            this, [this](int) { emit activeTracksChanged(); });
    connect(&m_backend, &IPlaybackBackend::hwdecActiveChanged, this, &PlaybackController::hwdecActiveChanged);
    connect(&m_backend, &IPlaybackBackend::playbackEnded, this, &PlaybackController::onBackendEnded);
    connect(&m_backend, &IPlaybackBackend::errorOccurred, this, &PlaybackController::onBackendError);
}

void PlaybackController::setProgressIntervalMs(int intervalMs)
{
    m_progressTimer.setInterval(intervalMs > 50 ? intervalMs : 50);
}

void PlaybackController::setMaxStreamingBitrate(int bitrate)
{
    m_maxStreamingBitrate = bitrate > 0 ? bitrate : kDefaultMaxStreamingBitrate;
}

void PlaybackController::playItem(const QString &itemId, jellyfin::JellyfinTicks startTicks)
{
    const QString targetItemId = itemId;
    if (targetItemId.isEmpty()) {
        return;
    }

    const bool wasActive = m_active;
    if (m_active) {
        finishSession(false, true);
    }

    const int gen = ++m_sessionGeneration;
    m_itemId = targetItemId;
    m_seriesId.clear();
    m_title.clear();
    m_subtitle.clear();
    m_mediaType.clear();
    m_seriesName.clear();
    m_seasonNumber = 0;
    m_episodeNumber = 0;
    m_productionYear = 0;
    m_artworkUrl.clear();
    m_coverArtworkUrl.clear();
    m_coverCacheKey.clear();
    m_playSessionId.clear();
    m_playMethod = QStringLiteral("DirectPlay");
    m_source = {};
    m_startReported = false;
    m_stopping = false;
    m_positionSeconds = startTicks.toSeconds();
    m_durationSeconds = 0.0;
    m_lastError.clear();
    m_audioTracks.clear();
    m_subtitleTracks.clear();
    m_jellyfinChapters.clear();
    m_chapters.clear();
    m_currentChapterIndex = -1;
    m_previousEpisodeId.clear();
    m_nextEpisodeId.clear();
    m_previousEpisodeLabel.clear();
    m_nextEpisodeLabel.clear();

    m_active = true;
    if (!wasActive) {
        emit activeChanged(true);
    }
    emit metadataChanged();
    emit chaptersChanged();
    emit currentChapterChanged(-1);
    emit adjacentEpisodesChanged();
    emit errorOccurred({});
    emit positionChanged(m_positionSeconds);

    m_client.fetchItemDetail(targetItemId, [this, gen, targetItemId, startTicks](auto detailRes) {
        if (gen != m_sessionGeneration || !m_active) {
            return;
        }
        if (detailRes.ok()) {
            const auto &item = detailRes.value();
            m_seriesId = item.seriesId;
            m_title = item.name;
            m_mediaType = item.type;
            m_seriesName = item.seriesName;
            m_seasonNumber = item.parentIndexNumber;
            m_episodeNumber = item.indexNumber;
            m_productionYear = item.productionYear;
            if (item.type == QLatin1String("Episode")) {
                QString code;
                if (item.parentIndexNumber > 0 && item.indexNumber > 0) {
                    code = QStringLiteral("S%1:E%2")
                               .arg(item.parentIndexNumber, 2, 10, QLatin1Char('0'))
                               .arg(item.indexNumber, 2, 10, QLatin1Char('0'));
                }
                if (!item.seriesName.isEmpty() && !code.isEmpty()) {
                    m_subtitle = QStringLiteral("%1 · %2").arg(item.seriesName, code);
                } else {
                    m_subtitle = item.seriesName;
                }
            } else if (item.productionYear > 0) {
                m_subtitle = QString::number(item.productionYear);
            }
            if (item.runTimeTicks.value > 0) {
                m_durationSeconds = item.runTimeTicks.toSeconds();
                emit durationChanged(m_durationSeconds);
            }
            if (!item.primaryImageTag.isEmpty()) {
                m_artworkUrl = m_client.buildImageUrl(item.id, QStringLiteral("Primary"),
                                                      item.primaryImageTag, 500).toString();
            } else if (!item.seriesId.isEmpty() && !item.seriesPrimaryImageTag.isEmpty()) {
                m_artworkUrl = m_client.buildImageUrl(item.seriesId, QStringLiteral("Primary"),
                                                      item.seriesPrimaryImageTag, 500).toString();
            }

            if (item.type == QLatin1String("Episode") && !item.seriesId.isEmpty()) {
                m_coverArtworkUrl = m_client.buildImageUrl(item.seriesId, QStringLiteral("Primary"),
                                                           item.seriesPrimaryImageTag, 500).toString();
                m_coverCacheKey = QStringLiteral("%1|%2").arg(
                    item.seriesId,
                    item.seriesPrimaryImageTag.isEmpty() ? QStringLiteral("default") : item.seriesPrimaryImageTag);
            } else if (!item.id.isEmpty()) {
                m_coverArtworkUrl = m_client.buildImageUrl(item.id, QStringLiteral("Primary"),
                                                           item.primaryImageTag, 500).toString();
                m_coverCacheKey = QStringLiteral("%1|%2").arg(
                    item.id,
                    item.primaryImageTag.isEmpty() ? QStringLiteral("default") : item.primaryImageTag);
            }

            m_jellyfinChapters.clear();
            m_jellyfinChapters.reserve(item.chapters.size());
            for (qsizetype i = 0; i < item.chapters.size(); ++i) {
                const auto &ch = item.chapters.at(i);
                PlaybackChapter pc;
                pc.index = static_cast<int>(i);
                pc.title = ch.name;
                pc.startSeconds = ch.startPositionTicks.toSeconds();
                m_jellyfinChapters.push_back(std::move(pc));
            }
            rebuildChapters();
            emit metadataChanged();

            if (item.type == QLatin1String("Episode") && !item.seriesId.isEmpty()) {
                fetchSeriesEpisodesIfNeeded(item.seriesId, gen);
            } else {
                m_cachedSeriesId.clear();
                m_seriesEpisodes.clear();
                emit adjacentEpisodesChanged();
            }
        }

        requestPlaybackPlan(targetItemId, {}, startTicks, std::nullopt, std::nullopt);
    });
}

void PlaybackController::requestPlaybackPlan(const QString &itemId,
                                             const QString &mediaSourceId,
                                             jellyfin::JellyfinTicks startTicks,
                                             std::optional<int> audioIndex,
                                             std::optional<int> subtitleIndex)
{
    const int gen = m_sessionGeneration;
    m_client.fetchPlaybackInfo(
        itemId, mediaSourceId, startTicks, audioIndex, subtitleIndex, m_maxStreamingBitrate,
        [this, gen, startTicks](auto res) {
            if (gen != m_sessionGeneration || !m_active) {
                return;
            }
            if (!res.ok()) {
                m_lastError = res.error().message;
                emit errorOccurred(m_lastError);
                return;
            }
            if (res.value().mediaSources.isEmpty()) {
                m_lastError = QStringLiteral("No playable media sources returned by Jellyfin.");
                emit errorOccurred(m_lastError);
                return;
            }
            startStreamFromSource(res.value(), res.value().mediaSources.first(), startTicks);
        });
}

void PlaybackController::startStreamFromSource(const jellyfin::PlaybackInfoResponse &info,
                                               const jellyfin::MediaSourceInfo &source,
                                               jellyfin::JellyfinTicks startTicks)
{
    m_playSessionId = info.playSessionId;
    m_source = source;
    m_startReported = false;

    if (m_durationSeconds <= 0.0 && source.runTimeTicks.value > 0) {
        m_durationSeconds = source.runTimeTicks.toSeconds();
        emit durationChanged(m_durationSeconds);
    }

    QUrl streamUrl;
    if (source.supportsDirectPlay) {
        m_playMethod = QStringLiteral("DirectPlay");
        streamUrl = m_client.buildDirectPlayUrl(m_itemId, source.id, source.eTag);
    } else if (source.supportsDirectStream && !source.transcodingUrl.isEmpty()) {
        m_playMethod = QStringLiteral("DirectStream");
        streamUrl = m_client.resolveServerUrl(source.transcodingUrl);
    } else if (source.supportsTranscoding && !source.transcodingUrl.isEmpty()) {
        m_playMethod = QStringLiteral("Transcode");
        streamUrl = m_client.resolveServerUrl(source.transcodingUrl);
    } else if (!source.transcodingUrl.isEmpty()) {
        m_playMethod = QStringLiteral("Transcode");
        streamUrl = m_client.resolveServerUrl(source.transcodingUrl);
    }

    if (!streamUrl.isValid()) {
        m_lastError = QStringLiteral("Server did not return a playable stream URL.");
        emit errorOccurred(m_lastError);
        return;
    }

    MediaLoadRequest req;
    req.url = streamUrl;
    req.httpHeaders = {
        QStringLiteral("Authorization: ") + m_client.buildAuthorizationHeaderValue(true),
    };
    req.startSeconds = startTicks.toSeconds();

    // Map saved preferences or Jellyfin default stream indices to 1-based mpv track IDs for DirectPlay.
    if (m_playMethod == QLatin1String("DirectPlay")) {
        applyInitialTrackSelection(source, req);
    }

    emit metadataChanged();
    m_backend.load(req);
}

void PlaybackController::togglePause()
{
    m_backend.togglePause();
}

void PlaybackController::stop()
{
    if (!m_active) {
        return;
    }
    finishSession(false);
}

void PlaybackController::seekAbsolute(double seconds)
{
    m_backend.seekAbsolute(seconds);
    m_positionSeconds = qMax(0.0, seconds);
    emit positionChanged(m_positionSeconds);
    updateCurrentChapter();
    emit seeked(m_positionSeconds);
    if (m_startReported) {
        sendPlaybackReport(QStringLiteral("progress"), QStringLiteral("timeupdate"));
    }
}

void PlaybackController::seekRelative(double deltaSeconds)
{
    const double prevPos = m_positionSeconds;
    m_backend.seekRelative(deltaSeconds);
    if (m_positionSeconds == prevPos && deltaSeconds != 0.0) {
        m_positionSeconds = qMax(0.0, prevPos + deltaSeconds);
        emit positionChanged(m_positionSeconds);
        updateCurrentChapter();
    }
    emit seeked(m_positionSeconds);
    if (m_startReported) {
        sendPlaybackReport(QStringLiteral("progress"), QStringLiteral("timeupdate"));
    }
}

void PlaybackController::setVolume(int volume)
{
    m_backend.setVolume(volume);
}

void PlaybackController::toggleMute()
{
    m_backend.setMuted(!m_backend.isMuted());
}

void PlaybackController::selectAudioTrack(int trackId)
{
    saveAudioTrackPreference(trackId);

    if (m_playMethod == QLatin1String("DirectPlay")) {
        m_backend.setAudioTrack(trackId);
        return;
    }

    // In Transcode mode, renegotiate PlaybackInfo with the selected Jellyfin audio index.
    std::optional<int> jfAudioIdx;
    for (const auto &t : m_audioTracks) {
        if (t.mpvId == trackId && t.jellyfinIndex >= 0) {
            jfAudioIdx = t.jellyfinIndex;
            break;
        }
    }
    if (!jfAudioIdx.has_value()) {
        m_backend.setAudioTrack(trackId);
        return;
    }

    const QString oldSessionId = m_playSessionId;
    m_progressTimer.stop();
    if (!oldSessionId.isEmpty()) {
        m_client.stopActiveEncodings(oldSessionId, [](auto) {});
    }
    requestPlaybackPlan(m_itemId, m_source.id,
                        jellyfin::JellyfinTicks::fromSeconds(m_positionSeconds),
                        jfAudioIdx, currentJellyfinSubtitleIndex());
}

void PlaybackController::selectSubtitleTrack(int trackId)
{
    saveSubtitleTrackPreference(trackId);
    m_backend.setSubtitleTrack(trackId);
}

void PlaybackController::addLocalSubtitle(const QUrl &fileUrl)
{
    if (!m_active || !fileUrl.isValid()) {
        return;
    }
    m_backend.addExternalSubtitle(fileUrl);
}

void PlaybackController::seekToChapter(int index)
{
    if (!m_active || index < 0 || index >= m_chapters.size()) {
        return;
    }
    seekAbsolute(m_chapters.at(index).startSeconds);
}

void PlaybackController::nextChapter()
{
    if (!m_active || m_chapters.isEmpty()) {
        return;
    }
    const int nextIdx = m_currentChapterIndex + 1;
    if (nextIdx >= 0 && nextIdx < m_chapters.size()) {
        seekToChapter(nextIdx);
    }
}

void PlaybackController::previousChapter()
{
    if (!m_active || m_chapters.isEmpty()) {
        return;
    }
    if (m_currentChapterIndex >= 0 && m_currentChapterIndex < m_chapters.size()) {
        const double currentStart = m_chapters.at(m_currentChapterIndex).startSeconds;
        if (m_positionSeconds - currentStart > 3.0) {
            seekAbsolute(currentStart);
            return;
        }
        if (m_currentChapterIndex > 0) {
            seekToChapter(m_currentChapterIndex - 1);
            return;
        }
    }
    seekAbsolute(0.0);
}

void PlaybackController::playPreviousEpisode()
{
    if (!m_active || m_previousEpisodeId.isEmpty()) {
        return;
    }
    const QString targetId = m_previousEpisodeId;
    playItem(targetId, jellyfin::JellyfinTicks{0});
}

void PlaybackController::playNextEpisode()
{
    if (!m_active || m_nextEpisodeId.isEmpty()) {
        return;
    }
    const QString targetId = m_nextEpisodeId;
    playItem(targetId, jellyfin::JellyfinTicks{0});
}

void PlaybackController::setHardwareDecodingEnabled(bool enabled)
{
    m_backend.setHardwareDecodingEnabled(enabled);
}

bool PlaybackController::isActive() const
{
    return m_active;
}

QString PlaybackController::itemId() const
{
    return m_itemId;
}

QString PlaybackController::seriesId() const
{
    return m_seriesId;
}

QString PlaybackController::title() const
{
    return m_title;
}

QString PlaybackController::subtitle() const
{
    return m_subtitle;
}

QString PlaybackController::mediaType() const
{
    return m_mediaType;
}

QString PlaybackController::seriesName() const
{
    return m_seriesName;
}

int PlaybackController::seasonNumber() const
{
    return m_seasonNumber;
}

int PlaybackController::episodeNumber() const
{
    return m_episodeNumber;
}

int PlaybackController::productionYear() const
{
    return m_productionYear;
}

QString PlaybackController::artworkUrl() const
{
    return m_artworkUrl;
}

QString PlaybackController::coverArtworkUrl() const
{
    return m_coverArtworkUrl;
}

QString PlaybackController::coverCacheKey() const
{
    return m_coverCacheKey;
}

QString PlaybackController::playMethod() const
{
    return m_playMethod;
}

PlaybackState PlaybackController::state() const
{
    return m_backend.state();
}

double PlaybackController::positionSeconds() const
{
    return m_positionSeconds;
}

double PlaybackController::durationSeconds() const
{
    return m_durationSeconds;
}

int PlaybackController::volume() const
{
    return m_backend.volume();
}

bool PlaybackController::isMuted() const
{
    return m_backend.isMuted();
}

QString PlaybackController::hwdecActive() const
{
    return m_backend.hwdecActive();
}

QString PlaybackController::lastError() const
{
    return m_lastError;
}

QVector<PlaybackTrack> PlaybackController::audioTracks() const
{
    return m_audioTracks;
}

QVector<PlaybackTrack> PlaybackController::subtitleTracks() const
{
    return m_subtitleTracks;
}

int PlaybackController::activeAudioTrackId() const
{
    return m_backend.activeAudioTrack();
}

int PlaybackController::activeSubtitleTrackId() const
{
    return m_backend.activeSubtitleTrack();
}

QVector<PlaybackChapter> PlaybackController::chapters() const
{
    return m_chapters;
}

int PlaybackController::currentChapterIndex() const
{
    return m_currentChapterIndex;
}

QString PlaybackController::currentChapterTitle() const
{
    if (m_currentChapterIndex >= 0 && m_currentChapterIndex < m_chapters.size()) {
        return m_chapters.at(m_currentChapterIndex).title;
    }
    return {};
}

bool PlaybackController::hasPreviousEpisode() const
{
    return !m_previousEpisodeId.isEmpty();
}

bool PlaybackController::hasNextEpisode() const
{
    return !m_nextEpisodeId.isEmpty();
}

QString PlaybackController::previousEpisodeLabel() const
{
    return m_previousEpisodeLabel;
}

QString PlaybackController::nextEpisodeLabel() const
{
    return m_nextEpisodeLabel;
}

void PlaybackController::onBackendStateChanged(PlaybackState newState)
{
    if (!m_active) {
        return;
    }
    emit stateChanged(newState);

    if (newState == PlaybackState::Playing) {
        if (!m_startReported) {
            m_startReported = true;
            sendPlaybackReport(QStringLiteral("start"));
        } else {
            sendPlaybackReport(QStringLiteral("progress"), QStringLiteral("unpause"));
        }
        if (!m_progressTimer.isActive()) {
            m_progressTimer.start();
        }
    } else if (newState == PlaybackState::Paused) {
        if (m_startReported) {
            sendPlaybackReport(QStringLiteral("progress"), QStringLiteral("pause"));
        }
    }
}

void PlaybackController::onBackendPositionChanged(double seconds)
{
    if (!m_active) {
        return;
    }
    m_positionSeconds = seconds;
    emit positionChanged(m_positionSeconds);
    updateCurrentChapter();
}

void PlaybackController::onBackendDurationChanged(double seconds)
{
    if (!m_active || seconds <= 0.0) {
        return;
    }
    m_durationSeconds = seconds;
    emit durationChanged(m_durationSeconds);
}

void PlaybackController::onBackendTracksChanged()
{
    rebuildTrackLists();
    emit tracksChanged();
    emit activeTracksChanged();
}

void PlaybackController::onBackendChaptersChanged()
{
    if (!m_active) {
        return;
    }
    rebuildChapters();
}

void PlaybackController::onBackendEnded(bool reachedEof)
{
    if (!m_active || m_stopping) {
        return;
    }
    if (reachedEof && m_durationSeconds > 0.0) {
        m_positionSeconds = m_durationSeconds;
    }
    finishSession(reachedEof);
}

void PlaybackController::onBackendError(const QString &message)
{
    if (!m_active) {
        return;
    }
    m_lastError = message;
    emit errorOccurred(m_lastError);
}

void PlaybackController::onProgressTimerTick()
{
    if (!m_active || !m_startReported) {
        return;
    }
    sendPlaybackReport(QStringLiteral("progress"), QStringLiteral("timeupdate"));
}

void PlaybackController::sendPlaybackReport(const QString &kind, const QString &eventName)
{
    if (m_itemId.isEmpty()) {
        return;
    }
    const jellyfin::PlaybackReportInfo info = buildReportInfo(eventName);
    if (kind == QLatin1String("start")) {
        m_client.reportPlaybackStart(info, [](auto) {});
    } else if (kind == QLatin1String("stopped")) {
        m_client.reportPlaybackStopped(info, [](auto) {});
    } else {
        m_client.reportPlaybackProgress(info, [](auto) {});
    }
}

jellyfin::PlaybackReportInfo PlaybackController::buildReportInfo(const QString &eventName) const
{
    jellyfin::PlaybackReportInfo info;
    info.itemId = m_itemId;
    info.mediaSourceId = m_source.id.isEmpty() ? m_itemId : m_source.id;
    info.playSessionId = m_playSessionId;
    info.playMethod = m_playMethod;
    info.positionTicks = jellyfin::JellyfinTicks::fromSeconds(m_positionSeconds);
    info.isPaused = (m_backend.state() == PlaybackState::Paused);
    info.isMuted = m_backend.isMuted();
    info.volumeLevel = m_backend.volume();
    info.audioStreamIndex = currentJellyfinAudioIndex();
    info.subtitleStreamIndex = currentJellyfinSubtitleIndex();
    info.canSeek = true;
    info.eventName = eventName;
    return info;
}

void PlaybackController::finishSession(bool /*reachedEof*/, bool keepPlayerActive)
{
    if (!m_active || m_stopping) {
        return;
    }
    m_stopping = true;
    ++m_sessionGeneration;
    m_progressTimer.stop();

    const QString stoppedItemId = m_itemId;
    const QString sessionIdToStop = m_playSessionId;
    const bool shouldStopTranscode = (m_playMethod != QLatin1String("DirectPlay")) && !sessionIdToStop.isEmpty();

    if (m_startReported) {
        sendPlaybackReport(QStringLiteral("stopped"));
    }
    if (shouldStopTranscode) {
        m_client.stopActiveEncodings(sessionIdToStop, [](auto) {});
    }

    m_backend.stop();
    m_startReported = false;
    m_stopping = false;
    m_itemId.clear();
    m_seriesId.clear();
    m_artworkUrl.clear();
    m_coverArtworkUrl.clear();
    m_coverCacheKey.clear();
    m_mediaType.clear();
    m_seriesName.clear();
    m_seasonNumber = 0;
    m_episodeNumber = 0;
    m_productionYear = 0;
    m_playSessionId.clear();
    m_audioTracks.clear();
    m_subtitleTracks.clear();
    m_jellyfinChapters.clear();
    m_chapters.clear();
    m_currentChapterIndex = -1;
    m_previousEpisodeId.clear();
    m_nextEpisodeId.clear();
    m_previousEpisodeLabel.clear();
    m_nextEpisodeLabel.clear();

    if (!keepPlayerActive) {
        m_active = false;
        m_cachedSeriesId.clear();
        m_seriesEpisodes.clear();
    }

    emit tracksChanged();
    emit activeTracksChanged();
    emit chaptersChanged();
    emit currentChapterChanged(-1);
    emit adjacentEpisodesChanged();
    if (!keepPlayerActive) {
        emit activeChanged(false);
        emit playbackStopped(stoppedItemId);
    }
}

void PlaybackController::rebuildTrackLists()
{
    m_audioTracks.clear();
    m_subtitleTracks.clear();

    QVector<int> jfAudioIndices;
    QVector<int> jfSubIndices;
    for (const auto &stream : m_source.mediaStreams) {
        if (stream.type == QLatin1String("Audio")) {
            jfAudioIndices.push_back(stream.index);
        } else if (stream.type == QLatin1String("Subtitle") && !stream.isExternal) {
            jfSubIndices.push_back(stream.index);
        }
    }

    int audioOrd = 0;
    int subOrd = 0;
    for (PlaybackTrack track : m_backend.tracks()) {
        if (track.type == QLatin1String("audio")) {
            if (track.jellyfinIndex < 0 && audioOrd < jfAudioIndices.size()) {
                track.jellyfinIndex = jfAudioIndices.at(audioOrd);
            }
            ++audioOrd;
            m_audioTracks.push_back(std::move(track));
        } else if (track.type == QLatin1String("sub")) {
            if (track.jellyfinIndex < 0 && !track.isExternal && subOrd < jfSubIndices.size()) {
                track.jellyfinIndex = jfSubIndices.at(subOrd);
            }
            ++subOrd;
            m_subtitleTracks.push_back(std::move(track));
        }
    }
}

void PlaybackController::rebuildChapters()
{
    QVector<PlaybackChapter> next = m_backend.chapters();
    if (next.isEmpty()) {
        next = m_jellyfinChapters;
    } else if (!m_jellyfinChapters.isEmpty()) {
        for (auto &ch : next) {
            if (!ch.title.trimmed().isEmpty()) {
                continue;
            }
            for (const auto &jf : m_jellyfinChapters) {
                if (!jf.title.trimmed().isEmpty() && std::abs(jf.startSeconds - ch.startSeconds) <= 2.0) {
                    ch.title = jf.title;
                    break;
                }
            }
        }
    }

    std::stable_sort(next.begin(), next.end(), [](const PlaybackChapter &a, const PlaybackChapter &b) {
        return a.startSeconds < b.startSeconds;
    });

    for (int i = 0; i < next.size(); ++i) {
        next[i].index = i;
        if (next[i].title.trimmed().isEmpty()) {
            next[i].title = QStringLiteral("Chapter %1").arg(i + 1);
        }
    }

    m_chapters = std::move(next);
    emit chaptersChanged();
    updateCurrentChapter();
}

void PlaybackController::updateCurrentChapter()
{
    int nextIndex = -1;
    for (int i = 0; i < m_chapters.size(); ++i) {
        if (m_chapters.at(i).startSeconds <= m_positionSeconds + 0.5) {
            nextIndex = i;
        } else {
            break;
        }
    }
    if (m_currentChapterIndex != nextIndex) {
        m_currentChapterIndex = nextIndex;
        emit currentChapterChanged(m_currentChapterIndex);
    }
}

void PlaybackController::fetchSeriesEpisodesIfNeeded(const QString &seriesId, int generation)
{
    if (seriesId.isEmpty()) {
        return;
    }
    if (m_cachedSeriesId == seriesId && !m_seriesEpisodes.isEmpty()) {
        updateAdjacentEpisodes();
        return;
    }

    m_client.fetchEpisodes(seriesId, {}, [this, seriesId, generation](auto res) {
        if (generation != m_sessionGeneration || !m_active || m_seriesId != seriesId) {
            return;
        }
        if (!res.ok()) {
            return;
        }
        m_cachedSeriesId = seriesId;
        m_seriesEpisodes = res.value();
        updateAdjacentEpisodes();
    });
}

void PlaybackController::updateAdjacentEpisodes()
{
    QString prevId;
    QString nextId;
    QString prevLabel;
    QString nextLabel;

    if (m_cachedSeriesId == m_seriesId && !m_seriesEpisodes.isEmpty()) {
        for (qsizetype i = 0; i < m_seriesEpisodes.size(); ++i) {
            if (m_seriesEpisodes.at(i).id == m_itemId) {
                if (i > 0) {
                    const auto &prevEp = m_seriesEpisodes.at(i - 1);
                    prevId = prevEp.id;
                    prevLabel = formatEpisodeLabel(prevEp);
                }
                if (i + 1 < m_seriesEpisodes.size()) {
                    const auto &nextEp = m_seriesEpisodes.at(i + 1);
                    nextId = nextEp.id;
                    nextLabel = formatEpisodeLabel(nextEp);
                }
                break;
            }
        }
    }

    if (m_previousEpisodeId != prevId
        || m_nextEpisodeId != nextId
        || m_previousEpisodeLabel != prevLabel
        || m_nextEpisodeLabel != nextLabel) {
        m_previousEpisodeId = std::move(prevId);
        m_nextEpisodeId = std::move(nextId);
        m_previousEpisodeLabel = std::move(prevLabel);
        m_nextEpisodeLabel = std::move(nextLabel);
        emit adjacentEpisodesChanged();
    }
}

QString PlaybackController::formatEpisodeLabel(const jellyfin::MediaItem &episode)
{
    QString code;
    if (episode.parentIndexNumber > 0 && episode.indexNumber > 0) {
        code = QStringLiteral("S%1E%2")
                   .arg(episode.parentIndexNumber, 2, 10, QLatin1Char('0'))
                   .arg(episode.indexNumber, 2, 10, QLatin1Char('0'));
    } else if (episode.indexNumber > 0) {
        code = QStringLiteral("E%1").arg(episode.indexNumber, 2, 10, QLatin1Char('0'));
    }
    if (!code.isEmpty() && !episode.name.isEmpty()) {
        return QStringLiteral("%1 · %2").arg(code, episode.name);
    }
    if (!code.isEmpty()) {
        return code;
    }
    return episode.name;
}

std::optional<int> PlaybackController::currentJellyfinAudioIndex() const
{
    const int activeId = m_backend.activeAudioTrack();
    for (const auto &t : m_audioTracks) {
        if (t.mpvId == activeId && t.jellyfinIndex >= 0) {
            return t.jellyfinIndex;
        }
    }
    return m_source.defaultAudioStreamIndex;
}

std::optional<int> PlaybackController::currentJellyfinSubtitleIndex() const
{
    const int activeId = m_backend.activeSubtitleTrack();
    if (activeId < 0) {
        return -1;
    }
    for (const auto &t : m_subtitleTracks) {
        if (t.mpvId == activeId && t.jellyfinIndex >= 0) {
            return t.jellyfinIndex;
        }
    }
    return m_source.defaultSubtitleStreamIndex;
}

QString PlaybackController::trackPreferenceCacheKey() const
{
    if (!m_seriesId.isEmpty()) {
        return QStringLiteral("trackpref|v1|series|") + m_seriesId;
    }
    if (!m_itemId.isEmpty()) {
        return QStringLiteral("trackpref|v1|item|") + m_itemId;
    }
    return {};
}

void PlaybackController::saveAudioTrackPreference(int trackId)
{
    const QString key = trackPreferenceCacheKey();
    if (!m_metadataCache || !m_metadataCache->isOpen() || key.isEmpty() || trackId < 0) {
        return;
    }

    const PlaybackTrack *matchedTrack = nullptr;
    for (const auto &t : m_audioTracks) {
        if (t.mpvId == trackId) {
            matchedTrack = &t;
            break;
        }
    }
    if (!matchedTrack) {
        return;
    }

    SavedAudioPreference pref;
    pref.language = matchedTrack->language;
    pref.title = matchedTrack->title;
    pref.codec = matchedTrack->codec;
    pref.isDefault = matchedTrack->isDefault;
    pref.isForced = matchedTrack->isForced;

    if (matchedTrack->jellyfinIndex >= 0) {
        for (const auto &stream : m_source.mediaStreams) {
            if (stream.type == QLatin1String("Audio") && stream.index == matchedTrack->jellyfinIndex) {
                if (!stream.language.isEmpty()) {
                    pref.language = stream.language;
                }
                const QString sTitle = streamPrefTitle(stream);
                if (!sTitle.isEmpty()) {
                    pref.title = sTitle;
                }
                if (!stream.codec.isEmpty()) {
                    pref.codec = stream.codec;
                }
                pref.isDefault = stream.isDefault;
                pref.isForced = stream.isForced;
                break;
            }
        }
    }

    if (pref.language.trimmed().isEmpty() && pref.title.trimmed().isEmpty()) {
        return;
    }

    QJsonObject root = readTrackPreferencesJson(m_metadataCache, key);
    root.insert(QStringLiteral("audio"), pref.toJson());
    writeTrackPreferencesJson(m_metadataCache, key, root);
}

void PlaybackController::saveSubtitleTrackPreference(int trackId)
{
    const QString key = trackPreferenceCacheKey();
    if (!m_metadataCache || !m_metadataCache->isOpen() || key.isEmpty()) {
        return;
    }

    SavedSubtitlePreference pref;
    if (trackId < 0) {
        pref.disabled = true;
    } else {
        const PlaybackTrack *matchedTrack = nullptr;
        for (const auto &t : m_subtitleTracks) {
            if (t.mpvId == trackId) {
                matchedTrack = &t;
                break;
            }
        }
        if (!matchedTrack) {
            return;
        }

        pref.language = matchedTrack->language;
        pref.title = matchedTrack->title;
        pref.codec = matchedTrack->codec;
        pref.isDefault = matchedTrack->isDefault;
        pref.isForced = matchedTrack->isForced;
        pref.isExternal = matchedTrack->isExternal;

        if (matchedTrack->jellyfinIndex >= 0) {
            for (const auto &stream : m_source.mediaStreams) {
                if (stream.type == QLatin1String("Subtitle") && stream.index == matchedTrack->jellyfinIndex) {
                    if (!stream.language.isEmpty()) {
                        pref.language = stream.language;
                    }
                    const QString sTitle = streamPrefTitle(stream);
                    if (!sTitle.isEmpty()) {
                        pref.title = sTitle;
                    }
                    if (!stream.codec.isEmpty()) {
                        pref.codec = stream.codec;
                    }
                    pref.isDefault = stream.isDefault;
                    pref.isForced = stream.isForced;
                    pref.isExternal = stream.isExternal;
                    break;
                }
            }
        }

        if (matchedTrack->jellyfinIndex < 0
            && pref.language.trimmed().isEmpty()
            && pref.title.trimmed().isEmpty()) {
            return;
        }
    }

    QJsonObject root = readTrackPreferencesJson(m_metadataCache, key);
    root.insert(QStringLiteral("subtitle"), pref.toJson());
    writeTrackPreferencesJson(m_metadataCache, key, root);
}

void PlaybackController::applyInitialTrackSelection(const jellyfin::MediaSourceInfo &source,
                                                    MediaLoadRequest &req) const
{
    struct AudioCandidate {
        int mpvOrdinal = -1;
        jellyfin::MediaStreamSummary stream;
    };
    struct SubCandidate {
        int mpvOrdinal = -1;     // >= 1 if embedded
        int externalIdx = -1;    // >= 0 if external
        jellyfin::MediaStreamSummary stream;
    };

    QVector<AudioCandidate> audioCandidates;
    QVector<SubCandidate> subCandidates;
    int audioOrdinal = 0;
    int subOrdinal = 0;

    for (const auto &stream : source.mediaStreams) {
        if (stream.type == QLatin1String("Audio")) {
            ++audioOrdinal;
            audioCandidates.push_back({audioOrdinal, stream});
        } else if (stream.type == QLatin1String("Subtitle")) {
            if (stream.isExternal && !stream.deliveryUrl.isEmpty()) {
                PlaybackTrack ext;
                ext.jellyfinIndex = stream.index;
                ext.type = QStringLiteral("sub");
                ext.title = !stream.displayTitle.isEmpty() ? stream.displayTitle : stream.title;
                ext.language = stream.language;
                ext.codec = stream.codec;
                ext.isDefault = false;
                ext.isForced = stream.isForced;
                ext.isExternal = true;
                ext.externalUrl = m_client.resolveServerUrl(stream.deliveryUrl).toString();
                const int extIdx = req.externalSubtitles.size();
                req.externalSubtitles.push_back(std::move(ext));
                subCandidates.push_back({-1, extIdx, stream});
            } else {
                ++subOrdinal;
                subCandidates.push_back({subOrdinal, -1, stream});
            }
        }
    }

    const QJsonObject prefsObj = readTrackPreferencesJson(m_metadataCache, trackPreferenceCacheKey());

    // 1. Audio selection
    bool audioSelected = false;
    if (prefsObj.contains(QStringLiteral("audio")) && prefsObj.value(QStringLiteral("audio")).isObject()) {
        const SavedAudioPreference saved =
            SavedAudioPreference::fromJson(prefsObj.value(QStringLiteral("audio")).toObject());
        const QString savedLang = normalizePrefString(saved.language);
        const QString savedTitle = normalizePrefString(saved.title);
        const QString savedCodec = normalizePrefString(saved.codec);

        int bestScore = 0;
        int bestMpvOrdinal = -1;

        for (const auto &cand : audioCandidates) {
            const QString candLang = normalizePrefString(cand.stream.language);
            const QString candTitle = normalizePrefString(cand.stream.title);
            const QString candDisplay = normalizePrefString(cand.stream.displayTitle);
            const QString candCodec = normalizePrefString(cand.stream.codec);

            const bool langMatch = !savedLang.isEmpty() && candLang == savedLang;
            const bool titleMatch = !savedTitle.isEmpty()
                && (candTitle == savedTitle || candDisplay == savedTitle);

            int tierScore = 0;
            if (langMatch && titleMatch) {
                tierScore = 300;
            } else if (langMatch) {
                tierScore = 200;
            } else if (savedLang.isEmpty() && titleMatch) {
                tierScore = 100;
            }

            if (tierScore > 0) {
                if (!savedCodec.isEmpty() && candCodec == savedCodec) {
                    tierScore += 20;
                }
                if (cand.stream.isDefault == saved.isDefault) {
                    tierScore += 10;
                }
                if (tierScore > bestScore) {
                    bestScore = tierScore;
                    bestMpvOrdinal = cand.mpvOrdinal;
                }
            }
        }

        if (bestMpvOrdinal > 0) {
            req.initialAudioMpvId = bestMpvOrdinal;
            audioSelected = true;
        }
    }

    if (!audioSelected && source.defaultAudioStreamIndex.has_value()) {
        for (const auto &cand : audioCandidates) {
            if (cand.stream.index == *source.defaultAudioStreamIndex) {
                req.initialAudioMpvId = cand.mpvOrdinal;
                audioSelected = true;
                break;
            }
        }
    }
    if (!audioSelected) {
        for (const auto &cand : audioCandidates) {
            if (cand.stream.isDefault) {
                req.initialAudioMpvId = cand.mpvOrdinal;
                break;
            }
        }
    }

    // 2. Subtitle selection
    auto selectSubCandidate = [&req](const SubCandidate &cand) {
        if (cand.externalIdx >= 0) {
            req.externalSubtitles[cand.externalIdx].isDefault = true;
            req.initialSubtitleMpvId = -1;
        } else {
            req.initialSubtitleMpvId = cand.mpvOrdinal;
        }
    };

    if (prefsObj.contains(QStringLiteral("subtitle")) && prefsObj.value(QStringLiteral("subtitle")).isObject()) {
        const SavedSubtitlePreference saved =
            SavedSubtitlePreference::fromJson(prefsObj.value(QStringLiteral("subtitle")).toObject());

        if (saved.disabled) {
            req.disableSubtitles = true;
            req.initialSubtitleMpvId = -1;
            return;
        }

        const QString savedLang = normalizePrefString(saved.language);
        const QString savedTitle = normalizePrefString(saved.title);
        const QString savedCodec = normalizePrefString(saved.codec);

        int bestScore = 0;
        const SubCandidate *bestCand = nullptr;

        for (const auto &cand : subCandidates) {
            const QString candLang = normalizePrefString(cand.stream.language);
            const QString candTitle = normalizePrefString(cand.stream.title);
            const QString candDisplay = normalizePrefString(cand.stream.displayTitle);
            const QString candCodec = normalizePrefString(cand.stream.codec);

            const bool langMatch = !savedLang.isEmpty() && candLang == savedLang;
            const bool titleMatch = !savedTitle.isEmpty()
                && (candTitle == savedTitle || candDisplay == savedTitle);
            const bool forcedMatch = (cand.stream.isForced == saved.isForced);

            int tierScore = 0;
            if (langMatch && titleMatch && forcedMatch) {
                tierScore = 400;
            } else if (langMatch && forcedMatch) {
                tierScore = 300;
            } else if (langMatch) {
                tierScore = 200;
            } else if (savedLang.isEmpty() && titleMatch) {
                tierScore = 100;
            }

            if (tierScore > 0) {
                if (cand.stream.isExternal == saved.isExternal) {
                    tierScore += 20;
                }
                if (!savedCodec.isEmpty() && candCodec == savedCodec) {
                    tierScore += 10;
                }
                if (tierScore > bestScore) {
                    bestScore = tierScore;
                    bestCand = &cand;
                }
            }
        }

        if (bestCand) {
            selectSubCandidate(*bestCand);
            return;
        }

        // Fallback 1: default subtitle stream, then forced subtitle stream
        for (const auto &cand : subCandidates) {
            if (cand.stream.isDefault) {
                selectSubCandidate(cand);
                return;
            }
        }
        for (const auto &cand : subCandidates) {
            if (cand.stream.isForced) {
                selectSubCandidate(cand);
                return;
            }
        }

        // Fallback 2: Jellyfin server default
        if (source.defaultSubtitleStreamIndex.has_value()) {
            for (const auto &cand : subCandidates) {
                if (cand.stream.index == *source.defaultSubtitleStreamIndex) {
                    selectSubCandidate(cand);
                    return;
                }
            }
        }
        return;
    }

    // No saved subtitle preference: preserve Jellyfin server defaults
    if (source.defaultSubtitleStreamIndex.has_value()) {
        for (const auto &cand : subCandidates) {
            if (cand.stream.index == *source.defaultSubtitleStreamIndex) {
                selectSubCandidate(cand);
                return;
            }
        }
    } else {
        for (const auto &cand : subCandidates) {
            if (cand.externalIdx >= 0 && cand.stream.isDefault) {
                req.externalSubtitles[cand.externalIdx].isDefault = true;
            }
        }
    }
}

} // namespace jellyfinqt::core::playback
