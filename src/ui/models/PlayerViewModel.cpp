#include "ui/models/PlayerViewModel.hpp"

#include <QVariantMap>

namespace jellyfinqt::ui {

PlayerViewModel::PlayerViewModel(core::playback::PlaybackController &controller, QObject *parent)
    : QObject(parent)
    , m_controller(controller)
{
    connect(&m_controller, &core::playback::PlaybackController::activeChanged,
            this, [this](bool) { emit activeChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::metadataChanged,
            this, &PlayerViewModel::metadataChanged);
    connect(&m_controller, &core::playback::PlaybackController::stateChanged,
            this, [this](core::playback::PlaybackState) { emit stateChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::positionChanged,
            this, [this](double) { emit positionChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::durationChanged,
            this, [this](double) { emit durationChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::volumeChanged,
            this, [this](int) { emit volumeChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::mutedChanged,
            this, [this](bool) { emit mutedChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::hwdecActiveChanged,
            this, [this](const QString &) { emit hwdecActiveChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::tracksChanged,
            this, &PlayerViewModel::tracksChanged);
    connect(&m_controller, &core::playback::PlaybackController::activeTracksChanged,
            this, &PlayerViewModel::activeTracksChanged);
    connect(&m_controller, &core::playback::PlaybackController::chaptersChanged,
            this, &PlayerViewModel::chaptersChanged);
    connect(&m_controller, &core::playback::PlaybackController::currentChapterChanged,
            this, [this](int) { emit currentChapterChanged(); });
    connect(&m_controller, &core::playback::PlaybackController::adjacentEpisodesChanged,
            this, &PlayerViewModel::adjacentEpisodesChanged);
    connect(&m_controller, &core::playback::PlaybackController::errorOccurred,
            this, [this](const QString &) { emit errorMessageChanged(); });
}

bool PlayerViewModel::active() const
{
    return m_controller.isActive();
}

QString PlayerViewModel::title() const
{
    return m_controller.title();
}

QString PlayerViewModel::subtitle() const
{
    return m_controller.subtitle();
}

bool PlayerViewModel::playing() const
{
    return m_controller.state() == core::playback::PlaybackState::Playing;
}

bool PlayerViewModel::paused() const
{
    return m_controller.state() == core::playback::PlaybackState::Paused;
}

bool PlayerViewModel::buffering() const
{
    const auto st = m_controller.state();
    return st == core::playback::PlaybackState::Loading
        || st == core::playback::PlaybackState::Buffering;
}

double PlayerViewModel::positionSeconds() const
{
    return m_controller.positionSeconds();
}

double PlayerViewModel::durationSeconds() const
{
    return m_controller.durationSeconds();
}

QString PlayerViewModel::positionText() const
{
    return formatSeconds(m_controller.positionSeconds());
}

QString PlayerViewModel::durationText() const
{
    return formatSeconds(m_controller.durationSeconds());
}

int PlayerViewModel::volume() const
{
    return m_controller.volume();
}

bool PlayerViewModel::muted() const
{
    return m_controller.isMuted();
}

QString PlayerViewModel::playMethod() const
{
    return m_controller.playMethod();
}

QString PlayerViewModel::hwdecActive() const
{
    return m_controller.hwdecActive();
}

QVariantList PlayerViewModel::audioTracks() const
{
    QVariantList list;
    const auto tracks = m_controller.audioTracks();
    int idx = 1;
    for (const auto &t : tracks) {
        QVariantMap map;
        map.insert(QStringLiteral("mpvId"), t.mpvId);
        map.insert(QStringLiteral("label"), formatTrackLabel(t, idx++));
        list.push_back(map);
    }
    return list;
}

QVariantList PlayerViewModel::subtitleTracks() const
{
    QVariantList list;
    const auto tracks = m_controller.subtitleTracks();
    int idx = 1;
    for (const auto &t : tracks) {
        QVariantMap map;
        map.insert(QStringLiteral("mpvId"), t.mpvId);
        map.insert(QStringLiteral("label"), formatTrackLabel(t, idx++));
        list.push_back(map);
    }
    return list;
}

int PlayerViewModel::activeAudioId() const
{
    return m_controller.activeAudioTrackId();
}

int PlayerViewModel::activeSubtitleId() const
{
    return m_controller.activeSubtitleTrackId();
}

QVariantList PlayerViewModel::chapters() const
{
    QVariantList list;
    const auto chapterList = m_controller.chapters();
    list.reserve(chapterList.size());
    for (const auto &ch : chapterList) {
        const QString timeStr = formatSeconds(ch.startSeconds);
        QVariantMap map;
        map.insert(QStringLiteral("index"), ch.index);
        map.insert(QStringLiteral("title"), ch.title);
        map.insert(QStringLiteral("startSeconds"), ch.startSeconds);
        map.insert(QStringLiteral("timeText"), timeStr);
        map.insert(QStringLiteral("label"), QStringLiteral("%1 · %2").arg(timeStr, ch.title));
        list.push_back(map);
    }
    return list;
}

int PlayerViewModel::currentChapterIndex() const
{
    return m_controller.currentChapterIndex();
}

QString PlayerViewModel::currentChapterTitle() const
{
    return m_controller.currentChapterTitle();
}

bool PlayerViewModel::hasPreviousEpisode() const
{
    return m_controller.hasPreviousEpisode();
}

bool PlayerViewModel::hasNextEpisode() const
{
    return m_controller.hasNextEpisode();
}

QString PlayerViewModel::previousEpisodeLabel() const
{
    return m_controller.previousEpisodeLabel();
}

QString PlayerViewModel::nextEpisodeLabel() const
{
    return m_controller.nextEpisodeLabel();
}

QString PlayerViewModel::errorMessage() const
{
    return m_controller.lastError();
}

void PlayerViewModel::togglePause()
{
    m_controller.togglePause();
}

void PlayerViewModel::stopAndClose()
{
    m_controller.stop();
}

void PlayerViewModel::seek(double seconds)
{
    m_controller.seekAbsolute(seconds);
}

void PlayerViewModel::seekRelative(double deltaSeconds)
{
    m_controller.seekRelative(deltaSeconds);
}

void PlayerViewModel::seekToChapter(int index)
{
    m_controller.seekToChapter(index);
}

void PlayerViewModel::nextChapter()
{
    m_controller.nextChapter();
}

void PlayerViewModel::previousChapter()
{
    m_controller.previousChapter();
}

void PlayerViewModel::playPreviousEpisode()
{
    m_controller.playPreviousEpisode();
}

void PlayerViewModel::playNextEpisode()
{
    m_controller.playNextEpisode();
}

void PlayerViewModel::setVolume(int volume)
{
    m_controller.setVolume(volume);
}

void PlayerViewModel::toggleMute()
{
    m_controller.toggleMute();
}

void PlayerViewModel::selectAudioTrack(int mpvId)
{
    m_controller.selectAudioTrack(mpvId);
}

void PlayerViewModel::selectSubtitleTrack(int mpvId)
{
    m_controller.selectSubtitleTrack(mpvId);
}

void PlayerViewModel::loadExternalSubtitle(const QUrl &fileUrl)
{
    m_controller.addLocalSubtitle(fileUrl);
}

QString PlayerViewModel::formatSeconds(double totalSeconds)
{
    if (totalSeconds <= 0.0) {
        return QStringLiteral("0:00");
    }
    const qint64 secs = qRound64(totalSeconds);
    const qint64 hours = secs / 3600;
    const qint64 minutes = (secs % 3600) / 60;
    const qint64 remSecs = secs % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(remSecs, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes)
        .arg(remSecs, 2, 10, QLatin1Char('0'));
}

QString PlayerViewModel::formatTrackLabel(const core::playback::PlaybackTrack &track, int fallbackOrdinal)
{
    QStringList parts;
    if (!track.language.isEmpty()) {
        parts << track.language.toUpper();
    }
    if (!track.title.isEmpty()) {
        parts << track.title;
    }
    if (!track.codec.isEmpty()) {
        parts << track.codec.toUpper();
    }
    if (parts.isEmpty()) {
        return QStringLiteral("Track %1").arg(fallbackOrdinal);
    }
    return parts.join(QStringLiteral(" · "));
}

} // namespace jellyfinqt::ui
