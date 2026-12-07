#pragma once

#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

namespace jellyfinqt::core::playback {

enum class PlaybackState {
    Idle,
    Loading,
    Playing,
    Paused,
    Buffering,
    Error,
};

struct PlaybackTrack {
    int mpvId = -1;
    int jellyfinIndex = -1;
    QString type; // "audio" or "sub"
    QString title;
    QString language;
    QString codec;
    bool isDefault = false;
    bool isForced = false;
    bool isExternal = false;
    QString externalUrl;
};

struct PlaybackChapter {
    int index = 0;
    QString title;
    double startSeconds = 0.0;
};

struct MediaLoadRequest {
    QUrl url;
    QStringList httpHeaders;
    double startSeconds = 0.0;
    QVector<PlaybackTrack> externalSubtitles;
    int initialAudioMpvId = -1;
    int initialSubtitleMpvId = -1;
    bool disableSubtitles = false;
};

} // namespace jellyfinqt::core::playback

Q_DECLARE_METATYPE(jellyfinqt::core::playback::PlaybackState)
Q_DECLARE_METATYPE(jellyfinqt::core::playback::PlaybackTrack)
Q_DECLARE_METATYPE(jellyfinqt::core::playback::PlaybackChapter)
