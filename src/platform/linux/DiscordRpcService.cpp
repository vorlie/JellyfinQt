#include "platform/linux/DiscordRpcService.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QHostAddress>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QStandardPaths>
#include <QUuid>
#include <QtEndian>

#include <cstring>

namespace jellyfinqt::platform::linux_desktop {

namespace {

constexpr std::uint32_t kOpcodeHandshake = 0;
constexpr std::uint32_t kOpcodeFrame = 1;
constexpr std::uint32_t kOpcodeClose = 2;
constexpr std::uint32_t kOpcodePing = 3;
constexpr std::uint32_t kOpcodePong = 4;

constexpr int kDiscordActivityTypeWatching = 3;
constexpr int kDiscordStatusDisplayDetails = 2;
constexpr int kMaxFieldChars = 128;
constexpr auto kDefaultLargeImageAsset = "org_jellyfinqt_jellyfinqt";

QString clampDiscordField(const QString &input)
{
    QString trimmed = input.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (trimmed.size() == 1) {
        trimmed.append(QLatin1Char(' '));
    }
    if (trimmed.size() > kMaxFieldChars) {
        return trimmed.left(kMaxFieldChars - 3) + QStringLiteral("...");
    }
    return trimmed;
}

bool isPublicHttpsArtworkUrl(const QUrl &url)
{
    if (!url.isValid() || url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) != 0) {
        return false;
    }
    const QString host = url.host().trimmed().toLower();
    if (host.isEmpty() || host == QLatin1String("localhost") || host.endsWith(QStringLiteral(".local"))) {
        return false;
    }
    const QHostAddress addr(host);
    if (!addr.isNull()) {
        if (addr.isLoopback() || addr.isLinkLocal()) {
            return false;
        }
        if (addr.protocol() == QAbstractSocket::IPv4Protocol) {
            const quint32 ip = addr.toIPv4Address();
            if ((ip & 0xFF000000u) == 0x0A000000u       // 10.0.0.0/8
                || (ip & 0xFFF00000u) == 0xAC100000u    // 172.16.0.0/12
                || (ip & 0xFFFF0000u) == 0xC0A80000u    // 192.168.0.0/16
                || (ip & 0xFFFF0000u) == 0xA9FE0000u) { // 169.254.0.0/16
                return false;
            }
        }
    }
    return true;
}

QString metadataCacheKey(const QString &coverKey)
{
    return QStringLiteral("imgur|v1|") + coverKey;
}

} // namespace

DiscordRpcService::DiscordRpcService(core::playback::PlaybackController &controller,
                                     core::jellyfin::JellyfinClient *jellyfinClient,
                                     core::cache::MetadataCache *metadataCache,
                                     QObject *parent)
    : QObject(parent)
    , m_controller(controller)
    , m_jellyfinClient(jellyfinClient)
    , m_metadataCache(metadataCache)
{
    m_reconnectTimer.setInterval(10000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &DiscordRpcService::onReconnectTimer);

    m_debounceTimer.setSingleShot(true);
    m_debounceTimer.setInterval(350);
    connect(&m_debounceTimer, &QTimer::timeout, this, &DiscordRpcService::flushActivityUpdate);

    connect(&m_socket, &QLocalSocket::connected, this, &DiscordRpcService::onSocketConnected);
    connect(&m_socket, &QLocalSocket::disconnected, this, &DiscordRpcService::onSocketDisconnected);
    connect(&m_socket, &QLocalSocket::errorOccurred, this, &DiscordRpcService::onSocketError);
    connect(&m_socket, &QLocalSocket::readyRead, this, &DiscordRpcService::onSocketReadyRead);

    connect(&m_controller, &core::playback::PlaybackController::activeChanged,
            this, [this](bool active) {
                if (!active) {
                    m_debounceTimer.stop();
                    clearActivity();
                } else {
                    scheduleActivityUpdate();
                }
            });
    connect(&m_controller, &core::playback::PlaybackController::metadataChanged,
            this, [this]() { scheduleActivityUpdate(); });
    connect(&m_controller, &core::playback::PlaybackController::stateChanged,
            this, [this](auto) { scheduleActivityUpdate(); });
    connect(&m_controller, &core::playback::PlaybackController::durationChanged,
            this, [this](double) { scheduleActivityUpdate(); });
    connect(&m_controller, &core::playback::PlaybackController::currentChapterChanged,
            this, [this](int) { scheduleActivityUpdate(); });
    connect(&m_controller, &core::playback::PlaybackController::seeked,
            this, [this](double) { scheduleActivityUpdate(); });
}

