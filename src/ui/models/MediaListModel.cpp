#include "ui/models/MediaListModel.hpp"

#include <QUrl>

#include <utility>

namespace jellyfinqt::ui {

MediaListModel::MediaListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int MediaListModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return static_cast<int>(m_items.size());
}

QVariant MediaListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return {};
    }

    const auto &item = m_items.at(index.row());
    switch (role) {
    case IdRole:
        return item.id;
    case NameRole:
        return item.name;
    case TypeRole:
        return item.type;
    case SubtitleRole:
        return buildSubtitle(item);
    case SeriesNameRole:
        return item.seriesName;
    case SeriesIdRole:
        return item.seriesId;
    case OverviewRole:
        return item.overview;
    case ProductionYearRole:
        return item.productionYear;
    case IndexNumberRole:
        return item.indexNumber;
    case ParentIndexNumberRole:
        return item.parentIndexNumber;
    case CommunityRatingRole:
        return item.communityRating;
    case OfficialRatingRole:
        return item.officialRating;
    case DurationTextRole:
        return formatDuration(item.runTimeTicks);
    case ProgressRole:
        return item.progressFraction();
    case PlayedRole:
        return item.played;
    case IsFavoriteRole:
        return item.isFavorite;
    case UnplayedCountRole:
        return item.unplayedItemCount;
    case PosterUrlRole:
        return resolvePosterUrl(item);
    case ThumbUrlRole:
        return resolveThumbUrl(item);
    case BackdropUrlRole:
        return resolveBackdropUrl(item);
    case AspectRatioRole:
        return item.primaryImageAspectRatio;
    case PlaybackPositionTicksRole:
        return static_cast<qint64>(item.playbackPositionTicks.value);
    default:
        return {};
    }
}

QHash<int, QByteArray> MediaListModel::roleNames() const
{
    return {
        {IdRole, "itemId"},
        {NameRole, "name"},
        {TypeRole, "itemType"},
        {SubtitleRole, "subtitle"},
        {SeriesNameRole, "seriesName"},
        {SeriesIdRole, "seriesId"},
        {OverviewRole, "overview"},
        {ProductionYearRole, "productionYear"},
        {IndexNumberRole, "indexNumber"},
        {ParentIndexNumberRole, "parentIndexNumber"},
        {CommunityRatingRole, "communityRating"},
        {OfficialRatingRole, "officialRating"},
        {DurationTextRole, "durationText"},
        {ProgressRole, "progress"},
        {PlayedRole, "played"},
        {IsFavoriteRole, "isFavorite"},
        {UnplayedCountRole, "unplayedCount"},
        {PosterUrlRole, "posterUrl"},
        {ThumbUrlRole, "thumbUrl"},
        {BackdropUrlRole, "backdropUrl"},
        {AspectRatioRole, "aspectRatio"},
        {PlaybackPositionTicksRole, "playbackPositionTicks"},
    };
}

bool MediaListModel::canFetchMore(const QModelIndex &parent) const
{
    if (parent.isValid() || !m_fetchMoreCallback || m_loading) {
        return false;
    }
    return m_items.size() < m_totalCount;
}

void MediaListModel::fetchMore(const QModelIndex &parent)
{
    if (!canFetchMore(parent)) {
        return;
    }
    setLoading(true);
    m_fetchMoreCallback(static_cast<int>(m_items.size()));
}

int MediaListModel::count() const
{
    return static_cast<int>(m_items.size());
}

int MediaListModel::totalCount() const
{
    return m_totalCount;
}

bool MediaListModel::loading() const
{
    return m_loading;
}

void MediaListModel::setLoading(bool loading)
{
    if (m_loading == loading) {
        return;
    }
    m_loading = loading;
    emit loadingChanged();
}

void MediaListModel::setItems(QVector<core::jellyfin::MediaItem> items, int totalCount)
{
    const int resolvedTotal = totalCount >= 0 ? totalCount : static_cast<int>(items.size());
    beginResetModel();
    m_items = std::move(items);
    const bool totalChanged = (m_totalCount != resolvedTotal);
    m_totalCount = resolvedTotal;
    endResetModel();

    emit countChanged();
    if (totalChanged) {
        emit totalCountChanged();
    }
}

void MediaListModel::appendItems(QVector<core::jellyfin::MediaItem> items, int totalCount)
{
    const bool totalChanged = (m_totalCount != totalCount);
    m_totalCount = totalCount;

    if (!items.isEmpty()) {
        const int first = static_cast<int>(m_items.size());
        const int last = first + static_cast<int>(items.size()) - 1;
        beginInsertRows(QModelIndex(), first, last);
        for (auto &item : items) {
            m_items.push_back(std::move(item));
        }
        endInsertRows();
        emit countChanged();
    }

    if (totalChanged) {
        emit totalCountChanged();
    }
}

void MediaListModel::clear()
{
    if (m_items.isEmpty() && m_totalCount == 0) {
        return;
    }
    beginResetModel();
    m_items.clear();
    m_totalCount = 0;
    endResetModel();
    emit countChanged();
    emit totalCountChanged();
}

void MediaListModel::setFetchMoreCallback(std::function<void(int)> cb)
{
    m_fetchMoreCallback = std::move(cb);
}

