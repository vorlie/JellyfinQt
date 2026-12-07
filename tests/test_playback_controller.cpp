#include "core/cache/MetadataCache.hpp"
#include "core/jellyfin/DeviceProfile.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/playback/IPlaybackBackend.hpp"
#include "core/playback/PlaybackController.hpp"
#include "mock_server/MockJellyfinServer.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace jellyfinqt::core::cache;
using namespace jellyfinqt::core::jellyfin;
using namespace jellyfinqt::core::playback;
using namespace jellyfinqt::tests;

namespace {

class MockPlaybackBackend final : public IPlaybackBackend {
    Q_OBJECT

public:
    explicit MockPlaybackBackend(QObject *parent = nullptr)
        : IPlaybackBackend(parent)
    {
    }

    QVector<MediaLoadRequest> loadedRequests;
    QVector<QUrl> addedSubtitles;
    bool stoppedCalled = false;

    void load(const MediaLoadRequest &request) override
    {
        loadedRequests.push_back(request);
        stoppedCalled = false;
        m_position = request.startSeconds;
        m_duration = 7200.0;
        m_state = PlaybackState::Loading;
        emit stateChanged(m_state);

        m_tracks = {
            {1, -1, QStringLiteral("audio"), QStringLiteral("English"), QStringLiteral("eng"), QStringLiteral("aac"), true, false, false, {}},
            {2, -1, QStringLiteral("audio"), QStringLiteral("Japanese"), QStringLiteral("jpn"), QStringLiteral("dts"), false, false, false, {}},
            {1, -1, QStringLiteral("sub"), QStringLiteral("English ASS"), QStringLiteral("eng"), QStringLiteral("ass"), false, false, false, {}},
        };
        int nextSubId = 2;
        for (const auto &ext : request.externalSubtitles) {
            PlaybackTrack copy = ext;
            copy.mpvId = nextSubId++;
            m_tracks.push_back(copy);
        }
        m_activeAudio = request.initialAudioMpvId > 0 ? request.initialAudioMpvId : 1;
        m_activeSub = request.initialSubtitleMpvId;
        emit tracksChanged();
        emit activeAudioTrackChanged(m_activeAudio);
        emit activeSubtitleTrackChanged(m_activeSub);

        m_state = PlaybackState::Playing;
        emit durationChanged(m_duration);
        emit positionChanged(m_position);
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
        stoppedCalled = true;
        m_state = PlaybackState::Idle;
        emit stateChanged(m_state);
    }

    void seekAbsolute(double seconds) override
    {
        m_position = qMax(0.0, seconds);
        emit positionChanged(m_position);
    }

    void seekRelative(double deltaSeconds) override
    {
        seekAbsolute(m_position + deltaSeconds);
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

    void setAudioTrack(int mpvId) override
    {
        m_activeAudio = mpvId;
        emit activeAudioTrackChanged(mpvId);
    }

    void setSubtitleTrack(int mpvId) override
    {
        m_activeSub = mpvId;
        emit activeSubtitleTrackChanged(mpvId);
    }

    void addExternalSubtitle(const QUrl &url, const QString &, const QString &) override
    {
        addedSubtitles.push_back(url);
    }

    void setHardwareDecodingEnabled(bool) override {}

    PlaybackState state() const override { return m_state; }
    double positionSeconds() const override { return m_position; }
    double durationSeconds() const override { return m_duration; }
    int volume() const override { return m_volume; }
    bool isMuted() const override { return m_muted; }
    QVector<PlaybackTrack> tracks() const override { return m_tracks; }
    QVector<PlaybackChapter> chapters() const override { return m_chapters; }
    int activeAudioTrack() const override { return m_activeAudio; }
    int activeSubtitleTrack() const override { return m_activeSub; }
    QString hwdecActive() const override { return QStringLiteral("vaapi"); }

    void emitContainerChapters(QVector<PlaybackChapter> chapters)
    {
        m_chapters = std::move(chapters);
        emit chaptersChanged();
    }

private:
    PlaybackState m_state = PlaybackState::Idle;
    double m_position = 0.0;
    double m_duration = 0.0;
    int m_volume = 100;
    bool m_muted = false;
    QVector<PlaybackTrack> m_tracks;
    QVector<PlaybackChapter> m_chapters;
    int m_activeAudio = -1;
    int m_activeSub = -1;
};

} // namespace

class TestPlaybackController final : public QObject {
    Q_OBJECT

private slots:
    void deviceProfileContainsMpvCodecsAndSubtitles()
    {
        const QJsonObject profile = buildMpvDeviceProfile();
        QVERIFY(!profile.value(QStringLiteral("DirectPlayProfiles")).toArray().isEmpty());
        QVERIFY(!profile.value(QStringLiteral("TranscodingProfiles")).toArray().isEmpty());
        QVERIFY(profile.value(QStringLiteral("SubtitleProfiles")).toArray().size() >= 10);
    }