DiscordRpcService::~DiscordRpcService()
{
    shutdown();
}

void DiscordRpcService::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    m_debounceTimer.stop();

    if (!m_enabled) {
        m_reconnectTimer.stop();
        clearActivity(true);
        closeSocket();
    } else {
        m_reconnectTimer.start();
        tryConnectNext();
    }
    emit statusChanged();
}

bool DiscordRpcService::isEnabled() const
{
    return m_enabled;
}

void DiscordRpcService::setClientId(const QString &clientId)
{
    const QString trimmed = clientId.trimmed();
    const QString resolved = trimmed.isEmpty()
        ? QString::fromLatin1(core::config::AppConfig::kDefaultDiscordClientId)
        : trimmed;
    if (m_clientId == resolved) {
        return;
    }
    m_clientId = resolved;
    if (m_enabled && m_socket.state() != QLocalSocket::UnconnectedState) {
        clearActivity(true);
        closeSocket();
        tryConnectNext();
    }
}

QString DiscordRpcService::clientId() const
{
    return m_clientId;
}

void DiscordRpcService::setImgurClientId(const QString &clientId)
{
    const QString trimmed = clientId.trimmed();
    if (m_imgurClientId == trimmed) {
        return;
    }
    m_imgurClientId = trimmed;
    m_failedUploads.clear();
    if (m_enabled && m_ready && m_controller.isActive()) {
        scheduleActivityUpdate();
    }
}

QString DiscordRpcService::imgurClientId() const
{
    return m_imgurClientId;
}

bool DiscordRpcService::isConnected() const
{
    return m_ready && m_socket.state() == QLocalSocket::ConnectedState;
}

QString DiscordRpcService::statusText() const
{
    if (!m_enabled) {
        return QStringLiteral("Disabled");
    }
    if (isConnected()) {
        return QStringLiteral("Connected");
    }
    return QStringLiteral("Waiting for Discord");
}

void DiscordRpcService::setSocketPathsOverride(const QStringList &paths)
{
    m_socketPathsOverride = paths;
}

void DiscordRpcService::setImgurUploadUrlOverride(const QUrl &url)
{
    if (url.isValid()) {
        m_imgurUploadUrl = url;
    }
}

void DiscordRpcService::shutdown()
{
    if (m_shuttingDown) {
        return;
    }
    m_shuttingDown = true;
    m_debounceTimer.stop();
    m_reconnectTimer.stop();
    if (m_ready && m_socket.state() == QLocalSocket::ConnectedState) {
        clearActivity(true);
    }
    closeSocket();
}

QByteArray DiscordRpcService::encodeFrame(std::uint32_t opcode, const QJsonObject &payload)
{
    const QByteArray body = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    QByteArray frame;
    frame.resize(8 + body.size());
    qToLittleEndian<quint32>(opcode, reinterpret_cast<uchar *>(frame.data()));
    qToLittleEndian<quint32>(static_cast<quint32>(body.size()), reinterpret_cast<uchar *>(frame.data() + 4));
    if (!body.isEmpty()) {
        std::memcpy(frame.data() + 8, body.constData(), static_cast<size_t>(body.size()));
    }
    return frame;
}

