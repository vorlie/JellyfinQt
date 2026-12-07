#include "core/cache/ImageCache.hpp"
#include "core/cache/MetadataCache.hpp"

#include <QDir>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

using namespace jellyfinqt::core::cache;

class TestCache final : public QObject {
    Q_OBJECT

private slots:
    void imageCacheStoresPersistsAndEvictsLru()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        const QString k1 = ImageCache::makeKey(QStringLiteral("srv"), QStringLiteral("item1"),
                                               QStringLiteral("Primary"), QStringLiteral("tagA"), 400);
        const QString k2 = ImageCache::makeKey(QStringLiteral("srv"), QStringLiteral("item1"),
                                               QStringLiteral("Primary"), QStringLiteral("tagB"), 400);
        const QString k3 = ImageCache::makeKey(QStringLiteral("srv"), QStringLiteral("item2"),
                                               QStringLiteral("Primary"), QStringLiteral("tagC"), 400);
        QVERIFY(k1 != k2);

        const QByteArray payload1(600, 'a');
        const QByteArray payload2(600, 'b');
        const QByteArray payload3(600, 'c');

        {
            // Max RAM 2KB, Max Disk 1300 bytes -> holds at most 2 files (1200 bytes)
            ImageCache cache(tempDir.path(), 2048, 1300);
            cache.store(k1, payload1);
            QThread::msleep(20);
            cache.store(k2, payload2);
            QThread::msleep(20);

            // Touch k1 so k2 becomes least-recently-used on disk.
            QCOMPARE(cache.lookup(k1), std::optional<QByteArray>(payload1));
            QThread::msleep(20);

            // Storing k3 pushes total to 1800 > 1300, evicting k2 (oldest disk mtime).
            cache.store(k3, payload3);
            QVERIFY(cache.totalDiskBytes() <= 1300);
        }

        // Fresh instance verifies disk persistence
        ImageCache reopened(tempDir.path(), 2048, 1300);
        QCOMPARE(reopened.lookup(k1), std::optional<QByteArray>(payload1));
        QCOMPARE(reopened.lookup(k3), std::optional<QByteArray>(payload3));
    }

    void metadataCacheRoundTripsAndClearsScope()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = QDir(tempDir.path()).filePath(QStringLiteral("meta.sqlite"));

        {
            MetadataCache cache(dbPath);
            QVERIFY(cache.open());
            QVERIFY(cache.put(QStringLiteral("srv1|u1|home|resume"), QByteArrayLiteral("[1,2,3]")));
            QVERIFY(cache.put(QStringLiteral("srv1|u1|home|nextup"), QByteArrayLiteral("[4,5]")));
            QVERIFY(cache.put(QStringLiteral("srv2|u2|home|resume"), QByteArrayLiteral("[9]")));

            QCOMPARE(cache.get(QStringLiteral("srv1|u1|home|resume")),
                     std::optional<QByteArray>(QByteArrayLiteral("[1,2,3]")));

            QVERIFY(cache.clearScope(QStringLiteral("srv1|u1|")));
            QCOMPARE(cache.get(QStringLiteral("srv1|u1|home|resume")), std::nullopt);
            QCOMPARE(cache.get(QStringLiteral("srv1|u1|home|nextup")), std::nullopt);
            QCOMPARE(cache.get(QStringLiteral("srv2|u2|home|resume")),
                     std::optional<QByteArray>(QByteArrayLiteral("[9]")));
        }

        // Reopen verifies SQLite persistence across runs
        MetadataCache reopened(dbPath);
        QVERIFY(reopened.open());
        QCOMPARE(reopened.get(QStringLiteral("srv2|u2|home|resume")),
                 std::optional<QByteArray>(QByteArrayLiteral("[9]")));
    }
};

QTEST_GUILESS_MAIN(TestCache)
#include "test_cache.moc"