    void directPlayLifecycleReportsStartProgressAndStopped()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-play"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        MockPlaybackBackend backend;
        PlaybackController controller(client, backend);
        controller.setProgressIntervalMs(60);

        // Resume at 120 seconds
        controller.playItem(QStringLiteral("mov-1"), JellyfinTicks::fromSeconds(120.0));
        QTRY_COMPARE(backend.loadedRequests.size(), 1);

        const MediaLoadRequest &req = backend.loadedRequests.first();
        QCOMPARE(controller.playMethod(), QStringLiteral("DirectPlay"));
        QCOMPARE(req.startSeconds, 120.0);
        QVERIFY(req.url.toString().contains(QStringLiteral("/Videos/mov-1/stream")));
        QVERIFY(req.url.toString().contains(QStringLiteral("static=true")));
        // Token must be in Authorization header, never in URL query string
        QVERIFY(!req.url.toString().contains(QStringLiteral("tok-initial-999")));
        QCOMPARE(req.httpHeaders.size(), 1);
        QVERIFY(req.httpHeaders.first().contains(QStringLiteral("Authorization: MediaBrowser")));
        QCOMPARE(req.externalSubtitles.size(), 1);

        // Verify /Sessions/Playing and at least one /Sessions/Playing/Progress arrive
        QTRY_VERIFY([&]() {
            int progressCount = 0;
            bool sawStart = false;
            for (const auto &r : server.requests()) {
                if (r.path == QLatin1String("/Sessions/Playing")) {
                    sawStart = true;
                } else if (r.path == QLatin1String("/Sessions/Playing/Progress")) {
                    ++progressCount;
                }
            }
            return sawStart && progressCount >= 1;
        }());

        // Track switch in DirectPlay updates backend without hitting PlaybackInfo again
        const int prevReqCount = server.requests().size();
        controller.selectAudioTrack(2);
        QCOMPARE(controller.activeAudioTrackId(), 2);
        controller.selectSubtitleTrack(2);
        QCOMPARE(controller.activeSubtitleTrackId(), 2);
        controller.addLocalSubtitle(QUrl::fromLocalFile(QStringLiteral("/tmp/movie.srt")));
        QCOMPARE(backend.addedSubtitles.size(), 1);
        QCOMPARE(server.requests().size(), prevReqCount);

        controller.seekAbsolute(450.0);
        controller.stop();
        QVERIFY(!controller.isActive());
        QVERIFY(backend.stoppedCalled);

        QTRY_VERIFY([&]() {
            for (const auto &r : server.requests()) {
                if (r.path == QLatin1String("/Sessions/Playing/Stopped")) {
                    const QJsonObject body = QJsonDocument::fromJson(r.body).object();
                    return body.value(QStringLiteral("PositionTicks")).toInteger()
                        == JellyfinTicks::fromSeconds(450.0).value;
                }
            }
            return false;
        }());
    }

