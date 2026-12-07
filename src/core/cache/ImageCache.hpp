#pragma once

#include <QByteArray>
#include <QCache>
#include <QMutex>
#include <QString>

#include <cstdint>
#include <optional>

namespace jellyfinqt::core::cache {

class ImageCache final {
public:
    static constexpr std::int64_t kDefaultMaxRamBytes = 64 * 1024 * 1024;
    static constexpr std::int64_t kDefaultMaxDiskBytes = 256 * 1024 * 1024;

    ImageCache();
    explicit ImageCache(QString cacheDirPath,
                        std::int64_t maxRamBytes = kDefaultMaxRamBytes,
                        std::int64_t maxDiskBytes = kDefaultMaxDiskBytes);

    static QString makeKey(const QString &serverId,
                           const QString &itemId,
                           const QString &imageType,
                           const QString &tag,
                           int maxWidth);

    std::optional<QByteArray> lookup(const QString &key);
    void store(const QString &key, const QByteArray &bytes);
    void clear();

    QString cacheDirPath() const;
    std::int64_t totalDiskBytes() const;

private:
    QString diskPathForKey(const QString &key) const;
    void evictIfNeededLocked();

    QString m_cacheDirPath;
    std::int64_t m_maxDiskBytes = kDefaultMaxDiskBytes;
    mutable QMutex m_mutex;
    QCache<QString, QByteArray> m_ramCache;
};

} // namespace jellyfinqt::core::cache
