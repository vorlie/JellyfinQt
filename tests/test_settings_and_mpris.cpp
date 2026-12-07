#include "core/cache/MetadataCache.hpp"
#include "core/config/AppConfig.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/playback/IPlaybackBackend.hpp"
#include "core/playback/PlaybackController.hpp"
#include "mock_server/MockJellyfinServer.hpp"
#include "platform/linux/DiscordRpcService.hpp"
#include "platform/linux/MprisService.hpp"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>

#include <utility>

using namespace jellyfinqt::core::cache;
using namespace jellyfinqt::core::config;
using namespace jellyfinqt::core::jellyfin;
using namespace jellyfinqt::core::playback;
using namespace jellyfinqt::platform::linux_desktop;
using namespace jellyfinqt::tests;

namespace {

class StubBackend final : public IPlaybackBackend {
    Q_OBJECT

public:
    explicit StubBackend(QObject *parent = nullptr)
        : IPlaybackBackend(parent)
    {
    }

    void load(const MediaLoadRequest &req) override
    {
        m_pos = req.startSeconds;
        m_dur = 7200.0;
        m_state = PlaybackState::Playing;
        emit durationChanged(m_dur);
        emit positionChanged(m_pos);
        emit stateChanged(m_state);
    }

    void play() override
    {
        m_state = PlaybackState::Playing;
        emit stateChanged(m_state);
    }

    void pause() override
    {
        m_state = PlaybackState::Paused;
        emit stateChanged(m_state);
    }

    void togglePause() override
    {
        if (m_state == PlaybackState::Paused) {
            play();
        } else {
            pause();
        }
    }

    void stop() override
    {
        m_state = PlaybackState::Idle;
        emit stateChanged(m_state);
    }

    void seekAbsolute(double seconds) override
    {
        m_pos = qMax(0.0, seconds);
        emit positionChanged(m_pos);
    }

    void seekRelative(double deltaSeconds) override
    {
        seekAbsolute(m_pos + deltaSeconds);
    }

    void setVolume(int volume) override
    {
        m_volume = qBound(0, volume, 100);
        emit volumeChanged(m_volume);
    }

    void setMuted(bool muted) override
    {
        m_muted = muted;
        emit mutedChanged(m_muted);
    }

    void setAudioTrack(int) override {}
    void setSubtitleTrack(int) override {}
    void addExternalSubtitle(const QUrl &, const QString &, const QString &) override {}
    void setHardwareDecodingEnabled(bool) override {}

    PlaybackState state() const override { return m_state; }
    double positionSeconds() const override { return m_pos; }
    double durationSeconds() const override { return m_dur; }
    int volume() const override { return m_volume; }
    bool isMuted() const override { return m_muted; }
    QVector<PlaybackTrack> tracks() const override { return {}; }
    int activeAudioTrack() const override { return -1; }
    int activeSubtitleTrack() const override { return -1; }
    QString hwdecActive() const override { return QStringLiteral("vaapi"); }

private:
    PlaybackState m_state = PlaybackState::Idle;
    double m_pos = 0.0;
    double m_dur = 0.0;
    int m_volume = 100;
    bool m_muted = false;
};

} // namespace

class TestSettingsAndMpris final : public QObject {
    Q_OBJECT

private slots:
    void appConfigPersistsPlaybackSettings()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        {
            AppConfig cfg(tempDir.path());
            QVERIFY(cfg.load());
            QVERIFY(cfg.hardwareDecodingEnabled());
            QCOMPARE(cfg.maxStreamingBitrate(), AppConfig::kDefaultMaxStreamingBitrate);
            QVERIFY(cfg.inhibitIdleDuringPlayback());
            QVERIFY(cfg.discordRpcEnabled());
            QCOMPARE(cfg.discordClientId(), QStringLiteral("1275858198590394378"));
            QVERIFY(cfg.imgurClientId().isEmpty());

            cfg.setHardwareDecodingEnabled(false);
            cfg.setMaxStreamingBitrate(20'000'000);
            cfg.setInhibitIdleDuringPlayback(false);
            cfg.setDiscordRpcEnabled(false);
            cfg.setDiscordClientId(QStringLiteral("123456789012345678"));
            cfg.setImgurClientId(QStringLiteral("abcdef012345"));
            QVERIFY(cfg.save());
        }