    void transcodeFlowUsesHlsAndCleansUpActiveEncodings()
    {
        MockJellyfinServer server;
        server.setForceTranscode(true);
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-transcode"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        MockPlaybackBackend backend;
        PlaybackController controller(client, backend);

        controller.playItem(QStringLiteral("mov-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 1);
        QCOMPARE(controller.playMethod(), QStringLiteral("Transcode"));
        QVERIFY(backend.loadedRequests.first().url.toString().contains(QStringLiteral("master.m3u8")));

        // Switching audio track during transcode triggers ActiveEncodings stop + PlaybackInfo renegotiation
        controller.selectAudioTrack(2);
        QTRY_COMPARE(backend.loadedRequests.size(), 2);

        controller.stop();
        QTRY_VERIFY([&]() {
            int deleteEncodingsCount = 0;
            for (const auto &r : server.requests()) {
                if (r.method == QLatin1String("DELETE") && r.path == QLatin1String("/Videos/ActiveEncodings")) {
                    ++deleteEncodingsCount;
                }
            }
            return deleteEncodingsCount >= 2;
        }());
    }

    void chaptersMergeNavigateAndTrackPosition()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-chap"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        MockPlaybackBackend backend;
        PlaybackController controller(client, backend);

        QSignalSpy seekSpy(&controller, &PlaybackController::seeked);

        controller.playItem(QStringLiteral("mov-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 1);
        QCOMPARE(controller.chapters().size(), 3);
        QCOMPARE(controller.chapters().at(0).title, QStringLiteral("Intro"));
        QCOMPARE(controller.chapters().at(1).title, QStringLiteral("Inciting Incident"));
        QCOMPARE(controller.chapters().at(2).title, QStringLiteral("Climax"));
        QCOMPARE(controller.currentChapterIndex(), 0);
        QCOMPARE(controller.currentChapterTitle(), QStringLiteral("Intro"));

        // Container chapters override Jellyfin chapters and backfill blank titles
        backend.emitContainerChapters({
            {0, QStringLiteral("Intro"), 0.0},
            {1, QString(), 600.0},
            {2, QStringLiteral("Finale"), 3600.0},
        });
        QCOMPARE(controller.chapters().size(), 3);
        QCOMPARE(controller.chapters().at(1).title, QStringLiteral("Inciting Incident"));
        QCOMPARE(controller.chapters().at(2).title, QStringLiteral("Finale"));

        // Navigate nextChapter & seekToChapter
        controller.nextChapter();
        QCOMPARE(controller.currentChapterIndex(), 1);
        QCOMPARE(controller.currentChapterTitle(), QStringLiteral("Inciting Incident"));
        QCOMPARE(controller.positionSeconds(), 600.0);
        QCOMPARE(seekSpy.count(), 1);

        // Seeking >3s into a chapter causes previousChapter() to restart the current chapter
        controller.seekAbsolute(615.0);
        QCOMPARE(controller.currentChapterIndex(), 1);
        controller.previousChapter();
        QCOMPARE(controller.positionSeconds(), 600.0);
        QCOMPARE(controller.currentChapterIndex(), 1);

        // Within <=3s of chapter start, previousChapter() jumps to the preceding chapter
        controller.previousChapter();
        QCOMPARE(controller.positionSeconds(), 0.0);
        QCOMPARE(controller.currentChapterIndex(), 0);

        controller.seekToChapter(2);
        QCOMPARE(controller.positionSeconds(), 3600.0);
        QCOMPARE(controller.currentChapterIndex(), 2);
        QCOMPARE(controller.currentChapterTitle(), QStringLiteral("Finale"));

        controller.stop();
        QVERIFY(controller.chapters().isEmpty());
        QCOMPARE(controller.currentChapterIndex(), -1);
    }

    void episodePreviousAndNextSwitchSeamlessly()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-ep"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        MockPlaybackBackend backend;
        PlaybackController controller(client, backend);
        QSignalSpy activeSpy(&controller, &PlaybackController::activeChanged);

        // Playing ep-2 resolves series episodes -> has previous (ep-1), no next
        controller.playItem(QStringLiteral("ep-2"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 1);
        QTRY_VERIFY(controller.hasPreviousEpisode());
        QVERIFY(!controller.hasNextEpisode());
        QCOMPARE(controller.previousEpisodeLabel(), QStringLiteral("S01E01 · Kassa"));
        QCOMPARE(activeSpy.count(), 1);
        QCOMPARE(activeSpy.first().first().toBool(), true);

        // Switch to previous episode cleanly without dropping active state
        controller.playPreviousEpisode();
        QTRY_COMPARE(backend.loadedRequests.size(), 2);
        QCOMPARE(controller.itemId(), QStringLiteral("ep-1"));
        QCOMPARE(controller.title(), QStringLiteral("Kassa"));
        QVERIFY(!controller.hasPreviousEpisode());
        QVERIFY(controller.hasNextEpisode());
        QCOMPARE(controller.nextEpisodeLabel(), QStringLiteral("S01E02 · That Would Be Me"));
        QCOMPARE(activeSpy.count(), 1); // No activeChanged(false) flicker

        // Switch forward back to ep-2 without re-fetching /Shows/ser-1/Episodes
        int episodesRequestsBeforeNext = 0;
        for (const auto &req : server.requests()) {
            if (req.path == QLatin1String("/Shows/ser-1/Episodes")) {
                ++episodesRequestsBeforeNext;
            }
        }
        QCOMPARE(episodesRequestsBeforeNext, 1);

        controller.playNextEpisode();
        QTRY_COMPARE(backend.loadedRequests.size(), 3);
        QCOMPARE(controller.itemId(), QStringLiteral("ep-2"));
        QCOMPARE(controller.title(), QStringLiteral("That Would Be Me"));
        QVERIFY(controller.hasPreviousEpisode());
        QVERIFY(!controller.hasNextEpisode());

        int episodesRequestsAfterNext = 0;
        for (const auto &req : server.requests()) {
            if (req.path == QLatin1String("/Shows/ser-1/Episodes")) {
                ++episodesRequestsAfterNext;
            }
        }
        QCOMPARE(episodesRequestsAfterNext, 1);

        controller.stop();
        QVERIFY(!controller.isActive());
        QCOMPARE(activeSpy.count(), 2);
        QCOMPARE(activeSpy.last().first().toBool(), false);
    }

    void remembersSeriesAudioAndSubtitleAcrossEpisodes()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        MetadataCache cache(tempDir.filePath(QStringLiteral("meta.db")));
        QVERIFY(cache.open());

        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-pref-series"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        MockPlaybackBackend backend;
        PlaybackController controller(client, backend, &cache);

        controller.playItem(QStringLiteral("ep-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 1);
        QCOMPARE(backend.loadedRequests.last().initialAudioMpvId, 1);
        QCOMPARE(backend.loadedRequests.last().initialSubtitleMpvId, -1);

        // Select Japanese audio (mpvId 2) and English ASS subtitle (mpvId 1)
        controller.selectAudioTrack(2);
        controller.selectSubtitleTrack(1);

        // Next episode in same series should automatically restore both
        controller.playItem(QStringLiteral("ep-2"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 2);
        QCOMPARE(backend.loadedRequests.last().initialAudioMpvId, 2);
        QCOMPARE(backend.loadedRequests.last().initialSubtitleMpvId, 1);
        QCOMPARE(backend.loadedRequests.last().disableSubtitles, false);

        // Select external Spanish subtitle (mpvId 2) and switch back to ep-1
        controller.selectSubtitleTrack(2);
        controller.playItem(QStringLiteral("ep-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 3);
        QCOMPARE(backend.loadedRequests.last().initialAudioMpvId, 2);
        QCOMPARE(backend.loadedRequests.last().initialSubtitleMpvId, -1);
        QCOMPARE(backend.loadedRequests.last().externalSubtitles.size(), 1);
        QCOMPARE(backend.loadedRequests.last().externalSubtitles.at(0).isDefault, true);

        controller.stop();
    }

    void remembersSeriesSubtitleOffAcrossEpisodes()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        MetadataCache cache(tempDir.filePath(QStringLiteral("meta.db")));
        QVERIFY(cache.open());

        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-pref-off"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        MockPlaybackBackend backend;
        PlaybackController controller(client, backend, &cache);

        controller.playItem(QStringLiteral("ep-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 1);

        controller.selectSubtitleTrack(-1);

        controller.playItem(QStringLiteral("ep-2"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 2);
        QCOMPARE(backend.loadedRequests.last().disableSubtitles, true);
        QCOMPARE(backend.loadedRequests.last().initialSubtitleMpvId, -1);

        controller.stop();
    }

    void fallsBackWhenSavedSubtitleMissingAndRemembersMovieTracks()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        MetadataCache cache(tempDir.filePath(QStringLiteral("meta.db")));
        QVERIFY(cache.open());

        // Pre-seed a non-matching subtitle preference for series ser-1
        const QJsonObject subPref{
            {QStringLiteral("disabled"), false},
            {QStringLiteral("language"), QStringLiteral("fra")},
            {QStringLiteral("title"), QStringLiteral("French")},
        };
        cache.put(QStringLiteral("trackpref|v1|series|ser-1"),
                  QJsonDocument(QJsonObject{{QStringLiteral("subtitle"), subPref}})
                      .toJson(QJsonDocument::Compact));

        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-pref-fallback"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        MockPlaybackBackend backend;
        PlaybackController controller(client, backend, &cache);

        controller.playItem(QStringLiteral("ep-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 1);
        QCOMPARE(backend.loadedRequests.last().disableSubtitles, false);
        QCOMPARE(backend.loadedRequests.last().initialSubtitleMpvId, -1);

        // Standalone movie item preference memory
        controller.playItem(QStringLiteral("mov-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 2);
        controller.selectAudioTrack(2);
        controller.selectSubtitleTrack(1);
        controller.stop();

        controller.playItem(QStringLiteral("mov-1"), {});
        QTRY_COMPARE(backend.loadedRequests.size(), 3);
        QCOMPARE(backend.loadedRequests.last().initialAudioMpvId, 2);
        QCOMPARE(backend.loadedRequests.last().initialSubtitleMpvId, 1);

        controller.stop();
    }
};

QTEST_GUILESS_MAIN(TestPlaybackController)
#include "test_playback_controller.moc"
