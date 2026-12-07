#pragma once

#include <QByteArray>
#include <QMutex>
#include <QString>

#include <optional>

namespace jellyfinqt::core::cache {

class MetadataCache final {
public:
    MetadataCache();
    explicit MetadataCache(QString dbFilePath);
    ~MetadataCache();

    MetadataCache(const MetadataCache &) = delete;
    MetadataCache &operator=(const MetadataCache &) = delete;

    bool open();
    bool isOpen() const;
    QString dbFilePath() const;

    bool put(const QString &cacheKey, const QByteArray &payload);
    std::optional<QByteArray> get(const QString &cacheKey) const;
    bool clearScope(const QString &keyPrefix);
    bool clearAll();

private:
    QString m_dbFilePath;
    QString m_connectionName;
    mutable QMutex m_mutex;
    bool m_opened = false;
};

} // namespace jellyfinqt::core::cache
