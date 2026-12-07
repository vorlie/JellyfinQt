#pragma once

#include "core/jellyfin/JellyfinClient.hpp"
#include "ui/models/MediaListModel.hpp"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

namespace jellyfinqt::ui {

class SearchViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by AppViewModel")

    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(QString typeFilter READ typeFilter WRITE setTypeFilter NOTIFY typeFilterChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY totalCountChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(jellyfinqt::ui::MediaListModel *resultsModel READ resultsModel CONSTANT)

public:
    explicit SearchViewModel(core::jellyfin::JellyfinClient &client, QObject *parent = nullptr);

    QString query() const;
    void setQuery(const QString &query);

    QString typeFilter() const;
    void setTypeFilter(const QString &typeFilter);

    bool loading() const;
    int totalCount() const;
    QString errorMessage() const;
    MediaListModel *resultsModel();

    void setDebounceMs(int debounceMs);
    Q_INVOKABLE void executeSearchNow();
    void clear();

signals:
    void queryChanged();
    void typeFilterChanged();
    void loadingChanged();
    void totalCountChanged();
    void errorMessageChanged();

private:
    core::jellyfin::JellyfinClient &m_client;
    MediaListModel m_resultsModel;
    QTimer m_debounceTimer;
    QString m_query;
    QString m_typeFilter;
    bool m_loading = false;
    QString m_errorMessage;
    int m_requestGeneration = 0;
};

} // namespace jellyfinqt::ui
