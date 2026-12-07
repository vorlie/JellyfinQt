#pragma once

#include "core/cache/MetadataCache.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/jellyfin/JellyfinTypes.hpp"
#include "core/playback/IPlaybackBackend.hpp"
#include "core/playback/PlaybackTypes.hpp"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector>

#include <optional>

namespace jellyfinqt::core::playback {

class PlaybackController final : public QObject {
    Q_OBJECT

public:
    static constexpr int kDefaultProgressIntervalMs = 10000;
    static constexpr int kDefaultMaxStreamingBitrate = 120'000'000;

    PlaybackController(jellyfin::JellyfinClient &client,
                       IPlaybackBackend &backend,
                       cache::MetadataCache *metadataCache = nullptr,
                       QObject *parent = nullptr);

    void setProgressIntervalMs(int intervalMs);
    void setMaxStreamingBitrate(int bitrate);

    void playItem(const QString &itemId, jellyfin::JellyfinTicks startTicks = {});
    void togglePause();
    void stop();
    void seekAbsolute(double seconds);
    void seekRelative(double deltaSeconds);
    void setVolume(int volume);
    void toggleMute();
    void selectAudioTrack(int trackId);
    void selectSubtitleTrack(int trackId); // -1 disables subtitles
    void addLocalSubtitle(const QUrl &fileUrl);
    void seekToChapter(int index);
    void nextChapter();
    void previousChapter();
    void playPreviousEpisode();
    void playNextEpisode();
    void setHardwareDecodingEnabled(bool enabled);

    bool isActive() const;
    QString itemId() const;
    QString seriesId() const;
    QString title() const;
    QString subtitle() const;
    QString mediaType() const;
    QString seriesName() const;
    int seasonNumber() const;
    int episodeNumber() const;
    int productionYear() const;
    QString artworkUrl() const;
    QString coverArtworkUrl() const;
    QString coverCacheKey() const;
    QString playMethod() const;
    PlaybackState state() const;
    double positionSeconds() const;
    double durationSeconds() const;
    int volume() const;
    bool isMuted() const;
    QString hwdecActive() const;
    QString lastError() const;

    QVector<PlaybackTrack> audioTracks() const;
    QVector<PlaybackTrack> subtitleTracks() const;
    int activeAudioTrackId() const;
    int activeSubtitleTrackId() const;
    QVector<PlaybackChapter> chapters() const;
    int currentChapterIndex() const;
    QString currentChapterTitle() const;
    bool hasPreviousEpisode() const;
    bool hasNextEpisode() const;
    QString previousEpisodeLabel() const;
    QString nextEpisodeLabel() const;

signals:
    void activeChanged(bool active);
    void metadataChanged();
    void stateChanged(jellyfinqt::core::playback::PlaybackState state);
    void positionChanged(double seconds);
    void durationChanged(double seconds);
    void seeked(double positionSeconds);
    void volumeChanged(int volume);
    void mutedChanged(bool muted);
    void tracksChanged();
    void activeTracksChanged();
    void chaptersChanged();
    void currentChapterChanged(int index);
    void adjacentEpisodesChanged();
    void hwdecActiveChanged(const QString &hwdec);
    void errorOccurred(const QString &message);
    void playbackStopped(const QString &itemId);

private slots:
    void onBackendStateChanged(jellyfinqt::core::playback::PlaybackState newState);
    void onBackendPositionChanged(double seconds);
    void onBackendDurationChanged(double seconds);
    void onBackendTracksChanged();
    void onBackendChaptersChanged();
    void onBackendEnded(bool reachedEof);
    void onBackendError(const QString &message);
    void onProgressTimerTick();

private:
    void requestPlaybackPlan(const QString &itemId,
                             const QString &mediaSourceId,
                             jellyfin::JellyfinTicks startTicks,
                             std::optional<int> audioIndex,
                             std::optional<int> subtitleIndex);
    void startStreamFromSource(const jellyfin::PlaybackInfoResponse &info,
                               const jellyfin::MediaSourceInfo &source,
                               jellyfin::JellyfinTicks startTicks);
    void sendPlaybackReport(const QString &kind, const QString &eventName = {});
    jellyfin::PlaybackReportInfo buildReportInfo(const QString &eventName) const;
    void finishSession(bool reachedEof, bool keepPlayerActive = false);
    void rebuildTrackLists();
    void rebuildChapters();
    void updateCurrentChapter();
    void fetchSeriesEpisodesIfNeeded(const QString &seriesId, int generation);
    void updateAdjacentEpisodes();
    static QString formatEpisodeLabel(const jellyfin::MediaItem &episode);
    std::optional<int> currentJellyfinAudioIndex() const;
    std::optional<int> currentJellyfinSubtitleIndex() const;
    QString trackPreferenceCacheKey() const;
    void saveAudioTrackPreference(int trackId);
    void saveSubtitleTrackPreference(int trackId);
    void applyInitialTrackSelection(const jellyfin::MediaSourceInfo &source, MediaLoadRequest &req) const;

    jellyfin::JellyfinClient &m_client;
    IPlaybackBackend &m_backend;
    cache::MetadataCache *m_metadataCache = nullptr;

    QTimer m_progressTimer;
    int m_maxStreamingBitrate = kDefaultMaxStreamingBitrate;
    int m_sessionGeneration = 0;

    bool m_active = false;
    bool m_startReported = false;
    bool m_stopping = false;

    QString m_itemId;
    QString m_seriesId;
    QString m_title;
    QString m_subtitle;
    QString m_mediaType;
    QString m_seriesName;
    int m_seasonNumber = 0;
    int m_episodeNumber = 0;
    int m_productionYear = 0;
    QString m_artworkUrl;
    QString m_coverArtworkUrl;
    QString m_coverCacheKey;
    QString m_playSessionId;
    QString m_playMethod = QStringLiteral("DirectPlay");
    jellyfin::MediaSourceInfo m_source;

    double m_positionSeconds = 0.0;
    double m_durationSeconds = 0.0;
    QString m_lastError;

    QVector<PlaybackTrack> m_audioTracks;
    QVector<PlaybackTrack> m_subtitleTracks;
    QVector<PlaybackChapter> m_jellyfinChapters;
    QVector<PlaybackChapter> m_chapters;
    int m_currentChapterIndex = -1;

    QString m_cachedSeriesId;
    QVector<jellyfin::MediaItem> m_seriesEpisodes;
    QString m_previousEpisodeId;
    QString m_nextEpisodeId;
    QString m_previousEpisodeLabel;
    QString m_nextEpisodeLabel;
};

} // namespace jellyfinqt::core::playback
