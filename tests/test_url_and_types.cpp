#include "core/jellyfin/JellyfinTypes.hpp"
#include "core/jellyfin/UrlUtils.hpp"

#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

using namespace jellyfinqt::core::jellyfin;

class TestUrlAndTypes final : public QObject {
    Q_OBJECT

private slots:
    void normalizeServerUrlHandlesDefaultsAndSubpaths()
    {
        QCOMPARE(normalizeServerUrl(QStringLiteral("localhost")), QStringLiteral("http://localhost:8096"));
        QCOMPARE(normalizeServerUrl(QStringLiteral("192.168.1.20:8097/")), QStringLiteral("http://192.168.1.20:8097"));
        QCOMPARE(normalizeServerUrl(QStringLiteral("https://media.example.com/jellyfin/")),
                 QStringLiteral("https://media.example.com/jellyfin"));
        QCOMPARE(normalizeServerUrl(QStringLiteral("   ")), QString());
        QCOMPARE(normalizeServerUrl(QStringLiteral("ftp://example.com")), QString());
    }

    void buildApiUrlPreservesProxyPath()
    {
        const QUrl url = buildApiUrl(QStringLiteral("https://media.example.com/jellyfin"),
                                     QStringLiteral("/System/Info/Public"));
        QCOMPARE(url.toString(), QStringLiteral("https://media.example.com/jellyfin/System/Info/Public"));
    }

    void buildAuthorizationHeaderFormatsMediaBrowserScheme()
    {
        const QString noToken = buildAuthorizationHeader(
            QStringLiteral("JellyfinQt"), QStringLiteral("Arch"), QStringLiteral("dev-1"), QStringLiteral("0.1.0"));
        QCOMPARE(noToken,
                 QStringLiteral("MediaBrowser Client=\"JellyfinQt\", Device=\"Arch\", DeviceId=\"dev-1\", Version=\"0.1.0\""));

        const QString withToken = buildAuthorizationHeader(
            QStringLiteral("JellyfinQt"), QStringLiteral("Arch"), QStringLiteral("dev-1"), QStringLiteral("0.1.0"), QStringLiteral("abc123"));
        QCOMPARE(withToken,
                 QStringLiteral("MediaBrowser Client=\"JellyfinQt\", Device=\"Arch\", DeviceId=\"dev-1\", Version=\"0.1.0\", Token=\"abc123\""));
    }

    void jellyfinTicksConvertsAccurately()
    {
        constexpr auto ticks = JellyfinTicks::fromSeconds(12.5);
        QCOMPARE(ticks.value, std::int64_t{125'000'000});
        QCOMPARE(ticks.toSeconds(), 12.5);
    }

    void mediaItemParsesDtoFields()
    {
        QJsonObject userData;
        userData.insert(QStringLiteral("PlaybackPositionTicks"), 420'000'000);
        userData.insert(QStringLiteral("Played"), false);

        QJsonObject imageTags;
        imageTags.insert(QStringLiteral("Primary"), QStringLiteral("img-tag-1"));

        QJsonObject json;
        json.insert(QStringLiteral("Id"), QStringLiteral("item-99"));
        json.insert(QStringLiteral("Name"), QStringLiteral("Spirited Away"));
        json.insert(QStringLiteral("Type"), QStringLiteral("Movie"));
        json.insert(QStringLiteral("ProductionYear"), 2001);
        json.insert(QStringLiteral("RunTimeTicks"), 75'000'000'000LL);
        json.insert(QStringLiteral("UserData"), userData);
        json.insert(QStringLiteral("ImageTags"), imageTags);
        json.insert(QStringLiteral("BackdropImageTags"), QJsonArray{QStringLiteral("bd-tag-1")});

        const MediaItem item = MediaItem::fromJson(json);
        QCOMPARE(item.id, QStringLiteral("item-99"));
        QCOMPARE(item.name, QStringLiteral("Spirited Away"));
        QCOMPARE(item.productionYear, 2001);
        QCOMPARE(item.playbackPositionTicks.toSeconds(), 42.0);
        QCOMPARE(item.primaryImageTag, QStringLiteral("img-tag-1"));
        QCOMPARE(item.backdropImageTag, QStringLiteral("bd-tag-1"));
    }
};

QTEST_GUILESS_MAIN(TestUrlAndTypes)
#include "test_url_and_types.moc"
