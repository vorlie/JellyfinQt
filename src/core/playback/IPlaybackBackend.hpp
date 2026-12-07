#pragma once

#include "core/playback/PlaybackTypes.hpp"

#include <QObject>
#include <QString>
#include <QVector>

namespace jellyfinqt::core::playback {

class IPlaybackBackend : public QObject {
    Q_OBJECT

public:
    explicit IPlaybackBackend(QObject *parent = nullptr)
        : QObject(parent)
    {
    }
    ~IPlaybackBackend() override = default;

    virtual void load(const MediaLoadRequest &request) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void togglePause() = 0;
    virtual void stop() = 0;
    virtual void seekAbsolute(double seconds) = 0;
    virtual void seekRelative(double deltaSeconds) = 0;
    virtual void setVolume(int volume) = 0;
    virtual void setMuted(bool muted) = 0;
    virtual void setAudioTrack(int mpvId) = 0;
    virtual void setSubtitleTrack(int mpvId) = 0; // -1 disables subtitles
    virtual void addExternalSubtitle(const QUrl &url,
                                     const QString &title = {},
                                     const QString &language = {}) = 0;
    virtual void setHardwareDecodingEnabled(bool enabled) = 0;

    virtual PlaybackState state() const = 0;
    virtual double positionSeconds() const = 0;
    virtual double durationSeconds() const = 0;
    virtual int volume() const = 0;
    virtual bool isMuted() const = 0;
    virtual QVector<PlaybackTrack> tracks() const = 0;
    virtual QVector<PlaybackChapter> chapters() const { return {}; }
    virtual int activeAudioTrack() const = 0;
    virtual int activeSubtitleTrack() const = 0;
    virtual QString hwdecActive() const = 0;

signals:
    void stateChanged(jellyfinqt::core::playback::PlaybackState state);
    void positionChanged(double seconds);
    void durationChanged(double seconds);
    void volumeChanged(int volume);
    void mutedChanged(bool muted);
    void tracksChanged();
    void chaptersChanged();
    void activeAudioTrackChanged(int mpvId);
    void activeSubtitleTrackChanged(int mpvId);
    void hwdecActiveChanged(const QString &hwdec);
    void playbackEnded(bool reachedEof);
    void errorOccurred(const QString &message);
};

} // namespace jellyfinqt::core::playback
