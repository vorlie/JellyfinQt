#pragma once

#include "core/jellyfin/JellyfinClient.hpp"
#include "ui/models/MediaListModel.hpp"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace jellyfinqt::ui {

class LibraryViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by AppViewModel")

    Q_PROPERTY(jellyfinqt::ui::MediaListModel *itemsModel READ itemsModel CONSTANT)
    Q_PROPERTY(QString libraryId READ libraryId NOTIFY libraryChanged)
    Q_PROPERTY(QString libraryName READ libraryName NOTIFY libraryChanged)
    Q_PROPERTY(QString collectionType READ collectionType NOTIFY libraryChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString sortBy READ sortBy NOTIFY queryChanged)
    Q_PROPERTY(QString sortOrder READ sortOrder NOTIFY queryChanged)
    Q_PROPERTY(bool unplayedOnly READ unplayedOnly NOTIFY queryChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)

public:
    explicit LibraryViewModel(core::jellyfin::JellyfinClient &client, QObject *parent = nullptr);

    MediaListModel *itemsModel();
    QString libraryId() const;
    QString libraryName() const;
    QString collectionType() const;
    int totalCount() const;
    bool loading() const;
    QString sortBy() const;
    QString sortOrder() const;
    bool unplayedOnly() const;
    QString errorMessage() const;

    Q_INVOKABLE void openLibrary(const QString &libraryId,
                                 const QString &libraryName,
                                 const QString &collectionType);
    Q_INVOKABLE void setSortBy(const QString &sortBy);
    Q_INVOKABLE void toggleSortOrder();
    Q_INVOKABLE void setUnplayedOnly(bool unplayedOnly);
    Q_INVOKABLE void refresh();
    void clear();

signals:
    void libraryChanged();
    void totalCountChanged();
    void loadingChanged();
    void queryChanged();
    void errorMessageChanged();

private:
    void fetchPage(int startIndex, bool reset);
    QStringList itemTypesForCollection(const QString &collectionType) const;

    core::jellyfin::JellyfinClient &m_client;
    MediaListModel m_itemsModel;
    QString m_libraryId;
    QString m_libraryName;
    QString m_collectionType;
    QString m_sortBy = QStringLiteral("SortName");
    QString m_sortOrder = QStringLiteral("Ascending");
    bool m_unplayedOnly = false;
    bool m_loading = false;
    QString m_errorMessage;
    int m_requestGeneration = 0;
};

} // namespace jellyfinqt::ui
