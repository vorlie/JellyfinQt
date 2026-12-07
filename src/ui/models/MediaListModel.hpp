#pragma once

#include "core/jellyfin/JellyfinTypes.hpp"

#include <QAbstractListModel>
#include <QString>
#include <QVector>
#include <QtQml/qqmlregistration.h>

#include <functional>

namespace jellyfinqt::ui {

class MediaListModel final : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by C++ ViewModels")

    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool loading READ loading WRITE setLoading NOTIFY loadingChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        TypeRole,
        SubtitleRole,
        SeriesNameRole,
        SeriesIdRole,
        OverviewRole,
        ProductionYearRole,
        IndexNumberRole,
        ParentIndexNumberRole,
        CommunityRatingRole,
        OfficialRatingRole,
        DurationTextRole,
        ProgressRole,
        PlayedRole,
        IsFavoriteRole,
        UnplayedCountRole,
        PosterUrlRole,
        ThumbUrlRole,
        BackdropUrlRole,
        AspectRatioRole,
        PlaybackPositionTicksRole,
    };
    Q_ENUM(Roles)

    explicit MediaListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool canFetchMore(const QModelIndex &parent) const override;
    void fetchMore(const QModelIndex &parent) override;

    int count() const;
    int totalCount() const;
    bool loading() const;
    void setLoading(bool loading);

    void setItems(QVector<core::jellyfin::MediaItem> items, int totalCount = -1);
    void appendItems(QVector<core::jellyfin::MediaItem> items, int totalCount);
    void clear();
    void setFetchMoreCallback(std::function<void(int nextStartIndex)> cb);
    void updateItemUserData(const QString &itemId, bool played, bool isFavorite);

    const QVector<core::jellyfin::MediaItem> &items() const;

    static QString makeImageUrl(const QString &itemId,
                                const QString &imageType,
                                int maxWidth,
                                const QString &tag);
    static QString formatDuration(core::jellyfin::JellyfinTicks ticks);
    static QString buildSubtitle(const core::jellyfin::MediaItem &item);
    static QString resolvePosterUrl(const core::jellyfin::MediaItem &item, int maxWidth = 400);
    static QString resolveThumbUrl(const core::jellyfin::MediaItem &item, int maxWidth = 640);
    static QString resolveBackdropUrl(const core::jellyfin::MediaItem &item, int maxWidth = 1280);

signals:
    void countChanged();
    void totalCountChanged();
    void loadingChanged();

private:
    QVector<core::jellyfin::MediaItem> m_items;
    int m_totalCount = 0;
    bool m_loading = false;
    std::function<void(int)> m_fetchMoreCallback;
};

} // namespace jellyfinqt::ui
