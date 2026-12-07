#pragma once

#include "core/playback/IPlaybackBackend.hpp"

#include <mpv/client.h>

#include <QString>
#include <QVector>

namespace jellyfinqt::backend::mpv {

class MpvBackend final : public core::playback::IPlaybackBackend {
    Q_OBJECT

public:
    explicit MpvBackend(QObject *parent = nullptr);
    ~MpvBackend() override;

    MpvBackend(const MpvBackend &) = delete;
    MpvBackend &operator=(const MpvBackend &) = delete;

    void load(const core::playback::MediaLoadRequest &request) override;
    void play() override;
    void pause() override;
    void togglePause() override;
    void stop() override;
    void seekAbsolute(double seconds) override;
    void seekRelative(double deltaSeconds) override;
    void setVolume(int volume) override;
    void setMuted(bool muted) override;
    void setAudioTrack(int mpvId) override;
    void setSubtitleTrack(int mpvId) override;
    void addExternalSubtitle(const QUrl &url,
                             const QString &title = {},
                             const QString &language = {}) override;
    void setHardwareDecodingEnabled(bool enabled) override;

    core::playback::PlaybackState state() const override;
    double positionSeconds() const override;
    double durationSeconds() const override;
    int volume() const override;
    bool isMuted() const override;
    QVector<core::playback::PlaybackTrack> tracks() const override;
    QVector<core::playback::PlaybackChapter> chapters() const override;
    int activeAudioTrack() const override;
    int activeSubtitleTrack() const override;
    QString hwdecActive() const override;

    mpv_handle *mpvHandle() const;
    void prepareForShutdown();

public slots:
    void requestRenderUpdate();

signals:
    void renderUpdateRequested();

private slots:
    void drainEvents();

private:
    void handlePropertyChange(mpv_event_property *prop, uint64_t userdata);
    void parseTrackListNode(const mpv_node *node);
    void parseChapterListNode(const mpv_node *node);
    void applyPendingLoadOptions();
    void updateComputedState();
    static void onWakeup(void *ctx);

    mpv_handle *m_mpv = nullptr;
    bool m_shuttingDown = false;

    core::playback::PlaybackState m_state = core::playback::PlaybackState::Idle;
    bool m_loadingFile = false;
    bool m_fileLoaded = false;
    bool m_paused = false;
    bool m_pausedForCache = false;
    bool m_coreIdle = true;

    double m_positionSeconds = 0.0;
    double m_durationSeconds = 0.0;
    int m_volume = 100;
    bool m_muted = false;
    QVector<core::playback::PlaybackTrack> m_tracks;
    QVector<core::playback::PlaybackChapter> m_chapters;
    int m_activeAudioId = -1;
    int m_activeSubtitleId = -1;
    QString m_hwdecActive;

    core::playback::MediaLoadRequest m_pendingRequest;
    bool m_hasPendingPostLoad = false;
};

} // namespace jellyfinqt::backend::mpv