        AppConfig reloaded(tempDir.path());
        QVERIFY(reloaded.load());
        QVERIFY(!reloaded.hardwareDecodingEnabled());
        QCOMPARE(reloaded.maxStreamingBitrate(), 20'000'000);
        QVERIFY(!reloaded.inhibitIdleDuringPlayback());
        QVERIFY(!reloaded.discordRpcEnabled());
        QCOMPARE(reloaded.discordClientId(), QStringLiteral("123456789012345678"));
        QCOMPARE(reloaded.imgurClientId(), QStringLiteral("abcdef012345"));
    }

    void mprisReflectsPlaybackStateMetadataAndControls()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-mpris"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        StubBackend backend;
        PlaybackController controller(client, backend);
        MprisService mpris(controller);

        QCOMPARE(mpris.playbackStatus(), QStringLiteral("Stopped"));
        QVERIFY(!mpris.isActive());

        controller.playItem(QStringLiteral("mov-1"), JellyfinTicks::fromSeconds(60.0));
        QTRY_COMPARE(mpris.playbackStatus(), QStringLiteral("Playing"));
        QVERIFY(mpris.isActive());

        const QVariantMap meta = mpris.metadata();
        QCOMPARE(meta.value(QStringLiteral("xesam:title")).toString(), QStringLiteral("Arrival"));
        QCOMPARE(meta.value(QStringLiteral("mpris:length")).toLongLong(), 7'200'000'000LL);
        QVERIFY(meta.value(QStringLiteral("mpris:artUrl")).toString().contains(QStringLiteral("/Items/mov-1/Images/Primary")));

        mpris.handlePlayPause();
        QCOMPARE(mpris.playbackStatus(), QStringLiteral("Paused"));

        mpris.handleSetPosition(300'000'000LL);
        QCOMPARE(mpris.positionMicroseconds(), 300'000'000LL);

        mpris.handleSeek(15'000'000LL);
        QCOMPARE(mpris.positionMicroseconds(), 315'000'000LL);

        mpris.handleSetVolume(0.5);
        QCOMPARE(mpris.volume(), 0.5);

        mpris.handleStop();
        QCOMPARE(mpris.playbackStatus(), QStringLiteral("Stopped"));
        QVERIFY(!mpris.isActive());

        // Episode playback enables CanGoPrevious / CanGoNext and Previous() / Next()
        controller.playItem(QStringLiteral("ep-2"), {});
        QTRY_VERIFY(mpris.canGoPrevious());
        QVERIFY(!mpris.canGoNext());

        mpris.handlePrevious();
        QTRY_VERIFY(mpris.canGoNext());
        QCOMPARE(controller.itemId(), QStringLiteral("ep-1"));
        QVERIFY(!mpris.canGoPrevious());

        mpris.handleNext();
        QTRY_VERIFY(mpris.canGoPrevious());
        QCOMPARE(controller.itemId(), QStringLiteral("ep-2"));
        QVERIFY(!mpris.canGoNext());

        mpris.handleStop();
        QCOMPARE(mpris.playbackStatus(), QStringLiteral("Stopped"));
    }

    void discordRpcSendsWatchingActivityOverLocalIpc()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString socketPath = QDir(tempDir.path()).filePath(QStringLiteral("d0"));

        QLocalServer ipcServer;
        QVERIFY(ipcServer.listen(socketPath));

        struct ReceivedFrame {
            quint32 opcode = 0;
            QJsonObject json;
        };
        QVector<ReceivedFrame> frames;
        QByteArray serverBuf;
        QLocalSocket *serverConn = nullptr;

        connect(&ipcServer, &QLocalServer::newConnection, this, [&]() {
            serverConn = ipcServer.nextPendingConnection();
            connect(serverConn, &QLocalSocket::readyRead, this, [&]() {
                serverBuf.append(serverConn->readAll());
                while (serverBuf.size() >= 8) {
                    const auto opcode = qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(serverBuf.constData()));
                    const auto len = qFromLittleEndian<quint32>(reinterpret_cast<const uchar *>(serverBuf.constData() + 4));
                    if (serverBuf.size() < static_cast<qsizetype>(8 + len)) {
                        return;
                    }
                    const QByteArray payload = serverBuf.mid(8, static_cast<qsizetype>(len));
                    serverBuf.remove(0, static_cast<qsizetype>(8 + len));
                    frames.push_back({opcode, QJsonDocument::fromJson(payload).object()});

                    if (opcode == 0) {
                        const QJsonObject ready{
                            {QStringLiteral("cmd"), QStringLiteral("DISPATCH")},
                            {QStringLiteral("evt"), QStringLiteral("READY")},
                            {QStringLiteral("data"), QJsonObject{{QStringLiteral("v"), 1}}},
                        };
                        serverConn->write(DiscordRpcService::encodeFrame(1, ready));
                        serverConn->flush();
                    }
                }
            });
        });

        MockJellyfinServer server;
        QVERIFY(server.start());

        MetadataCache metadataCache(QDir(tempDir.path()).filePath(QStringLiteral("meta.sqlite")));
        QVERIFY(metadataCache.open());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-discord"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        // Default large_image asset is used when artworkUrl is local and clientId is default
        {
            DiscordRpcService::ActivitySnapshot localSnap;
            localSnap.active = true;
            localSnap.state = PlaybackState::Playing;
            localSnap.mediaType = QStringLiteral("Movie");
            localSnap.title = QStringLiteral("Arrival");
            localSnap.artworkUrl = QStringLiteral("http://127.0.0.1:8096/Items/mov-1/Images/Primary");
            localSnap.clientId = QString::fromLatin1(AppConfig::kDefaultDiscordClientId);
            const QJsonObject defaultObj = DiscordRpcService::buildActivityObject(localSnap, 1700000000);
            QCOMPARE(defaultObj.value(QStringLiteral("assets")).toObject()
                         .value(QStringLiteral("large_image")).toString(),
                     QStringLiteral("org_jellyfinqt_jellyfinqt"));
        }

        StubBackend backend;
        PlaybackController controller(client, backend);
        DiscordRpcService rpc(controller, &client, &metadataCache);
        rpc.setSocketPathsOverride({socketPath});
        rpc.setClientId(QStringLiteral("1275858198590394378"));
        rpc.setImgurClientId(QStringLiteral("test-imgur-client-id"));
        rpc.setImgurUploadUrlOverride(QUrl(server.baseUrl() + QStringLiteral("/3/image")));
        rpc.setEnabled(true);

        // Wait for handshake + READY
        QTRY_VERIFY(rpc.isConnected());
        QCOMPARE(rpc.statusText(), QStringLiteral("Connected"));
        QVERIFY(!frames.isEmpty());
        QCOMPARE(frames.first().opcode, 0u);
        QCOMPARE(frames.first().json.value(QStringLiteral("client_id")).toString(),
                 QStringLiteral("1275858198590394378"));

        const int baselineCount = frames.size();

        // Play a TV episode ("Andor", S01E02 - "Episode Two")
        controller.playItem(QStringLiteral("ep-2"), JellyfinTicks::fromSeconds(30.0));
        QTRY_VERIFY(frames.size() > baselineCount);

        const auto latestActivityFrame = [&]() -> QJsonObject {
            for (qsizetype i = frames.size() - 1; i >= 0; --i) {
                if (frames.at(i).opcode == 1
                    && frames.at(i).json.value(QStringLiteral("cmd")).toString() == QLatin1String("SET_ACTIVITY")) {
                    return frames.at(i).json;
                }
            }
            return {};
        };

        QTRY_VERIFY(!latestActivityFrame().isEmpty());
        QJsonObject activity = latestActivityFrame()
                                   .value(QStringLiteral("args")).toObject()
                                   .value(QStringLiteral("activity")).toObject();
        QCOMPARE(activity.value(QStringLiteral("type")).toInt(), 3);
        QCOMPARE(activity.value(QStringLiteral("status_display_type")).toInt(), 2);
        QCOMPARE(activity.value(QStringLiteral("details")).toString(), QStringLiteral("Andor"));
        QVERIFY(activity.value(QStringLiteral("state")).toString().contains(QStringLiteral("S01E02")));
        QVERIFY(!activity.contains(QStringLiteral("name")));
        const QJsonObject ts = activity.value(QStringLiteral("timestamps")).toObject();
        QCOMPARE(ts.value(QStringLiteral("end")).toInteger() - ts.value(QStringLiteral("start")).toInteger(), 7200LL);

        // Wait for cover fetch + Imgur upload + Discord large_image update + SQLite persistence
        QTRY_VERIFY([&]() {
            const QJsonObject current = latestActivityFrame()
                                            .value(QStringLiteral("args")).toObject()
                                            .value(QStringLiteral("activity")).toObject();
            return current.value(QStringLiteral("assets")).toObject()
                       .value(QStringLiteral("large_image")).toString()
                == QLatin1String("https://i.imgur.com/mockcover.jpg");
        }());

        bool sawSeriesImageFetch = false;
        bool sawImgurUpload = false;
        for (const auto &r : server.requests()) {
            if (r.method == QLatin1String("GET") && r.path == QLatin1String("/Items/ser-1/Images/Primary")) {
                sawSeriesImageFetch = true;
            } else if (r.method == QLatin1String("POST")
                       && r.path == QLatin1String("/3/image")
                       && r.headers.value(QStringLiteral("authorization")) == QLatin1String("Client-ID test-imgur-client-id")) {
                sawImgurUpload = true;
            }
        }
        QVERIFY(sawSeriesImageFetch);
        QVERIFY(sawImgurUpload);
        const auto cachedCover = metadataCache.get(QStringLiteral("imgur|v1|ser-1|tag-ser-1"));
        QVERIFY(cachedCover.has_value());
        QCOMPARE(QString::fromUtf8(*cachedCover), QStringLiteral("https://i.imgur.com/mockcover.jpg"));

        // Pause -> timestamps omitted and state prefixed with "Paused"
        const int beforePauseCount = frames.size();
        controller.togglePause();
        QTRY_VERIFY(frames.size() > beforePauseCount);
        activity = latestActivityFrame()
                       .value(QStringLiteral("args")).toObject()
                       .value(QStringLiteral("activity")).toObject();
        QVERIFY(!activity.contains(QStringLiteral("timestamps")));
        QVERIFY(activity.value(QStringLiteral("state")).toString().startsWith(QStringLiteral("Paused")));

        // Stop -> sends activity: null
        const int beforeStopCount = frames.size();
        controller.stop();
        QTRY_VERIFY(frames.size() > beforeStopCount);
        const QJsonValue clearedActivity = latestActivityFrame()
                                               .value(QStringLiteral("args")).toObject()
                                               .value(QStringLiteral("activity"));
        QVERIFY(clearedActivity.isNull());

        rpc.shutdown();
    }
};

QTEST_GUILESS_MAIN(TestSettingsAndMpris)
#include "test_settings_and_mpris.moc"
