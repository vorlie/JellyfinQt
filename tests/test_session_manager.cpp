#include "core/config/AppConfig.hpp"
#include "core/jellyfin/DiscoveryClient.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/session/ICredentialStore.hpp"
#include "core/session/SessionManager.hpp"
#include "mock_server/MockJellyfinServer.hpp"

#include <QHash>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace jellyfinqt::core::config;
using namespace jellyfinqt::core::jellyfin;
using namespace jellyfinqt::core::session;
using namespace jellyfinqt::tests;

namespace {

class InMemoryCredentialStore final : public ICredentialStore {
public:
    QHash<QString, QString> tokens;

    void writeToken(const QString &key,
                    const QString &token,
                    std::function<void(bool, const QString &)> cb) override
    {
        tokens.insert(key, token);
        cb(true, {});
    }

    void readToken(const QString &key,
                   std::function<void(std::optional<QString>, const QString &)> cb) override
    {
        if (tokens.contains(key)) {
            cb(tokens.value(key), {});
        } else {
            cb(std::nullopt, {});
        }
    }

    void deleteToken(const QString &key,
                     std::function<void(bool, const QString &)> cb) override
    {
        tokens.remove(key);
        cb(true, {});
    }
};

} // namespace

class TestSessionManager final : public QObject {
    Q_OBJECT

private slots:
    void connectLoginRestoreAndLogoutLifecycle()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        InMemoryCredentialStore creds;

        // First session: connect -> login -> persist server & token
        {
            AppConfig config(tempDir.path());
            JellyfinClient client;
            DiscoveryClient discovery;
            SessionManager mgr(config, client, discovery, creds);

            mgr.connectToServer(server.baseUrl());
            QTRY_COMPARE(mgr.state(), SessionManager::State::NeedsAuth);
            QCOMPARE(mgr.publicUsers().size(), 1);
            QVERIFY(mgr.isQuickConnectEnabled());

            mgr.loginWithPassword(QStringLiteral("alice"), QStringLiteral("secret"));
            QTRY_COMPARE(mgr.state(), SessionManager::State::Authenticated);
            QTRY_COMPARE(mgr.libraries().size(), 2);
            QVERIFY(creds.tokens.contains(SessionManager::credentialKey(QStringLiteral("srv-local-123"),
                                                                        QStringLiteral("user-alice-001"))));
        }

        // Second session: automatic restore from AppConfig + credential store
        {
            AppConfig config(tempDir.path());
            JellyfinClient client;
            DiscoveryClient discovery;
            SessionManager mgr(config, client, discovery, creds);

            mgr.restoreSession();
            QTRY_COMPARE(mgr.state(), SessionManager::State::Authenticated);
            QCOMPARE(mgr.currentUser().name, QStringLiteral("alice"));
            QTRY_COMPARE(mgr.libraries().size(), 2);

            mgr.logout();
            QTRY_COMPARE(mgr.state(), SessionManager::State::NeedsAuth);
            QVERIFY(creds.tokens.isEmpty());
        }

        // Third session after logout: should stop at NeedsAuth (no stored token)
        {
            AppConfig config(tempDir.path());
            JellyfinClient client;
            DiscoveryClient discovery;
            SessionManager mgr(config, client, discovery, creds);

            mgr.restoreSession();
            QTRY_COMPARE(mgr.state(), SessionManager::State::NeedsAuth);
        }
    }

    void expiredTokenFallsBackToNeedsAuth()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());
        server.setValidToken(QStringLiteral("server-expected-token"),
                             QStringLiteral("user-alice-001"),
                             QStringLiteral("alice"));

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        AppConfig seedConfig(tempDir.path());
        seedConfig.upsertServer({QStringLiteral("srv-local-123"),
                                 QStringLiteral("Test Jellyfin"),
                                 server.baseUrl(),
                                 QStringLiteral("user-alice-001"),
                                 QStringLiteral("alice")});
        seedConfig.setActiveServerId(QStringLiteral("srv-local-123"));
        QVERIFY(seedConfig.save());

        InMemoryCredentialStore creds;
        const QString key = SessionManager::credentialKey(QStringLiteral("srv-local-123"),
                                                          QStringLiteral("user-alice-001"));
        creds.tokens.insert(key, QStringLiteral("stale-revoked-token"));

        AppConfig config(tempDir.path());
        JellyfinClient client;
        DiscoveryClient discovery;
        SessionManager mgr(config, client, discovery, creds);

        mgr.restoreSession();
        QTRY_COMPARE(mgr.state(), SessionManager::State::NeedsAuth);
        QVERIFY(!creds.tokens.contains(key));
    }

    void quickConnectPollingAuthenticatesAutomatically()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        AppConfig config(tempDir.path());
        JellyfinClient client;
        DiscoveryClient discovery;
        InMemoryCredentialStore creds;
        SessionManager mgr(config, client, discovery, creds);
        mgr.setQuickConnectPollIntervalMs(60);

        mgr.connectToServer(server.baseUrl());
        QTRY_COMPARE(mgr.state(), SessionManager::State::NeedsAuth);

        mgr.startQuickConnect();
        QTRY_COMPARE(mgr.state(), SessionManager::State::QuickConnectPending);
        QCOMPARE(mgr.quickConnectCode(), QStringLiteral("482910"));

        server.setQuickConnectAuthorized(true);
        QTRY_COMPARE(mgr.state(), SessionManager::State::Authenticated);
        QVERIFY(mgr.quickConnectCode().isEmpty());
        QTRY_COMPARE(mgr.libraries().size(), 2);
    }

    void savedServersCanBeSelectedAndRemoved()
    {
        MockJellyfinServer server;
        server.setValidPassword(QStringLiteral("alice"), QStringLiteral("secret"));
        QVERIFY(server.start());

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        AppConfig config(tempDir.path());
        JellyfinClient client;
        DiscoveryClient discovery;
        InMemoryCredentialStore creds;
        SessionManager mgr(config, client, discovery, creds);

        mgr.connectToServer(server.baseUrl());
        QTRY_COMPARE(mgr.state(), SessionManager::State::NeedsAuth);
        mgr.loginWithPassword(QStringLiteral("alice"), QStringLiteral("secret"));
        QTRY_COMPARE(mgr.state(), SessionManager::State::Authenticated);

        QCOMPARE(mgr.savedServers().size(), 1);
        const QString savedId = mgr.savedServers().first().id;

        mgr.disconnectServer();
        QCOMPARE(mgr.state(), SessionManager::State::Disconnected);
        QVERIFY(mgr.serverUrl().isEmpty());

        // Connecting via saved server restores session cleanly
        mgr.connectToSavedServer(savedId);
        QTRY_COMPARE(mgr.state(), SessionManager::State::Authenticated);

        mgr.disconnectServer();
        mgr.removeSavedServer(savedId);
        QVERIFY(mgr.savedServers().isEmpty());
        QVERIFY(creds.tokens.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSessionManager)
#include "test_session_manager.moc"
