#pragma once

#include "core/playback/PlaybackController.hpp"

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace jellyfinqt::ui {

class PlayerViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by AppViewModel")

    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(QString title READ title NOTIFY metadataChanged)
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY metadataChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY stateChanged)
    Q_PROPERTY(bool buffering READ buffering NOTIFY stateChanged)
    Q_PROPERTY(double positionSeconds READ positionSeconds NOTIFY positionChanged)
    Q_PROPERTY(double durationSeconds READ durationSeconds NOTIFY durationChanged)
    Q_PROPERTY(QString positionText READ positionText NOTIFY positionChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY durationChanged)
    Q_PROPERTY(int volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged)
    Q_PROPERTY(QString playMethod READ playMethod NOTIFY metadataChanged)
    Q_PROPERTY(QString hwdecActive READ hwdecActive NOTIFY hwdecActiveChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(int activeAudioId READ activeAudioId NOTIFY activeTracksChanged)
    Q_PROPERTY(int activeSubtitleId READ activeSubtitleId NOTIFY activeTracksChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY chaptersChanged)
    Q_PROPERTY(int currentChapterIndex READ currentChapterIndex NOTIFY currentChapterChanged)
    Q_PROPERTY(QString currentChapterTitle READ currentChapterTitle NOTIFY currentChapterChanged)
    Q_PROPERTY(bool hasPreviousEpisode READ hasPreviousEpisode NOTIFY adjacentEpisodesChanged)
    Q_PROPERTY(bool hasNextEpisode READ hasNextEpisode NOTIFY adjacentEpisodesChanged)
    Q_PROPERTY(QString previousEpisodeLabel READ previousEpisodeLabel NOTIFY adjacentEpisodesChanged)
    Q_PROPERTY(QString nextEpisodeLabel READ nextEpisodeLabel NOTIFY adjacentEpisodesChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit PlayerViewModel(core::playback::PlaybackController &controller, QObject *parent = nullptr);

    bool active() const;
    QString title() const;
    QString subtitle() const;
    bool playing() const;
    bool paused() const;
    bool buffering() const;
    double positionSeconds() const;
    double durationSeconds() const;
    QString positionText() const;
    QString durationText() const;
    int volume() const;
    bool muted() const;
    QString playMethod() const;
    QString hwdecActive() const;
    QVariantList audioTracks() const;
    QVariantList subtitleTracks() const;
    int activeAudioId() const;
    int activeSubtitleId() const;
    QVariantList chapters() const;
    int currentChapterIndex() const;
    QString currentChapterTitle() const;
    bool hasPreviousEpisode() const;
    bool hasNextEpisode() const;
    QString previousEpisodeLabel() const;
    QString nextEpisodeLabel() const;
    QString errorMessage() const;

    Q_INVOKABLE void togglePause();
    Q_INVOKABLE void stopAndClose();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void seekRelative(double deltaSeconds);
    Q_INVOKABLE void seekToChapter(int index);
    Q_INVOKABLE void nextChapter();
    Q_INVOKABLE void previousChapter();
    Q_INVOKABLE void playPreviousEpisode();
    Q_INVOKABLE void playNextEpisode();
    Q_INVOKABLE void setVolume(int volume);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void selectAudioTrack(int mpvId);
    Q_INVOKABLE void selectSubtitleTrack(int mpvId);
    Q_INVOKABLE void loadExternalSubtitle(const QUrl &fileUrl);

signals:
    void activeChanged();
    void metadataChanged();
    void stateChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void mutedChanged();
    void hwdecActiveChanged();
    void tracksChanged();
    void activeTracksChanged();
    void chaptersChanged();
    void currentChapterChanged();
    void adjacentEpisodesChanged();
    void errorMessageChanged();

private:
    static QString formatSeconds(double totalSeconds);
    static QString formatTrackLabel(const core::playback::PlaybackTrack &track, int fallbackOrdinal);

    core::playback::PlaybackController &m_controller;
};

} // namespace jellyfinqt::ui
