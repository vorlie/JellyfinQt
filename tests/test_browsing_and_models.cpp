#include "core/cache/MetadataCache.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "mock_server/MockJellyfinServer.hpp"
#include "ui/models/DetailViewModel.hpp"
#include "ui/models/HomeViewModel.hpp"
#include "ui/models/LibraryViewModel.hpp"
#include "ui/models/MediaListModel.hpp"
#include "ui/models/SearchViewModel.hpp"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

using namespace jellyfinqt::core::cache;
using namespace jellyfinqt::core::jellyfin;
using namespace jellyfinqt::tests;
using namespace jellyfinqt::ui;

class TestBrowsingAndModels final : public QObject {
    Q_OBJECT

private slots:
    void homeViewModelLoadsResumeNextUpAndLatestWithCache()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        MetadataCache cache(QDir(tempDir.path()).filePath(QStringLiteral("meta.sqlite")));
        QVERIFY(cache.open());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-home"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        HomeViewModel home(client, &cache);
        home.setLibraries({
            {QStringLiteral("lib-movies"), QStringLiteral("Movies"), QStringLiteral("movies"), {}},
            {QStringLiteral("lib-shows"), QStringLiteral("TV Shows"), QStringLiteral("tvshows"), {}},
            {QStringLiteral("lib-music"), QStringLiteral("Music"), QStringLiteral("music"), {}},
        });

        home.refresh();
        QTRY_VERIFY(!home.loading());
        QCOMPARE(home.continueWatchingModel()->count(), 1);
        QCOMPARE(home.nextUpModel()->count(), 1);
        // Music library is skipped in video HomeViewModel
        QCOMPARE(home.latestSections().size(), 2);

        auto *firstSection = qobject_cast<LatestLibrarySection *>(home.latestSections().first().value<QObject *>());
        QVERIFY(firstSection != nullptr);
        QCOMPARE(firstSection->itemsModel()->count(), 1);

        // Verify metadata cache was populated
        const QString cacheKey = QStringLiteral("%1|%2|home|resume")
                                     .arg(client.baseUrl(), client.userId());
        QVERIFY(cache.get(cacheKey).has_value());
    }

    void libraryViewModelAndMediaListModelPagination()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-lib"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        LibraryViewModel library(client);
        library.openLibrary(QStringLiteral("lib-movies"), QStringLiteral("Movies"), QStringLiteral("movies"));
        QTRY_VERIFY(!library.loading());
        QCOMPARE(library.totalCount(), 3);
        QCOMPARE(library.itemsModel()->count(), 3);

        // Test incremental fetchMore on MediaListModel directly
        MediaListModel pagedModel;
        int fetchedStart = -1;
        pagedModel.setFetchMoreCallback([&](int nextStart) {
            fetchedStart = nextStart;
            MediaItem extra;
            extra.id = QStringLiteral("extra-1");
            extra.name = QStringLiteral("Extra");
            pagedModel.appendItems({extra}, 2);
            pagedModel.setLoading(false);
        });
        MediaItem first;
        first.id = QStringLiteral("first-1");
        first.name = QStringLiteral("First");
        pagedModel.setItems({first}, 2);
        QVERIFY(pagedModel.canFetchMore(QModelIndex()));
        pagedModel.fetchMore(QModelIndex());
        QCOMPARE(fetchedStart, 1);
        QCOMPARE(pagedModel.count(), 2);
        QVERIFY(!pagedModel.canFetchMore(QModelIndex()));
    }

    void detailViewModelMovieSeriesAndToggles()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-detail"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        DetailViewModel detail(client);

        // Load Movie
        detail.loadItem(QStringLiteral("mov-1"));
        QTRY_VERIFY(!detail.loading());
        QCOMPARE(detail.name(), QStringLiteral("Arrival"));
        QVERIFY(!detail.isSeries());
        QVERIFY(detail.canResume());
        QVERIFY(detail.mediaBadges().contains(QStringLiteral("4K")));
        QVERIFY(detail.mediaBadges().contains(QStringLiteral("HEVC")));

        const bool initialPlayed = detail.played();
        detail.togglePlayed();
        QTRY_COMPARE(detail.played(), !initialPlayed);

        const bool initialFav = detail.isFavorite();
        detail.toggleFavorite();
        QTRY_COMPARE(detail.isFavorite(), !initialFav);

        // Load Series with seasons & episodes
        detail.loadItem(QStringLiteral("ser-1"));
        QTRY_VERIFY(!detail.loading());
        QVERIFY(detail.isSeries());
        QCOMPARE(detail.name(), QStringLiteral("Andor"));
        QCOMPARE(detail.seasonsModel()->count(), 1);
        QCOMPARE(detail.episodesModel()->count(), 2);
    }

    void searchViewModelDebouncesAndFilters()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-search"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        SearchViewModel search(client);
        search.setDebounceMs(20);
        search.setQuery(QStringLiteral("Blade"));

        QTRY_VERIFY(!search.loading() && search.resultsModel()->count() == 1);
        QCOMPARE(search.resultsModel()->data(search.resultsModel()->index(0, 0), MediaListModel::NameRole).toString(),
                 QStringLiteral("Blade Runner 2049"));

        search.setTypeFilter(QStringLiteral("Series"));
        QTRY_VERIFY(!search.loading() && search.resultsModel()->count() == 0);
    }

    void collectionLibraryAndDetailItems()
    {
        MockJellyfinServer server;
        QVERIFY(server.start());

        JellyfinClient client;
        client.setDeviceId(QStringLiteral("dev-collection"));
        client.setBaseUrl(server.baseUrl());
        client.setAccessToken(QStringLiteral("tok-initial-999"));
        client.setUserId(QStringLiteral("user-alice-001"));

        LibraryViewModel library(client);
        library.openLibrary(QStringLiteral("lib-boxsets"), QStringLiteral("Collections"), QStringLiteral("boxsets"));
        QTRY_VERIFY(!library.loading());
        QCOMPARE(library.totalCount(), 1);
        QCOMPARE(library.itemsModel()->count(), 1);
        QCOMPARE(library.itemsModel()->data(library.itemsModel()->index(0, 0), MediaListModel::SubtitleRole).toString(),
                 QStringLiteral("2 items"));

        server.clearRequests();

        DetailViewModel detail(client);
        detail.loadItem(QStringLiteral("box-1"));
        QTRY_VERIFY(!detail.loading());
        QCOMPARE(detail.name(), QStringLiteral("Sci-Fi Classics"));
        QVERIFY(detail.isCollection());
        QVERIFY(!detail.isSeries());
        QVERIFY(!detail.canResume());
        QCOMPARE(detail.collectionItemsModel()->count(), 2);
        QCOMPARE(detail.collectionItemsModel()->data(detail.collectionItemsModel()->index(0, 0), MediaListModel::NameRole).toString(),
                 QStringLiteral("Arrival"));
        QCOMPARE(detail.collectionItemsModel()->data(detail.collectionItemsModel()->index(1, 0), MediaListModel::NameRole).toString(),
                 QStringLiteral("Blade Runner 2049"));

        bool sawChildItemsQuery = false;
        for (const auto &req : server.requests()) {
            if (req.method == QLatin1String("GET")
                && req.path == QStringLiteral("/Users/user-alice-001/Items")
                && req.query.contains(QStringLiteral("ParentId=box-1"))
                && req.query.contains(QStringLiteral("Recursive=false"))) {
                sawChildItemsQuery = true;
            }
        }
        QVERIFY(sawChildItemsQuery);
    }
};

QTEST_GUILESS_MAIN(TestBrowsingAndModels)
#include "test_browsing_and_models.moc"
