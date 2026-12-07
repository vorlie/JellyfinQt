#include "platform/linux/MprisService.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QtGlobal>

#include <cmath>

namespace jellyfinqt::platform::linux_desktop {

namespace {

constexpr auto kObjectPath = "/org/mpris/MediaPlayer2";
constexpr auto kPlayerInterface = "org.mpris.MediaPlayer2.Player";

} // namespace

MprisRootAdaptor::MprisRootAdaptor(MprisService *service)
    : QDBusAbstractAdaptor(service)
    , m_service(service)
{
}

bool MprisRootAdaptor::canQuit() const { return true; }
bool MprisRootAdaptor::canRaise() const { return true; }
bool MprisRootAdaptor::hasTrackList() const { return false; }
QString MprisRootAdaptor::identity() const { return QStringLiteral("JellyfinQt"); }
QString MprisRootAdaptor::desktopEntry() const { return QStringLiteral("org.jellyfinqt.JellyfinQt"); }
QStringList MprisRootAdaptor::supportedUriSchemes() const { return {QStringLiteral("http"), QStringLiteral("https")}; }
QStringList MprisRootAdaptor::supportedMimeTypes() const
{
    return {
        QStringLiteral("video/x-matroska"),
        QStringLiteral("video/mp4"),
        QStringLiteral("video/webm"),
    };
}
void MprisRootAdaptor::Raise() { m_service->handleRaise(); }
void MprisRootAdaptor::Quit() { m_service->handleQuit(); }

MprisPlayerAdaptor::MprisPlayerAdaptor(MprisService *service)
    : QDBusAbstractAdaptor(service)
    , m_service(service)
{
}

QString MprisPlayerAdaptor::playbackStatus() const { return m_service->playbackStatus(); }
double MprisPlayerAdaptor::rate() const { return 1.0; }
void MprisPlayerAdaptor::setRate(double) {}
QVariantMap MprisPlayerAdaptor::metadata() const { return m_service->metadata(); }
double MprisPlayerAdaptor::volume() const { return m_service->volume(); }
void MprisPlayerAdaptor::setVolume(double volume) { m_service->handleSetVolume(volume); }
qlonglong MprisPlayerAdaptor::position() const { return m_service->positionMicroseconds(); }
double MprisPlayerAdaptor::minimumRate() const { return 1.0; }
double MprisPlayerAdaptor::maximumRate() const { return 1.0; }
bool MprisPlayerAdaptor::canGoNext() const { return m_service->canGoNext(); }
bool MprisPlayerAdaptor::canGoPrevious() const { return m_service->canGoPrevious(); }
bool MprisPlayerAdaptor::canPlay() const { return m_service->isActive(); }
bool MprisPlayerAdaptor::canPause() const { return m_service->isActive(); }
bool MprisPlayerAdaptor::canSeek() const { return m_service->isActive(); }
bool MprisPlayerAdaptor::canControl() const { return true; }

void MprisPlayerAdaptor::Next() { m_service->handleNext(); }
void MprisPlayerAdaptor::Previous() { m_service->handlePrevious(); }
void MprisPlayerAdaptor::Pause() { m_service->handlePause(); }
void MprisPlayerAdaptor::PlayPause() { m_service->handlePlayPause(); }
void MprisPlayerAdaptor::Stop() { m_service->handleStop(); }
void MprisPlayerAdaptor::Play() { m_service->handlePlay(); }
void MprisPlayerAdaptor::Seek(qlonglong offsetUs) { m_service->handleSeek(offsetUs); }
void MprisPlayerAdaptor::SetPosition(const QDBusObjectPath &, qlonglong positionUs) { m_service->handleSetPosition(positionUs); }
void MprisPlayerAdaptor::OpenUri(const QString &) {}

MprisService::MprisService(core::playback::PlaybackController &controller, QObject *parent)
    : QObject(parent)
    , m_controller(controller)
    , m_rootAdaptor(new MprisRootAdaptor(this))
    , m_playerAdaptor(new MprisPlayerAdaptor(this))
{
    connect(&m_controller, &core::playback::PlaybackController::activeChanged,
            this, [this](bool) {
                emitMetadataAndStatus();
            });
    connect(&m_controller, &core::playback::PlaybackController::metadataChanged,
            this, [this]() {
                emitPropertiesChanged(QString::fromLatin1(kPlayerInterface),
                                      {{QStringLiteral("Metadata"), metadata()}});
            });
    connect(&m_controller, &core::playback::PlaybackController::durationChanged,
            this, [this](double) {
                emitPropertiesChanged(QString::fromLatin1(kPlayerInterface),
                                      {{QStringLiteral("Metadata"), metadata()}});
            });
    connect(&m_controller, &core::playback::PlaybackController::stateChanged,
            this, [this](core::playback::PlaybackState) {
                emitPropertiesChanged(QString::fromLatin1(kPlayerInterface),
                                      {{QStringLiteral("PlaybackStatus"), playbackStatus()},
                                       {QStringLiteral("CanPlay"), isActive()},
                                       {QStringLiteral("CanPause"), isActive()},
                                       {QStringLiteral("CanSeek"), isActive()}});
            });
    connect(&m_controller, &core::playback::PlaybackController::volumeChanged,
            this, [this](int) {
                emitPropertiesChanged(QString::fromLatin1(kPlayerInterface),
                                      {{QStringLiteral("Volume"), volume()}});
            });
    connect(&m_controller, &core::playback::PlaybackController::positionChanged,
            this, [this](double seconds) {
                const qlonglong posUs = qRound64(seconds * 1'000'000.0);
                if (std::abs(posUs - m_lastPositionUs) > 2'500'000) {
                    emit m_playerAdaptor->Seeked(posUs);
                }
                m_lastPositionUs = posUs;
            });
    connect(&m_controller, &core::playback::PlaybackController::adjacentEpisodesChanged,
            this, [this]() {
                emitPropertiesChanged(QString::fromLatin1(kPlayerInterface),
                                      {{QStringLiteral("CanGoNext"), canGoNext()},
                                       {QStringLiteral("CanGoPrevious"), canGoPrevious()}});
            });
}

MprisService::~MprisService()
{
    if (m_registered) {
        auto bus = QDBusConnection::sessionBus();
        bus.unregisterObject(QString::fromLatin1(kObjectPath));
        bus.unregisterService(m_busName);
        m_registered = false;
    }
}

bool MprisService::registerOnSessionBus()
{
    if (m_registered) {
        return true;
    }
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        return false;
    }
    if (!bus.registerService(m_busName)) {
        return false;
    }
    if (!bus.registerObject(QString::fromLatin1(kObjectPath), this)) {
        bus.unregisterService(m_busName);
        return false;
    }
    m_registered = true;
    return true;
}

