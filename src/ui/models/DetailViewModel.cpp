#include "ui/models/DetailViewModel.hpp"

#include <QVariantMap>

namespace jellyfinqt::ui {

DetailViewModel::DetailViewModel(core::jellyfin::JellyfinClient &client, QObject *parent)
    : QObject(parent)
    , m_client(client)
{
}

bool DetailViewModel::loading() const
{
    return m_loading;
}

QString DetailViewModel::itemId() const
{
    return m_item.id;
}

QString DetailViewModel::name() const
{
    return m_item.name;
}

QString DetailViewModel::type() const
{
    return m_item.type;
}

bool DetailViewModel::isSeries() const
{
    return m_item.type == QLatin1String("Series");
}

bool DetailViewModel::isCollection() const
{
    return m_item.type == QLatin1String("BoxSet");
}

QString DetailViewModel::seriesId() const
{
    return m_item.seriesId;
}

QString DetailViewModel::seriesName() const
{
    return m_item.seriesName;
}

QString DetailViewModel::overview() const
{
    return m_item.overview;
}

QString DetailViewModel::tagline() const
{
    return m_item.taglines.isEmpty() ? QString() : m_item.taglines.first();
}

int DetailViewModel::productionYear() const
{
    return m_item.productionYear;
}

QString DetailViewModel::officialRating() const
{
    return m_item.officialRating;
}

double DetailViewModel::communityRating() const
{
    return m_item.communityRating;
}

QString DetailViewModel::durationText() const
{
    return MediaListModel::formatDuration(m_item.runTimeTicks);
}

QString DetailViewModel::resumeText() const
{
    return formatTimestamp(m_item.playbackPositionTicks);
}

bool DetailViewModel::canResume() const
{
    return m_item.playbackPositionTicks.value > 0 && !isSeries() && !isCollection();
}

qint64 DetailViewModel::resumeTicks() const
{
    return static_cast<qint64>(m_item.playbackPositionTicks.value);
}

bool DetailViewModel::played() const
{
    return m_item.played;
}

bool DetailViewModel::isFavorite() const
{
    return m_item.isFavorite;
}

QStringList DetailViewModel::genres() const
{
    return m_item.genres;
}

QStringList DetailViewModel::studios() const
{
    return m_item.studios;
}

QVariantList DetailViewModel::cast() const
{
    QVariantList list;
    const qsizetype count = qMin<qsizetype>(m_item.people.size(), 18);
    list.reserve(count);
    for (qsizetype i = 0; i < count; ++i) {
        const auto &person = m_item.people.at(i);
        QVariantMap map;
        map.insert(QStringLiteral("id"), person.id);
        map.insert(QStringLiteral("name"), person.name);
        map.insert(QStringLiteral("role"), person.role);
        map.insert(QStringLiteral("type"), person.type);
        map.insert(QStringLiteral("imageUrl"),
                   MediaListModel::makeImageUrl(person.id, QStringLiteral("Primary"), 240, person.primaryImageTag));
        list.push_back(map);
    }
    return list;
}

QVariantList DetailViewModel::chapters() const
{
    QVariantList list;
    list.reserve(m_item.chapters.size());
    for (qsizetype i = 0; i < m_item.chapters.size(); ++i) {
        const auto &ch = m_item.chapters.at(i);
        const QString title = ch.name.trimmed().isEmpty()
            ? QStringLiteral("Chapter %1").arg(i + 1)
            : ch.name;
        const QString timeText = formatTimestamp(ch.startPositionTicks);
        QVariantMap map;
        map.insert(QStringLiteral("index"), static_cast<int>(i));
        map.insert(QStringLiteral("title"), title);
        map.insert(QStringLiteral("startTicks"), static_cast<double>(ch.startPositionTicks.value));
        map.insert(QStringLiteral("timeText"), timeText.isEmpty() ? QStringLiteral("0:00") : timeText);
        list.push_back(map);
    }
    return list;
}

QStringList DetailViewModel::mediaBadges() const
{
    return buildMediaBadges(m_item);
}

QString DetailViewModel::posterUrl() const
{
    return MediaListModel::resolvePosterUrl(m_item, 500);
}

QString DetailViewModel::backdropUrl() const
{
    return MediaListModel::resolveBackdropUrl(m_item, 1440);
}

MediaListModel *DetailViewModel::seasonsModel()
{
    return &m_seasonsModel;
}

MediaListModel *DetailViewModel::episodesModel()
{
    return &m_episodesModel;
}

MediaListModel *DetailViewModel::collectionItemsModel()
{
    return &m_collectionItemsModel;
}

QString DetailViewModel::selectedSeasonId() const
{
    return m_selectedSeasonId;
}

QString DetailViewModel::errorMessage() const
{
    return m_errorMessage;
}

QString DetailViewModel::statusNotice() const
{
    return m_statusNotice;
}

void DetailViewModel::loadItem(const QString &itemId)
{
    if (itemId.isEmpty() || m_client.userId().isEmpty()) {
        return;
    }

    const int gen = ++m_requestGeneration;
    m_loading = true;
    m_errorMessage.clear();
    m_statusNotice.clear();
    m_seasonsModel.clear();
    m_episodesModel.clear();
    m_collectionItemsModel.clear();
    m_selectedSeasonId.clear();
    emit loadingChanged();
    emit errorMessageChanged();
    emit statusNoticeChanged();
    emit selectedSeasonChanged();

    m_client.fetchItemDetail(itemId, [this, gen, itemId](auto res) {
        if (gen != m_requestGeneration) {
            return;
        }
        if (!res.ok()) {
            m_loading = false;
            m_errorMessage = res.error().message;
            emit loadingChanged();
            emit errorMessageChanged();
            return;
        }

        m_item = res.value();
        emit itemChanged();

        if (m_item.type == QLatin1String("Series")) {
            m_client.fetchSeasons(m_item.id, [this, gen, seriesId = m_item.id](auto seasonsRes) {
                if (gen != m_requestGeneration) {
                    return;
                }
                if (!seasonsRes.ok()) {
                    m_loading = false;
                    m_errorMessage = seasonsRes.error().message;
                    emit loadingChanged();
                    emit errorMessageChanged();
                    return;
                }

                m_seasonsModel.setItems(seasonsRes.value());
                if (!seasonsRes.value().isEmpty()) {
                    selectSeason(seasonsRes.value().first().id);
                } else {
                    m_loading = false;
                    emit loadingChanged();
                }
            });
            return;
        }

        if (m_item.type == QLatin1String("BoxSet")) {
            core::jellyfin::ItemQueryOptions opts;
            opts.parentId = m_item.id;
            opts.recursive = false;
            opts.sortBy = (m_item.displayOrder == QLatin1String("SortName"))
                ? QStringLiteral("SortName")
                : QStringLiteral("PremiereDate,ProductionYear,SortName");
            opts.sortOrder = QStringLiteral("Ascending");
            opts.startIndex = 0;
            opts.limit = 200;

            m_client.fetchItems(opts, [this, gen](auto itemsRes) {
                if (gen != m_requestGeneration) {
                    return;
                }
                m_loading = false;
                emit loadingChanged();
                if (!itemsRes.ok()) {
                    m_errorMessage = itemsRes.error().message;
                    emit errorMessageChanged();
                    return;
                }
                m_collectionItemsModel.setItems(itemsRes.value().items, itemsRes.value().totalRecordCount);
            });
            return;
        }

        m_loading = false;
        emit loadingChanged();
    });
}

void DetailViewModel::selectSeason(const QString &seasonId)
{
    if (seasonId.isEmpty() || m_item.id.isEmpty()) {
        return;
    }

    const int gen = m_requestGeneration;
    m_selectedSeasonId = seasonId;
    m_loading = true;
    emit selectedSeasonChanged();
    emit loadingChanged();

    m_client.fetchEpisodes(m_item.id, seasonId, [this, gen](auto res) {
        if (gen != m_requestGeneration) {
            return;
        }
        m_loading = false;
        emit loadingChanged();
        if (!res.ok()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
            return;
        }
        m_episodesModel.setItems(res.value());
    });
}

void DetailViewModel::togglePlayed()
{
    if (m_item.id.isEmpty()) {
        return;
    }
    const bool target = !m_item.played;
    const QString targetId = m_item.id;
    m_client.setItemPlayed(targetId, target, [this, targetId, target](auto res) {
        if (m_item.id != targetId) {
            return;
        }
        if (!res.ok()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
            return;
        }
        m_item.played = target;
        emit itemChanged();
    });
}

void DetailViewModel::toggleFavorite()
{
    if (m_item.id.isEmpty()) {
        return;
    }
    const bool target = !m_item.isFavorite;
    const QString targetId = m_item.id;
    m_client.setItemFavorite(targetId, target, [this, targetId, target](auto res) {
        if (m_item.id != targetId) {
            return;
        }
        if (!res.ok()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
            return;
        }
        m_item.isFavorite = target;
        emit itemChanged();
    });
}

void DetailViewModel::toggleEpisodePlayed(const QString &episodeId, bool currentlyPlayed)
{
    if (episodeId.isEmpty()) {
        return;
    }
    const bool target = !currentlyPlayed;
    m_client.setItemPlayed(episodeId, target, [this, episodeId, target](auto res) {
        if (!res.ok()) {
            m_errorMessage = res.error().message;
            emit errorMessageChanged();
            return;
        }
        for (const auto &ep : m_episodesModel.items()) {
            if (ep.id == episodeId) {
                m_episodesModel.updateItemUserData(episodeId, target, ep.isFavorite);
                break;
            }
        }
    });
}

void DetailViewModel::requestPlay(const QString &targetItemId, qint64 startTicks)
{
    if (!m_statusNotice.isEmpty()) {
        m_statusNotice.clear();
        emit statusNoticeChanged();
    }
    emit playRequested(targetItemId, startTicks);
}

void DetailViewModel::clearStatusNotice()
{
    if (m_statusNotice.isEmpty()) {
        return;
    }
    m_statusNotice.clear();
    emit statusNoticeChanged();
}

void DetailViewModel::clear()
{
    ++m_requestGeneration;
    m_item = {};
    m_seasonsModel.clear();
    m_episodesModel.clear();
    m_collectionItemsModel.clear();
    m_selectedSeasonId.clear();
    m_loading = false;
    m_errorMessage.clear();
    m_statusNotice.clear();
    emit itemChanged();
    emit selectedSeasonChanged();
    emit loadingChanged();
    emit errorMessageChanged();
    emit statusNoticeChanged();
}

QStringList DetailViewModel::buildMediaBadges(const core::jellyfin::MediaItem &item)
{
    QStringList badges;
    for (const auto &stream : item.mediaStreams) {
        if (stream.type == QLatin1String("Video")) {
            if (stream.height >= 2100 || stream.width >= 3800) {
                badges << QStringLiteral("4K");
            } else if (stream.height >= 1000 || stream.width >= 1900) {
                badges << QStringLiteral("1080p");
            } else if (stream.height >= 700) {
                badges << QStringLiteral("720p");
            }
            if (!stream.codec.isEmpty()) {
                badges << stream.codec.toUpper();
            }
            break;
        }
    }
    for (const auto &stream : item.mediaStreams) {
        if (stream.type == QLatin1String("Audio") && !stream.codec.isEmpty()) {
            badges << stream.codec.toUpper();
            break;
        }
    }
    return badges;
}

QString DetailViewModel::formatTimestamp(core::jellyfin::JellyfinTicks ticks)
{
    if (ticks.value <= 0) {
        return {};
    }
    const qint64 totalSeconds = qRound64(ticks.toSeconds());
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes)
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

} // namespace jellyfinqt::ui
