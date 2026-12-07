#include "core/jellyfin/DiscoveryClient.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "mock_server/MockJellyfinServer.hpp"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QUdpSocket>
#include <QtTest>

using namespace jellyfinqt::core::jellyfin;
using namespace jellyfinqt::tests;

class TestJellyfinClient final : public QObject {
    Q_OBJECT

private slots:
    void publicInfoUsersAndPasswordAuthFlow()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("test-device-001"));
        client.setDeviceName(QStringLiteral("TestHost"));

        bool infoDone = false;
        ServerPublicInfo info;
        client.fetchPublicSystemInfo(server.baseUrl(), [&](ApiResult<ServerPublicInfo> res) {
            QVERIFY(res.ok());
            info = res.value();
            infoDone = true;
        });
        QTRY_VERIFY(infoDone);
        QCOMPARE(info.id, QStringLiteral("srv-local-123"));
        QCOMPARE(info.serverName, QStringLiteral("Test Jellyfin"));

        // Verify Authorization: MediaBrowser header without legacy X-Emby-* headers.
        QVERIFY(!server.requests().isEmpty());
        const auto &firstHeaders = server.requests().first().headers;
        QVERIFY(firstHeaders.value(QStringLiteral("authorization")).startsWith(QStringLiteral("MediaBrowser Client=\"JellyfinQt\"")));
        QVERIFY(!firstHeaders.contains(QStringLiteral("x-emby-token")));

        // Wrong password yields 401
        bool badAuthDone = false;
        client.authenticateByName(server.baseUrl(), QStringLiteral("alice"), QStringLiteral("wrong"),
                                  [&](ApiResult<AuthResult> res) {
                                      QVERIFY(!res.ok());
                                      QVERIFY(res.error().isUnauthorized());
                                      badAuthDone = true;
                                  });
        QTRY_VERIFY(badAuthDone);

        // Valid password returns token + user
        bool authDone = false;
        AuthResult auth;
        client.authenticateByName(server.baseUrl(), QStringLiteral("alice"), QStringLiteral("secret"),
                                  [&](ApiResult<AuthResult> res) {
                                      QVERIFY(res.ok());
                                      auth = res.value();
                                      authDone = true;
                                  });
        QTRY_VERIFY(authDone);
        QVERIFY(!auth.accessToken.isEmpty());
        QCOMPARE(auth.user.name, QStringLiteral("alice"));

        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(auth.accessToken);
        client.setUserId(auth.user.id);

        // Fetch views
        bool viewsDone = false;
        QVector<LibraryView> views;
        client.fetchUserViews([&](ApiResult<QVector<LibraryView>> res) {
            QVERIFY(res.ok());
            views = res.value();
            viewsDone = true;
        });
        QTRY_VERIFY(viewsDone);
        QCOMPARE(views.size(), 2);
        QCOMPARE(views[0].name, QStringLiteral("Movies"));
        QCOMPARE(views[1].collectionType, QStringLiteral("tvshows"));

        // Logout revokes token; subsequent /Users/Me returns 401
        bool logoutDone = false;
        client.logout([&](ApiResult<Unit> res) {
            QVERIFY(res.ok());
            logoutDone = true;
        });
        QTRY_VERIFY(logoutDone);

        bool meDone = false;
        client.fetchCurrentUser([&](ApiResult<UserProfile> res) {
            QVERIFY(!res.ok());
            QVERIFY(res.error().isUnauthorized());
            meDone = true;
        });
        QTRY_VERIFY(meDone);
    }

    void quickConnectFlow()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("test-device-qc"));

        bool enabledDone = false;
        client.isQuickConnectEnabled(server.baseUrl(), [&](ApiResult<bool> res) {
            QVERIFY(res.ok());
            QVERIFY(res.value());
            enabledDone = true;
        });
        QTRY_VERIFY(enabledDone);

        bool initDone = false;
        QuickConnectState qcState;
        client.initiateQuickConnect(server.baseUrl(), [&](ApiResult<QuickConnectState> res) {
            QVERIFY(res.ok());
            qcState = res.value();
            initDone = true;
        });
        QTRY_VERIFY(initDone);
        QCOMPARE(qcState.code, QStringLiteral("482910"));
        QVERIFY(!qcState.authenticated);

        server.setQuickConnectAuthorized(true);
        bool pollDone = false;
        client.pollQuickConnect(server.baseUrl(), qcState.secret, [&](ApiResult<QuickConnectState> res) {
            QVERIFY(res.ok());
            QVERIFY(res.value().authenticated);
            pollDone = true;
        });
        QTRY_VERIFY(pollDone);

        bool exchangeDone = false;
        client.authenticateWithQuickConnect(server.baseUrl(), qcState.secret, [&](ApiResult<AuthResult> res) {
            QVERIFY(res.ok());
            QVERIFY(!res.value().accessToken.isEmpty());
            exchangeDone = true;
        });
        QTRY_VERIFY(exchangeDone);
    }

    void discoveryClientReceivesUdpServerResponse()
    {
        QUdpSocket responder;
        QVERIFY(responder.bind(QHostAddress::LocalHost, 0));

        QObject::connect(&responder, &QUdpSocket::readyRead, &responder, [&]() {
            while (responder.hasPendingDatagrams()) {
                QByteArray payload;
                payload.resize(static_cast<qsizetype>(responder.pendingDatagramSize()));
                QHostAddress sender;
                quint16 senderPort = 0;
                responder.readDatagram(payload.data(), payload.size(), &sender, &senderPort);
                if (payload == "Who is JellyfinServer?") {
                    QJsonObject reply;
                    reply.insert(QStringLiteral("Id"), QStringLiteral("udp-srv-1"));
                    reply.insert(QStringLiteral("Name"), QStringLiteral("LAN Jellyfin"));
                    reply.insert(QStringLiteral("Address"), QStringLiteral("http://127.0.0.1:8096"));
                    responder.writeDatagram(QJsonDocument(reply).toJson(QJsonDocument::Compact), sender, senderPort);
                }
            }
        });

        DiscoveryClient discovery;
        QSignalSpy finishedSpy(&discovery, &DiscoveryClient::finished);
        discovery.discover(150, QHostAddress::LocalHost, responder.localPort());

        QVERIFY(finishedSpy.wait(1000));
        const auto servers = finishedSpy.first().first().value<QVector<DiscoveredServer>>();
        QCOMPARE(servers.size(), 1);
        QCOMPARE(servers[0].id, QStringLiteral("udp-srv-1"));
        QCOMPARE(servers[0].name, QStringLiteral("LAN Jellyfin"));
    }
};

QTEST_GUILESS_MAIN(TestJellyfinClient)
#include "test_jellyfin_client.moc"