QString MprisService::busName() const
{
    return m_registered ? m_busName : QStringLiteral("unavailable");
}

QString MprisService::playbackStatus() const
{
    if (!m_controller.isActive()) {
        return QStringLiteral("Stopped");
    }
    switch (m_controller.state()) {
    case core::playback::PlaybackState::Playing:
    case core::playback::PlaybackState::Loading:
    case core::playback::PlaybackState::Buffering:
        return QStringLiteral("Playing");
    case core::playback::PlaybackState::Paused:
        return QStringLiteral("Paused");
    case core::playback::PlaybackState::Idle:
    case core::playback::PlaybackState::Error:
        return QStringLiteral("Stopped");
    }
    return QStringLiteral("Stopped");
}

QVariantMap MprisService::metadata() const
{
    QVariantMap map;
    map.insert(QStringLiteral("mpris:trackid"), QVariant::fromValue(currentTrackObjectPath()));
    if (!m_controller.isActive()) {
        return map;
    }
    if (!m_controller.title().isEmpty()) {
        map.insert(QStringLiteral("xesam:title"), m_controller.title());
    }
    if (!m_controller.subtitle().isEmpty()) {
        map.insert(QStringLiteral("xesam:album"), m_controller.subtitle());
    }
    if (m_controller.durationSeconds() > 0.0) {
        map.insert(QStringLiteral("mpris:length"), qRound64(m_controller.durationSeconds() * 1'000'000.0));
    }
    if (!m_controller.artworkUrl().isEmpty()) {
        map.insert(QStringLiteral("mpris:artUrl"), m_controller.artworkUrl());
    }
    return map;
}