void MediaListModel::updateItemUserData(const QString &itemId, bool played, bool isFavorite)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i].id == itemId) {
            m_items[i].played = played;
            m_items[i].isFavorite = isFavorite;
            const QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {PlayedRole, IsFavoriteRole});
        }
    }
}

const QVector<core::jellyfin::MediaItem> &MediaListModel::items() const
{
    return m_items;
}

QString MediaListModel::makeImageUrl(const QString &itemId,
                                     const QString &imageType,
                                     int maxWidth,
                                     const QString &tag)
{
    if (itemId.isEmpty() || imageType.isEmpty() || tag.isEmpty()) {
        return {};
    }
    return QStringLiteral("image://jellyfin/%1/%2/%3/%4")
        .arg(QString::fromLatin1(QUrl::toPercentEncoding(itemId)),
             QString::fromLatin1(QUrl::toPercentEncoding(imageType)))
        .arg(maxWidth)
        .arg(QString::fromLatin1(QUrl::toPercentEncoding(tag)));
}

QString MediaListModel::formatDuration(core::jellyfin::JellyfinTicks ticks)
{
    if (ticks.value <= 0) {
        return {};
    }
    const qint64 totalMinutes = qMax<qint64>(1, qRound64(ticks.toSeconds() / 60.0));
    const qint64 hours = totalMinutes / 60;
    const qint64 minutes = totalMinutes % 60;
    if (hours > 0) {
        return QStringLiteral("%1h %2m").arg(hours).arg(minutes);
    }
    return QStringLiteral("%1m").arg(minutes);
}

QString MediaListModel::buildSubtitle(const core::jellyfin::MediaItem &item)
{
    if (item.type == QLatin1String("Episode")) {
        QString epCode;
        if (item.parentIndexNumber > 0 && item.indexNumber > 0) {
            epCode = QStringLiteral("S%1:E%2")
                         .arg(item.parentIndexNumber, 2, 10, QLatin1Char('0'))
                         .arg(item.indexNumber, 2, 10, QLatin1Char('0'));
        } else if (item.indexNumber > 0) {
            epCode = QStringLiteral("E%1").arg(item.indexNumber, 2, 10, QLatin1Char('0'));
        }
        if (!item.seriesName.isEmpty() && !epCode.isEmpty()) {
            return QStringLiteral("%1 · %2").arg(item.seriesName, epCode);
        }
        if (!item.seriesName.isEmpty()) {
            return item.seriesName;
        }
        return epCode;
    }

    if (item.type == QLatin1String("BoxSet")) {
        if (item.childCount > 0) {
            return item.childCount == 1
                ? QStringLiteral("1 item")
                : QStringLiteral("%1 items").arg(item.childCount);
        }
        return QStringLiteral("Collection");
    }

    if (item.productionYear > 0) {
        return QString::number(item.productionYear);
    }
    return item.type;
}

QString MediaListModel::resolvePosterUrl(const core::jellyfin::MediaItem &item, int maxWidth)
{
    if (!item.primaryImageTag.isEmpty()) {
        return makeImageUrl(item.id, QStringLiteral("Primary"), maxWidth, item.primaryImageTag);
    }
    if (!item.seriesId.isEmpty() && !item.seriesPrimaryImageTag.isEmpty()) {
        return makeImageUrl(item.seriesId, QStringLiteral("Primary"), maxWidth, item.seriesPrimaryImageTag);
    }
    return {};
}

QString MediaListModel::resolveThumbUrl(const core::jellyfin::MediaItem &item, int maxWidth)
{
    if (!item.thumbImageTag.isEmpty()) {
        return makeImageUrl(item.id, QStringLiteral("Thumb"), maxWidth, item.thumbImageTag);
    }
    if (item.type == QLatin1String("Episode") && !item.primaryImageTag.isEmpty()) {
        return makeImageUrl(item.id, QStringLiteral("Primary"), maxWidth, item.primaryImageTag);
    }
    if (!item.backdropImageTag.isEmpty()) {
        return makeImageUrl(item.id, QStringLiteral("Backdrop"), maxWidth, item.backdropImageTag);
    }
    if (!item.parentThumbItemId.isEmpty() && !item.parentThumbImageTag.isEmpty()) {
        return makeImageUrl(item.parentThumbItemId, QStringLiteral("Thumb"), maxWidth, item.parentThumbImageTag);
    }
    if (!item.parentBackdropItemId.isEmpty() && !item.parentBackdropImageTag.isEmpty()) {
        return makeImageUrl(item.parentBackdropItemId, QStringLiteral("Backdrop"), maxWidth, item.parentBackdropImageTag);
    }
    return resolvePosterUrl(item, maxWidth);
}

QString MediaListModel::resolveBackdropUrl(const core::jellyfin::MediaItem &item, int maxWidth)
{
    if (!item.backdropImageTag.isEmpty()) {
        return makeImageUrl(item.id, QStringLiteral("Backdrop"), maxWidth, item.backdropImageTag);
    }
    if (!item.parentBackdropItemId.isEmpty() && !item.parentBackdropImageTag.isEmpty()) {
        return makeImageUrl(item.parentBackdropItemId, QStringLiteral("Backdrop"), maxWidth, item.parentBackdropImageTag);
    }
    return resolveThumbUrl(item, maxWidth);
}

} // namespace jellyfinqt::ui