QJsonObject DiscordRpcService::buildActivityObject(const ActivitySnapshot &snapshot, qint64 nowEpochSeconds)
{
    const bool isPaused = (snapshot.state == core::playback::PlaybackState::Paused);
    const bool isPlaying = (snapshot.state == core::playback::PlaybackState::Playing);
    const bool isEpisode = (snapshot.mediaType == QLatin1String("Episode") && !snapshot.seriesName.isEmpty());

    QString details;
    QString state;

    if (isEpisode) {
        details = snapshot.seriesName;

        QString code;
        if (snapshot.seasonNumber > 0 && snapshot.episodeNumber > 0) {
            code = QStringLiteral("S%1E%2")
                       .arg(snapshot.seasonNumber, 2, 10, QLatin1Char('0'))
                       .arg(snapshot.episodeNumber, 2, 10, QLatin1Char('0'));
        } else if (snapshot.episodeNumber > 0) {
            code = QStringLiteral("E%1").arg(snapshot.episodeNumber, 2, 10, QLatin1Char('0'));
        }

        QString episodeDesc;
        if (!code.isEmpty() && !snapshot.title.isEmpty()) {
            episodeDesc = QStringLiteral("%1 · %2").arg(code, snapshot.title);
        } else if (!code.isEmpty()) {
            episodeDesc = code;
        } else {
            episodeDesc = snapshot.title;
        }

        if (isPaused) {
            state = episodeDesc.isEmpty()
                ? QStringLiteral("Paused")
                : QStringLiteral("Paused · %1").arg(episodeDesc);
        } else {
            state = !episodeDesc.isEmpty() ? episodeDesc : QStringLiteral("Watching Episode");
        }
    } else {
        details = !snapshot.title.isEmpty() ? snapshot.title : QStringLiteral("JellyfinQt");
        if (isPaused) {
            state = snapshot.productionYear > 0
                ? QStringLiteral("Paused · %1").arg(snapshot.productionYear)
                : QStringLiteral("Paused");
        } else if (!snapshot.chapterTitle.isEmpty()) {
            state = snapshot.chapterTitle;
        } else if (snapshot.productionYear > 0) {
            state = QStringLiteral("Movie · %1").arg(snapshot.productionYear);
        } else {
            state = QStringLiteral("Watching on JellyfinQt");
        }
    }

    QJsonObject activity;
    activity.insert(QStringLiteral("type"), kDiscordActivityTypeWatching);
    activity.insert(QStringLiteral("status_display_type"), kDiscordStatusDisplayDetails);

    const QString clampedDetails = clampDiscordField(details);
    if (!clampedDetails.isEmpty()) {
        activity.insert(QStringLiteral("details"), clampedDetails);
    }
    const QString clampedState = clampDiscordField(state);
    if (!clampedState.isEmpty()) {
        activity.insert(QStringLiteral("state"), clampedState);
    }

    if (isPlaying && snapshot.durationSeconds > 0.0) {
        const qint64 elapsed = qMax<qint64>(0, qRound64(snapshot.positionSeconds));
        const qint64 duration = qMax<qint64>(1, qRound64(snapshot.durationSeconds));
        const qint64 startSec = nowEpochSeconds - elapsed;
        const qint64 endSec = startSec + duration;
        QJsonObject timestamps;
        timestamps.insert(QStringLiteral("start"), startSec);
        timestamps.insert(QStringLiteral("end"), endSec);
        activity.insert(QStringLiteral("timestamps"), timestamps);
    }

    QJsonObject assets;
    const QUrl artUrl(snapshot.artworkUrl);
    if (isPublicHttpsArtworkUrl(artUrl)) {
        assets.insert(QStringLiteral("large_image"), artUrl.toString(QUrl::FullyEncoded));
    } else if (snapshot.clientId == QLatin1String(core::config::AppConfig::kDefaultDiscordClientId)) {
        assets.insert(QStringLiteral("large_image"), QString::fromLatin1(kDefaultLargeImageAsset));
    }

    QString largeText = QStringLiteral("JellyfinQt");
    if (!snapshot.chapterTitle.isEmpty()) {
        largeText = snapshot.chapterTitle;
    } else if (isEpisode && !snapshot.seriesName.isEmpty()) {
        largeText = snapshot.seriesName;
    }
    assets.insert(QStringLiteral("large_text"), clampDiscordField(largeText));
    assets.insert(QStringLiteral("small_text"),
                  isPaused ? QStringLiteral("Paused") : QStringLiteral("Playing"));
    activity.insert(QStringLiteral("assets"), assets);

    return activity;
}