double MprisService::volume() const
{
    return static_cast<double>(m_controller.volume()) / 100.0;
}

qlonglong MprisService::positionMicroseconds() const
{
    return qRound64(m_controller.positionSeconds() * 1'000'000.0);
}

bool MprisService::isActive() const
{
    return m_controller.isActive();
}

bool MprisService::canGoNext() const
{
    return m_controller.hasNextEpisode();
}

bool MprisService::canGoPrevious() const
{
    return m_controller.hasPreviousEpisode();
}

void MprisService::handleRaise()
{
    emit raiseRequested();
}

void MprisService::handleQuit()
{
    emit quitRequested();
}

void MprisService::handleNext()
{
    m_controller.playNextEpisode();
}

void MprisService::handlePrevious()
{
    m_controller.playPreviousEpisode();
}

void MprisService::handlePlay()
{
    if (m_controller.isActive() && m_controller.state() == core::playback::PlaybackState::Paused) {
        m_controller.togglePause();
    }
}

void MprisService::handlePause()
{
    if (m_controller.isActive() && m_controller.state() != core::playback::PlaybackState::Paused) {
        m_controller.togglePause();
    }
}

void MprisService::handlePlayPause()
{
    if (m_controller.isActive()) {
        m_controller.togglePause();
    }
}

void MprisService::handleStop()
{
    m_controller.stop();
}

void MprisService::handleSeek(qlonglong offsetUs)
{
    if (!m_controller.isActive()) {
        return;
    }
    const double deltaSec = static_cast<double>(offsetUs) / 1'000'000.0;
    m_controller.seekRelative(deltaSec);
    const qlonglong posUs = positionMicroseconds();
    m_lastPositionUs = posUs;
    emit m_playerAdaptor->Seeked(posUs);
}

void MprisService::handleSetPosition(qlonglong positionUs)
{
    if (!m_controller.isActive()) {
        return;
    }
    const double targetSec = qMax(0.0, static_cast<double>(positionUs) / 1'000'000.0);
    m_controller.seekAbsolute(targetSec);
    m_lastPositionUs = positionUs;
    emit m_playerAdaptor->Seeked(positionUs);
}

void MprisService::handleSetVolume(double volume)
{
    m_controller.setVolume(qBound(0, qRound(volume * 100.0), 100));
}

void MprisService::emitMetadataAndStatus()
{
    emitPropertiesChanged(QString::fromLatin1(kPlayerInterface),
                          {{QStringLiteral("PlaybackStatus"), playbackStatus()},
                           {QStringLiteral("Metadata"), metadata()},
                           {QStringLiteral("CanPlay"), isActive()},
                           {QStringLiteral("CanPause"), isActive()},
                           {QStringLiteral("CanSeek"), isActive()},
                           {QStringLiteral("CanGoNext"), canGoNext()},
                           {QStringLiteral("CanGoPrevious"), canGoPrevious()}});
}

void MprisService::emitPropertiesChanged(const QString &interfaceName, const QVariantMap &changedProps)
{
    if (!m_registered) {
        return;
    }
    QDBusMessage msg = QDBusMessage::createSignal(
        QString::fromLatin1(kObjectPath),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"));
    msg << interfaceName << changedProps << QStringList();
    QDBusConnection::sessionBus().send(msg);
}

QDBusObjectPath MprisService::currentTrackObjectPath() const
{
    if (!m_controller.isActive() || m_controller.itemId().isEmpty()) {
        return QDBusObjectPath(QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack"));
    }
    QString sanitized = m_controller.itemId();
    sanitized.remove(QLatin1Char('-'));
    return QDBusObjectPath(QStringLiteral("/org/jellyfinqt/Track/%1").arg(sanitized));
}

} // namespace jellyfinqt::platform::linux_desktop
