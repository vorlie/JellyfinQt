#include "core/cache/ImageCache.hpp"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <utility>
#include <vector>

namespace jellyfinqt::core::cache {

namespace {

QString defaultImageCacheDir()
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.cache/JellyfinQt");
    }
    return QDir(base).filePath(QStringLiteral("images"));
}

} // namespace

ImageCache::ImageCache()
    : ImageCache(defaultImageCacheDir(), kDefaultMaxRamBytes, kDefaultMaxDiskBytes)
{
}

ImageCache::ImageCache(QString cacheDirPath, std::int64_t maxRamBytes, std::int64_t maxDiskBytes)
    : m_cacheDirPath(std::move(cacheDirPath))
    , m_maxDiskBytes(maxDiskBytes > 0 ? maxDiskBytes : kDefaultMaxDiskBytes)
    , m_ramCache(static_cast<qsizetype>(maxRamBytes > 0 ? maxRamBytes : kDefaultMaxRamBytes))
{
    QDir(m_cacheDirPath).mkpath(QStringLiteral("."));
}

QString ImageCache::makeKey(const QString &serverId,
                            const QString &itemId,
                            const QString &imageType,
                            const QString &tag,
                            int maxWidth)
{
    const QByteArray raw = QStringLiteral("%1|%2|%3|%4|%5")
                               .arg(serverId, itemId, imageType, tag)
                               .arg(maxWidth)
                               .toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(raw, QCryptographicHash::Sha256).toHex());
}

QString ImageCache::diskPathForKey(const QString &key) const
{
    return QDir(m_cacheDirPath).filePath(key + QStringLiteral(".img"));
}

std::optional<QByteArray> ImageCache::lookup(const QString &key)
{
    if (key.isEmpty()) {
        return std::nullopt;
    }

    QMutexLocker lock(&m_mutex);
    const QString path = diskPathForKey(key);
    auto touchDiskMtime = [&path]() {
        QFile touchFile(path);
        if (touchFile.exists() && touchFile.open(QIODevice::ReadWrite)) {
            touchFile.setFileTime(QDateTime::currentDateTimeUtc(), QFileDevice::FileModificationTime);
            touchFile.close();
        }
    };

    if (const QByteArray *cached = m_ramCache.object(key)) {
        touchDiskMtime();
        return *cached;
    }

    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }

    const QByteArray bytes = file.readAll();
    file.close();
    if (bytes.isEmpty()) {
        return std::nullopt;
    }

    touchDiskMtime();
    m_ramCache.insert(key, new QByteArray(bytes), static_cast<qsizetype>(bytes.size()));
    return bytes;
}

void ImageCache::store(const QString &key, const QByteArray &bytes)
{
    if (key.isEmpty() || bytes.isEmpty()) {
        return;
    }

    QMutexLocker lock(&m_mutex);
    QDir dir(m_cacheDirPath);
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }

    m_ramCache.insert(key, new QByteArray(bytes), static_cast<qsizetype>(bytes.size()));

    QSaveFile file(diskPathForKey(key));
    if (file.open(QIODevice::WriteOnly)) {
        if (file.write(bytes) == bytes.size()) {
            file.commit();
        } else {
            file.cancelWriting();
        }
    }

    evictIfNeededLocked();
}

void ImageCache::clear()
{
    QMutexLocker lock(&m_mutex);
    m_ramCache.clear();

    QDir dir(m_cacheDirPath);
    const QFileInfoList entries = dir.entryInfoList(QStringList{QStringLiteral("*.img")}, QDir::Files);
    for (const auto &info : entries) {
        QFile::remove(info.absoluteFilePath());
    }
}

QString ImageCache::cacheDirPath() const
{
    return m_cacheDirPath;
}

std::int64_t ImageCache::totalDiskBytes() const
{
    QMutexLocker lock(&m_mutex);
    QDir dir(m_cacheDirPath);
    const QFileInfoList entries = dir.entryInfoList(QStringList{QStringLiteral("*.img")}, QDir::Files);
    std::int64_t total = 0;
    for (const auto &info : entries) {
        total += info.size();
    }
    return total;
}

void ImageCache::evictIfNeededLocked()
{
    QDir dir(m_cacheDirPath);
    QFileInfoList entries = dir.entryInfoList(QStringList{QStringLiteral("*.img")}, QDir::Files);

    std::int64_t totalBytes = 0;
    for (const auto &info : entries) {
        totalBytes += info.size();
    }
    if (totalBytes <= m_maxDiskBytes) {
        return;
    }

    std::vector<QFileInfo> sorted(entries.begin(), entries.end());
    std::sort(sorted.begin(), sorted.end(), [](const QFileInfo &a, const QFileInfo &b) {
        return a.lastModified() < b.lastModified();
    });

    for (const auto &info : sorted) {
        if (totalBytes <= m_maxDiskBytes) {
            break;
        }
        const std::int64_t sz = info.size();
        if (QFile::remove(info.absoluteFilePath())) {
            totalBytes -= sz;
        }
    }
}

} // namespace jellyfinqt::core::cache