void DiscordRpcService::onSocketConnected()
{
    m_probeQueue.clear();
    sendHandshake();
}

void DiscordRpcService::onSocketDisconnected()
{
    const bool wasReady = m_ready;
    m_handshakeSent = false;
    m_ready = false;
    m_readBuffer.clear();
    if (wasReady) {
        emit statusChanged();
    }
    if (m_enabled && !m_shuttingDown && !m_reconnectTimer.isActive()) {
        m_reconnectTimer.start();
    }
}

void DiscordRpcService::onSocketError(QLocalSocket::LocalSocketError)
{
    const bool wasReady = m_ready;
    m_handshakeSent = false;
    m_ready = false;
    m_readBuffer.clear();
    if (wasReady) {
        emit statusChanged();
    }
    if (m_enabled && !m_shuttingDown && !m_probeQueue.isEmpty()) {
        tryConnectNext();
    }
}

void DiscordRpcService::onSocketReadyRead()
{
    m_readBuffer.append(m_socket.readAll());

    while (m_readBuffer.size() >= 8) {
        const auto opcode = qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(m_readBuffer.constData()));
        const auto length = qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(m_readBuffer.constData() + 4));
        if (length > 1024 * 1024) {
            closeSocket();
            return;
        }
        if (m_readBuffer.size() < static_cast<qsizetype>(8 + length)) {
            return;
        }
        const QByteArray payload = m_readBuffer.mid(8, static_cast<qsizetype>(length));
        m_readBuffer.remove(0, static_cast<qsizetype>(8 + length));
        handleIncomingFrame(opcode, payload);
    }
}

void DiscordRpcService::onReconnectTimer()
{
    if (!m_enabled || m_shuttingDown) {
        m_reconnectTimer.stop();
        return;
    }
    if (m_socket.state() == QLocalSocket::UnconnectedState) {
        m_probeQueue.clear();
        tryConnectNext();
    }
}

void DiscordRpcService::scheduleActivityUpdate()
{
    if (!m_enabled || m_shuttingDown) {
        return;
    }
    if (m_ready) {
        m_debounceTimer.start();
    }
}

void DiscordRpcService::flushActivityUpdate()
{
    if (!m_enabled || !m_ready || m_shuttingDown) {
        return;
    }
    if (!m_controller.isActive()) {
        clearActivity();
        return;
    }

    ActivitySnapshot snap = captureSnapshot();
    const QString cacheKey = m_controller.coverCacheKey();
    const QString localCoverUrl = m_controller.coverArtworkUrl().isEmpty()
        ? m_controller.artworkUrl()
        : m_controller.coverArtworkUrl();
    const QString resolvedCover = resolveCoverUrl(cacheKey, localCoverUrl);
    if (!resolvedCover.isEmpty()) {
        snap.artworkUrl = resolvedCover;
    }

    const qint64 nowSec = QDateTime::currentSecsSinceEpoch();
    sendSetActivity(buildActivityObject(snap, nowSec));
}

QString DiscordRpcService::resolveCoverUrl(const QString &cacheKey, const QString &localCoverUrl)
{
    if (isPublicHttpsArtworkUrl(QUrl(localCoverUrl))) {
        return localCoverUrl;
    }
    if (m_imgurClientId.isEmpty() || cacheKey.isEmpty() || localCoverUrl.isEmpty()) {
        return {};
    }
    if (const auto it = m_imgurUrlCache.constFind(cacheKey); it != m_imgurUrlCache.constEnd()) {
        return it.value();
    }
    if (m_metadataCache && m_metadataCache->isOpen()) {
        if (const auto stored = m_metadataCache->get(metadataCacheKey(cacheKey)); stored.has_value()) {
            const QString cachedUrl = QString::fromUtf8(*stored).trimmed();
            if (isPublicHttpsArtworkUrl(QUrl(cachedUrl))) {
                m_imgurUrlCache.insert(cacheKey, cachedUrl);
                return cachedUrl;
            }
        }
    }

    uploadCoverToImgur(cacheKey, localCoverUrl);
    return {};
}

