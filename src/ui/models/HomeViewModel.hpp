#pragma once

#include "core/cache/MetadataCache.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/jellyfin/JellyfinTypes.hpp"
#include "ui/models/MediaListModel.hpp"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

namespace jellyfinqt::ui {

class LatestLibrarySection final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by HomeViewModel")

    Q_PROPERTY(QString libraryId READ libraryId CONSTANT)
    Q_PROPERTY(QString libraryName READ libraryName CONSTANT)
    Q_PROPERTY(QString collectionType READ collectionType CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::MediaListModel *itemsModel READ itemsModel CONSTANT)

public:
    LatestLibrarySection(QString libraryId,
                         QString libraryName,
                         QString collectionType,
                         QObject *parent = nullptr);

    QString libraryId() const;
    QString libraryName() const;
    QString collectionType() const;
    MediaListModel *itemsModel();
    const MediaListModel *itemsModel() const;

private:
    QString m_libraryId;
    QString m_libraryName;
    QString m_collectionType;
    MediaListModel m_itemsModel;
};

class HomeViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by AppViewModel")

    Q_PROPERTY(jellyfinqt::ui::MediaListModel *continueWatchingModel READ continueWatchingModel CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::MediaListModel *nextUpModel READ nextUpModel CONSTANT)
    Q_PROPERTY(QVariantList latestSections READ latestSections NOTIFY latestSectionsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY emptyChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    HomeViewModel(core::jellyfin::JellyfinClient &client,
                  core::cache::MetadataCache *metadataCache = nullptr,
                  QObject *parent = nullptr);

    MediaListModel *continueWatchingModel();
    MediaListModel *nextUpModel();
    QVariantList latestSections() const;
    bool loading() const;
    bool empty() const;
    QString errorMessage() const;

    void setLibraries(const QVector<core::jellyfin::LibraryView> &libraries);
    void clear();

    Q_INVOKABLE void refresh();

signals:
    void latestSectionsChanged();
    void loadingChanged();
    void emptyChanged();
    void errorMessageChanged();

private:
    void finishPendingTask();
    void hydrateFromCache();
    void saveItemsToCache(const QString &scopeKey, const QVector<core::jellyfin::MediaItem> &items);
    std::optional<QVector<core::jellyfin::MediaItem>> loadItemsFromCache(const QString &scopeKey) const;

    core::jellyfin::JellyfinClient &m_client;
    core::cache::MetadataCache *m_cache = nullptr;
    MediaListModel m_continueWatching;
    MediaListModel m_nextUp;
    QVector<core::jellyfin::LibraryView> m_libraries;
    QVector<LatestLibrarySection *> m_latestSections;
    int m_pendingRequests = 0;
    int m_refreshGeneration = 0;
    QString m_errorMessage;
};

} // namespace jellyfinqt::ui
