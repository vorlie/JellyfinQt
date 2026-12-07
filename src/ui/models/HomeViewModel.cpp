#include "ui/models/HomeViewModel.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <utility>

namespace jellyfinqt::ui {

namespace {

QByteArray serializeMediaItems(const QVector<core::jellyfin::MediaItem> &items)
{
    QJsonArray arr;
    for (const auto &item : items) {
        QJsonObject obj;
        obj.insert(QStringLiteral("Id"), item.id);
        obj.insert(QStringLiteral("Name"), item.name);
        obj.insert(QStringLiteral("Type"), item.type);
        obj.insert(QStringLiteral("SeriesName"), item.seriesName);
        obj.insert(QStringLiteral("SeriesId"), item.seriesId);
        obj.insert(QStringLiteral("ProductionYear"), item.productionYear);
        obj.insert(QStringLiteral("IndexNumber"), item.indexNumber);
        obj.insert(QStringLiteral("ParentIndexNumber"), item.parentIndexNumber);
        obj.insert(QStringLiteral("RunTimeTicks"), static_cast<qint64>(item.runTimeTicks.value));

        QJsonObject userData;
        userData.insert(QStringLiteral("PlaybackPositionTicks"), static_cast<qint64>(item.playbackPositionTicks.value));
        userData.insert(QStringLiteral("Played"), item.played);
        userData.insert(QStringLiteral("IsFavorite"), item.isFavorite);
        userData.insert(QStringLiteral("UnplayedItemCount"), item.unplayedItemCount);
        obj.insert(QStringLiteral("UserData"), userData);

        QJsonObject imageTags;
        if (!item.primaryImageTag.isEmpty()) {
            imageTags.insert(QStringLiteral("Primary"), item.primaryImageTag);
        }
        if (!item.thumbImageTag.isEmpty()) {
            imageTags.insert(QStringLiteral("Thumb"), item.thumbImageTag);
        }
        obj.insert(QStringLiteral("ImageTags"), imageTags);
        if (!item.backdropImageTag.isEmpty()) {
            obj.insert(QStringLiteral("BackdropImageTags"), QJsonArray{item.backdropImageTag});
        }
        arr.append(obj);
    }
    return QJsonDocument(arr).toJson(QJsonDocument::Compact);
}

QVector<core::jellyfin::MediaItem> deserializeMediaItems(const QByteArray &bytes)
{
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (!doc.isArray()) {
        return {};
    }
    QVector<core::jellyfin::MediaItem> out;
    const QJsonArray arr = doc.array();
    out.reserve(arr.size());
    for (const auto &entry : arr) {
        if (entry.isObject()) {
            out.push_back(core::jellyfin::MediaItem::fromJson(entry.toObject()));
        }
    }
    return out;
}

} // namespace

LatestLibrarySection::LatestLibrarySection(QString libraryId,
                                           QString libraryName,
                                           QString collectionType,
                                           QObject *parent)
    : QObject(parent)
    , m_libraryId(std::move(libraryId))
    , m_libraryName(std::move(libraryName))
    , m_collectionType(std::move(collectionType))
    , m_itemsModel(this)
{
}

QString LatestLibrarySection::libraryId() const
{
    return m_libraryId;
}

QString LatestLibrarySection::libraryName() const
{
    return m_libraryName;
}

QString LatestLibrarySection::collectionType() const
{
    return m_collectionType;
}

MediaListModel *LatestLibrarySection::itemsModel()
{
    return &m_itemsModel;
}

const MediaListModel *LatestLibrarySection::itemsModel() const
{
    return &m_itemsModel;
}

HomeViewModel::HomeViewModel(core::jellyfin::JellyfinClient &client,
                             core::cache::MetadataCache *metadataCache,
                             QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_cache(metadataCache)
{
}

MediaListModel *HomeViewModel::continueWatchingModel()
{
    return &m_continueWatching;
}

MediaListModel *HomeViewModel::nextUpModel()
{
    return &m_nextUp;
}

QVariantList HomeViewModel::latestSections() const
{
    QVariantList list;
    list.reserve(m_latestSections.size());
    for (LatestLibrarySection *section : m_latestSections) {
        list.push_back(QVariant::fromValue(section));
    }
    return list;
}

bool HomeViewModel::loading() const
{
    return m_pendingRequests > 0;
}

bool HomeViewModel::empty() const
{
    if (m_continueWatching.count() > 0 || m_nextUp.count() > 0) {
        return false;
    }
    for (const auto *section : m_latestSections) {
        if (section->itemsModel()->count() > 0) {
            return false;
        }
    }
    return true;
}

QString HomeViewModel::errorMessage() const
{
    return m_errorMessage;
}

void HomeViewModel::setLibraries(const QVector<core::jellyfin::LibraryView> &libraries)
{
    m_libraries.clear();
    for (const auto &lib : libraries) {
        if (lib.collectionType == QLatin1String("music")) {
            continue;
        }
        m_libraries.push_back(lib);
    }
}

void HomeViewModel::clear()
{
    ++m_refreshGeneration;
    m_pendingRequests = 0;
    m_continueWatching.clear();
    m_nextUp.clear();
    for (LatestLibrarySection *section : m_latestSections) {
        section->deleteLater();
    }
    m_latestSections.clear();
    m_errorMessage.clear();
    emit latestSectionsChanged();
    emit loadingChanged();
    emit emptyChanged();
    emit errorMessageChanged();
}

void HomeViewModel::refresh()
{
    if (m_client.baseUrl().isEmpty() || m_client.userId().isEmpty()) {
        return;
    }

    const int gen = ++m_refreshGeneration;
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorMessageChanged();
    }

    for (LatestLibrarySection *oldSection : m_latestSections) {
        oldSection->deleteLater();
    }
    m_latestSections.clear();

    for (const auto &lib : m_libraries) {
        m_latestSections.push_back(new LatestLibrarySection(lib.id, lib.name, lib.collectionType, this));
    }
    emit latestSectionsChanged();

    hydrateFromCache();

    m_pendingRequests = 2 + static_cast<int>(m_latestSections.size());
    emit loadingChanged();

    const QString userScope = QStringLiteral("%1|%2").arg(m_client.baseUrl(), m_client.userId());

    m_client.fetchResumeItems(24, [this, gen, userScope](auto res) {
        if (gen != m_refreshGeneration) {
            return;
        }
        if (res.ok()) {
            m_continueWatching.setItems(res.value());
            saveItemsToCache(userScope + QStringLiteral("|home|resume"), res.value());
        } else if (m_errorMessage.isEmpty()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
        }
        finishPendingTask();
    });

    m_client.fetchNextUp(24, [this, gen, userScope](auto res) {
        if (gen != m_refreshGeneration) {
            return;
        }
        if (res.ok()) {
            m_nextUp.setItems(res.value());
            saveItemsToCache(userScope + QStringLiteral("|home|nextup"), res.value());
        } else if (m_errorMessage.isEmpty()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
        }
        finishPendingTask();
    });

    for (LatestLibrarySection *section : m_latestSections) {
        const QString libId = section->libraryId();
        m_client.fetchLatestMedia(libId, 20, [this, gen, section, libId, userScope](auto res) {
            if (gen != m_refreshGeneration) {
                return;
            }
            if (res.ok()) {
                section->itemsModel()->setItems(res.value());
                saveItemsToCache(userScope + QStringLiteral("|home|latest|") + libId, res.value());
            }
            finishPendingTask();
        });
    }
}

void HomeViewModel::finishPendingTask()
{
    if (m_pendingRequests > 0) {
        --m_pendingRequests;
    }
    if (m_pendingRequests == 0) {
        emit loadingChanged();
    }
    emit emptyChanged();
}

void HomeViewModel::hydrateFromCache()
{
    const QString userScope = QStringLiteral("%1|%2").arg(m_client.baseUrl(), m_client.userId());
    if (const auto resume = loadItemsFromCache(userScope + QStringLiteral("|home|resume")); resume.has_value()) {
        m_continueWatching.setItems(*resume);
    }
    if (const auto nextUp = loadItemsFromCache(userScope + QStringLiteral("|home|nextup")); nextUp.has_value()) {
        m_nextUp.setItems(*nextUp);
    }
    for (LatestLibrarySection *section : m_latestSections) {
        const QString key = userScope + QStringLiteral("|home|latest|") + section->libraryId();
        if (const auto latest = loadItemsFromCache(key); latest.has_value()) {
            section->itemsModel()->setItems(*latest);
        }
    }
    emit emptyChanged();
}

void HomeViewModel::saveItemsToCache(const QString &scopeKey, const QVector<core::jellyfin::MediaItem> &items)
{
    if (!m_cache || !m_cache->isOpen()) {
        return;
    }
    m_cache->put(scopeKey, serializeMediaItems(items));
}

std::optional<QVector<core::jellyfin::MediaItem>> HomeViewModel::loadItemsFromCache(const QString &scopeKey) const
{
    if (!m_cache || !m_cache->isOpen()) {
        return std::nullopt;
    }
    const auto payload = m_cache->get(scopeKey);
    if (!payload.has_value()) {
        return std::nullopt;
    }
    return deserializeMediaItems(*payload);
}

} // namespace jellyfinqt::ui
