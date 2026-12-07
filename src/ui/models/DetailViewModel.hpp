#pragma once

#include "core/jellyfin/JellyfinClient.hpp"
#include "core/jellyfin/JellyfinTypes.hpp"
#include "ui/models/MediaListModel.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace jellyfinqt::ui {

class DetailViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by AppViewModel")

    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString itemId READ itemId NOTIFY itemChanged)
    Q_PROPERTY(QString name READ name NOTIFY itemChanged)
    Q_PROPERTY(QString type READ type NOTIFY itemChanged)
    Q_PROPERTY(bool isSeries READ isSeries NOTIFY itemChanged)
    Q_PROPERTY(bool isCollection READ isCollection NOTIFY itemChanged)
    Q_PROPERTY(QString seriesId READ seriesId NOTIFY itemChanged)
    Q_PROPERTY(QString seriesName READ seriesName NOTIFY itemChanged)
    Q_PROPERTY(QString overview READ overview NOTIFY itemChanged)
    Q_PROPERTY(QString tagline READ tagline NOTIFY itemChanged)
    Q_PROPERTY(int productionYear READ productionYear NOTIFY itemChanged)
    Q_PROPERTY(QString officialRating READ officialRating NOTIFY itemChanged)
    Q_PROPERTY(double communityRating READ communityRating NOTIFY itemChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY itemChanged)
    Q_PROPERTY(QString resumeText READ resumeText NOTIFY itemChanged)
    Q_PROPERTY(bool canResume READ canResume NOTIFY itemChanged)
    Q_PROPERTY(qint64 resumeTicks READ resumeTicks NOTIFY itemChanged)
    Q_PROPERTY(bool played READ played NOTIFY itemChanged)
    Q_PROPERTY(bool isFavorite READ isFavorite NOTIFY itemChanged)
    Q_PROPERTY(QStringList genres READ genres NOTIFY itemChanged)
    Q_PROPERTY(QStringList studios READ studios NOTIFY itemChanged)
    Q_PROPERTY(QVariantList cast READ cast NOTIFY itemChanged)
    Q_PROPERTY(QVariantList chapters READ chapters NOTIFY itemChanged)
    Q_PROPERTY(QStringList mediaBadges READ mediaBadges NOTIFY itemChanged)
    Q_PROPERTY(QString posterUrl READ posterUrl NOTIFY itemChanged)
    Q_PROPERTY(QString backdropUrl READ backdropUrl NOTIFY itemChanged)

    Q_PROPERTY(jellyfinqt::ui::MediaListModel *seasonsModel READ seasonsModel CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::MediaListModel *episodesModel READ episodesModel CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::MediaListModel *collectionItemsModel READ collectionItemsModel CONSTANT)
    Q_PROPERTY(QString selectedSeasonId READ selectedSeasonId NOTIFY selectedSeasonChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString statusNotice READ statusNotice NOTIFY statusNoticeChanged)

public:
    explicit DetailViewModel(core::jellyfin::JellyfinClient &client, QObject *parent = nullptr);

    bool loading() const;
    QString itemId() const;
    QString name() const;
    QString type() const;
    bool isSeries() const;
    bool isCollection() const;
    QString seriesId() const;
    QString seriesName() const;
    QString overview() const;
    QString tagline() const;
    int productionYear() const;
    QString officialRating() const;
    double communityRating() const;
    QString durationText() const;
    QString resumeText() const;
    bool canResume() const;
    qint64 resumeTicks() const;
    bool played() const;
    bool isFavorite() const;
    QStringList genres() const;
    QStringList studios() const;
    QVariantList cast() const;
    QVariantList chapters() const;
    QStringList mediaBadges() const;
    QString posterUrl() const;
    QString backdropUrl() const;

    MediaListModel *seasonsModel();
    MediaListModel *episodesModel();
    MediaListModel *collectionItemsModel();
    QString selectedSeasonId() const;
    QString errorMessage() const;
    QString statusNotice() const;

    Q_INVOKABLE void loadItem(const QString &itemId);
    Q_INVOKABLE void selectSeason(const QString &seasonId);
    Q_INVOKABLE void togglePlayed();
    Q_INVOKABLE void toggleFavorite();
    Q_INVOKABLE void toggleEpisodePlayed(const QString &episodeId, bool currentlyPlayed);
    Q_INVOKABLE void requestPlay(const QString &targetItemId, qint64 startTicks);
    Q_INVOKABLE void clearStatusNotice();
    void clear();

signals:
    void loadingChanged();
    void itemChanged();
    void selectedSeasonChanged();
    void errorMessageChanged();
    void statusNoticeChanged();
    void playRequested(const QString &itemId, qint64 startTicks);

private:
    static QStringList buildMediaBadges(const core::jellyfin::MediaItem &item);
    static QString formatTimestamp(core::jellyfin::JellyfinTicks ticks);

    core::jellyfin::JellyfinClient &m_client;
    core::jellyfin::MediaItem m_item;
    MediaListModel m_seasonsModel;
    MediaListModel m_episodesModel;
    MediaListModel m_collectionItemsModel;
    QString m_selectedSeasonId;
    bool m_loading = false;
    QString m_errorMessage;
    QString m_statusNotice;
    int m_requestGeneration = 0;
};

} // namespace jellyfinqt::ui
