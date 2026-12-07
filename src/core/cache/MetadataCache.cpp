#include "core/cache/MetadataCache.hpp"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

#include <utility>

namespace jellyfinqt::core::cache {

namespace {

QString defaultDbPath()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.cache/JellyfinQt");
    }
    return QDir(base).filePath(QStringLiteral("metadata.sqlite"));
}

} // namespace

MetadataCache::MetadataCache()
    : MetadataCache(defaultDbPath())
{
}

MetadataCache::MetadataCache(QString dbFilePath)
    : m_dbFilePath(std::move(dbFilePath))
    , m_connectionName(QStringLiteral("jellyfinqt_meta_%1")
                           .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
{
}

MetadataCache::~MetadataCache()
{
    {
        QMutexLocker lock(&m_mutex);
        if (m_opened) {
            {
                QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
                if (db.isOpen()) {
                    db.close();
                }
            }
            m_opened = false;
        }
    }
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool MetadataCache::open()
{
    QMutexLocker lock(&m_mutex);
    if (m_opened) {
        return true;
    }

    const QFileInfo info(m_dbFilePath);
    if (!info.dir().exists()) {
        info.dir().mkpath(QStringLiteral("."));
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(m_dbFilePath);
    if (!db.open()) {
        return false;
    }

    QSqlQuery pragmaQuery(db);
    pragmaQuery.exec(QStringLiteral("PRAGMA journal_mode=WAL;"));
    pragmaQuery.exec(QStringLiteral("PRAGMA synchronous=NORMAL;"));

    QSqlQuery ddl(db);
    if (!ddl.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS metadata_cache ("
            "cache_key TEXT PRIMARY KEY, "
            "payload BLOB NOT NULL, "
            "updated_at INTEGER NOT NULL)"))) {
        db.close();
        return false;
    }

    m_opened = true;
    return true;
}

bool MetadataCache::isOpen() const
{
    QMutexLocker lock(&m_mutex);
    return m_opened;
}

QString MetadataCache::dbFilePath() const
{
    return m_dbFilePath;
}

bool MetadataCache::put(const QString &cacheKey, const QByteArray &payload)
{
    if (cacheKey.isEmpty()) {
        return false;
    }
    QMutexLocker lock(&m_mutex);
    if (!m_opened) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "INSERT INTO metadata_cache (cache_key, payload, updated_at) "
        "VALUES (:key, :payload, :ts) "
        "ON CONFLICT(cache_key) DO UPDATE SET payload = excluded.payload, updated_at = excluded.updated_at"));
    q.bindValue(QStringLiteral(":key"), cacheKey);
    q.bindValue(QStringLiteral(":payload"), payload);
    q.bindValue(QStringLiteral(":ts"), QDateTime::currentSecsSinceEpoch());
    return q.exec();
}

std::optional<QByteArray> MetadataCache::get(const QString &cacheKey) const
{
    if (cacheKey.isEmpty()) {
        return std::nullopt;
    }
    QMutexLocker lock(&m_mutex);
    if (!m_opened) {
        return std::nullopt;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT payload FROM metadata_cache WHERE cache_key = :key"));
    q.bindValue(QStringLiteral(":key"), cacheKey);
    if (!q.exec() || !q.next()) {
        return std::nullopt;
    }
    return q.value(0).toByteArray();
}

bool MetadataCache::clearScope(const QString &keyPrefix)
{
    QMutexLocker lock(&m_mutex);
    if (!m_opened) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("DELETE FROM metadata_cache WHERE cache_key LIKE :prefix"));
    q.bindValue(QStringLiteral(":prefix"), keyPrefix + QLatin1Char('%'));
    return q.exec();
}

bool MetadataCache::clearAll()
{
    QMutexLocker lock(&m_mutex);
    if (!m_opened) {
        return false;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery q(db);
    return q.exec(QStringLiteral("DELETE FROM metadata_cache"));
}

} // namespace jellyfinqt::core::cache