void DiscordRpcService::uploadCoverToImgur(const QString &cacheKey, const QString &localCoverUrl)
{
    if (!m_jellyfinClient || m_imgurClientId.isEmpty() || cacheKey.isEmpty() || localCoverUrl.isEmpty()) {
        return;
    }
    if (m_inFlightUploads.contains(cacheKey) || m_failedUploads.contains(cacheKey)) {
        return;
    }

    const QUrl imageUrl(localCoverUrl);
    if (!imageUrl.isValid()) {
        return;
    }

    m_inFlightUploads.insert(cacheKey);
    QPointer<DiscordRpcService> guard(this);
    const QString imgurClientId = m_imgurClientId;
    const QUrl uploadUrl = m_imgurUploadUrl;

    m_jellyfinClient->fetchImageBytes(imageUrl, [guard, cacheKey, imgurClientId, uploadUrl](auto imgRes) {
        if (!guard || guard->m_shuttingDown) {
            return;
        }
        if (!imgRes.ok() || imgRes.value().isEmpty()) {
            guard->m_inFlightUploads.remove(cacheKey);
            guard->m_failedUploads.insert(cacheKey);
            return;
        }

        auto *multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
        QHttpPart imagePart;
        imagePart.setHeader(QNetworkRequest::ContentDispositionHeader,
                            QVariant(QStringLiteral("form-data; name=\"image\"; filename=\"cover.jpg\"")));
        imagePart.setBody(imgRes.value());
        multiPart->append(imagePart);

        QNetworkRequest req(uploadUrl);
        req.setRawHeader("Authorization", QByteArray("Client-ID ") + imgurClientId.toUtf8());

        QNetworkReply *reply = guard->m_nam.post(req, multiPart);
        multiPart->setParent(reply);

        QObject::connect(reply, &QNetworkReply::finished, guard, [guard, reply, cacheKey]() {
            reply->deleteLater();
            if (!guard || guard->m_shuttingDown) {
                return;
            }
            guard->m_inFlightUploads.remove(cacheKey);

            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = reply->readAll();
            if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
                guard->m_failedUploads.insert(cacheKey);
                return;
            }

            const QJsonDocument doc = QJsonDocument::fromJson(body);
            const QString link = doc.object()
                                     .value(QStringLiteral("data"))
                                     .toObject()
                                     .value(QStringLiteral("link"))
                                     .toString()
                                     .trimmed();
            if (!isPublicHttpsArtworkUrl(QUrl(link))) {
                guard->m_failedUploads.insert(cacheKey);
                return;
            }

            guard->m_imgurUrlCache.insert(cacheKey, link);
            if (guard->m_metadataCache && guard->m_metadataCache->isOpen()) {
                guard->m_metadataCache->put(metadataCacheKey(cacheKey), link.toUtf8());
            }
            if (guard->m_controller.isActive() && guard->m_controller.coverCacheKey() == cacheKey) {
                guard->scheduleActivityUpdate();
            }
        });
    });
}

void DiscordRpcService::tryConnectNext()
{
    if (!m_enabled || m_shuttingDown || m_socket.state() != QLocalSocket::UnconnectedState) {
        return;
    }
    if (m_probeQueue.isEmpty()) {
        m_probeQueue = candidateSocketPaths();
    }
    if (m_probeQueue.isEmpty()) {
        return;
    }
    const QString nextPath = m_probeQueue.takeFirst();
    m_handshakeSent = false;
    m_ready = false;
    m_readBuffer.clear();
    m_socket.connectToServer(nextPath);
}

void DiscordRpcService::closeSocket()
{
    const bool wasReady = m_ready;
    m_handshakeSent = false;
    m_ready = false;
    m_readBuffer.clear();
    m_probeQueue.clear();
    if (m_socket.state() != QLocalSocket::UnconnectedState) {
        m_socket.abort();
    }
    if (wasReady) {
        emit statusChanged();
    }
}

void DiscordRpcService::sendHandshake()
{
    if (m_handshakeSent || m_socket.state() != QLocalSocket::ConnectedState) {
        return;
    }
    QJsonObject payload;
    payload.insert(QStringLiteral("v"), 1);
    payload.insert(QStringLiteral("client_id"), m_clientId);
    m_socket.write(encodeFrame(kOpcodeHandshake, payload));
    m_socket.flush();
    m_handshakeSent = true;
}

void DiscordRpcService::sendSetActivity(const QJsonObject &activity, bool flushSync)
{
    if (!m_ready || m_socket.state() != QLocalSocket::ConnectedState) {
        return;
    }
    QJsonObject args;
    args.insert(QStringLiteral("pid"), static_cast<qint64>(QCoreApplication::applicationPid()));
    if (activity.isEmpty()) {
        args.insert(QStringLiteral("activity"), QJsonValue::Null);
    } else {
        args.insert(QStringLiteral("activity"), activity);
    }

    QJsonObject frame;
    frame.insert(QStringLiteral("cmd"), QStringLiteral("SET_ACTIVITY"));
    frame.insert(QStringLiteral("args"), args);
    frame.insert(QStringLiteral("nonce"), QUuid::createUuid().toString(QUuid::WithoutBraces));

    m_socket.write(encodeFrame(kOpcodeFrame, frame));
    if (flushSync) {
        m_socket.waitForBytesWritten(200);
    }
}

void DiscordRpcService::clearActivity(bool flushSync)
{
    sendSetActivity({}, flushSync);
}

void DiscordRpcService::handleIncomingFrame(std::uint32_t opcode, const QByteArray &payload)
{
    if (opcode == kOpcodeClose) {
        closeSocket();
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(payload);
    const QJsonObject obj = doc.object();

    if (opcode == kOpcodePing) {
        m_socket.write(encodeFrame(kOpcodePong, obj));
        return;
    }

    if (opcode == kOpcodeFrame
        && obj.value(QStringLiteral("cmd")).toString() == QLatin1String("DISPATCH")
        && obj.value(QStringLiteral("evt")).toString() == QLatin1String("READY")) {
        m_ready = true;
        m_reconnectTimer.stop();
        emit statusChanged();
        if (m_controller.isActive()) {
            flushActivityUpdate();
        }
    }
}

QStringList DiscordRpcService::candidateSocketPaths() const
{
    if (!m_socketPathsOverride.isEmpty()) {
        return m_socketPathsOverride;
    }

    QStringList dirs;
    QString runtimeDir = QString::fromLocal8Bit(qgetenv("XDG_RUNTIME_DIR"));
    if (runtimeDir.isEmpty()) {
        runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    }
    if (!runtimeDir.isEmpty()) {
        dirs << runtimeDir
             << QDir(runtimeDir).filePath(QStringLiteral("app/com.discordapp.Discord"))
             << QDir(runtimeDir).filePath(QStringLiteral("app/dev.vencord.Vesktop"))
             << QDir(runtimeDir).filePath(QStringLiteral("snap.discord"));
    }
    dirs << QStringLiteral("/tmp");

    QStringList paths;
    for (const QString &dir : std::as_const(dirs)) {
        for (int i = 0; i < 10; ++i) {
            paths << QDir(dir).filePath(QStringLiteral("discord-ipc-%1").arg(i));
        }
    }
    return paths;
}

DiscordRpcService::ActivitySnapshot DiscordRpcService::captureSnapshot() const
{
    ActivitySnapshot snap;
    snap.active = m_controller.isActive();
    snap.state = m_controller.state();
    snap.mediaType = m_controller.mediaType();
    snap.title = m_controller.title();
    snap.seriesName = m_controller.seriesName();
    snap.seasonNumber = m_controller.seasonNumber();
    snap.episodeNumber = m_controller.episodeNumber();
    snap.productionYear = m_controller.productionYear();
    snap.chapterTitle = m_controller.currentChapterTitle();
    snap.artworkUrl = m_controller.coverArtworkUrl().isEmpty()
        ? m_controller.artworkUrl()
        : m_controller.coverArtworkUrl();
    snap.clientId = m_clientId;
    snap.positionSeconds = m_controller.positionSeconds();
    snap.durationSeconds = m_controller.durationSeconds();
    return snap;
}

} // namespace jellyfinqt::platform::linux_desktop
