#pragma once

#include "core/session/SessionManager.hpp"
#include "ui/models/DetailViewModel.hpp"
#include "ui/models/HomeViewModel.hpp"
#include "ui/models/LibraryViewModel.hpp"
#include "ui/models/PlayerViewModel.hpp"
#include "ui/models/SearchViewModel.hpp"
#include "ui/models/SettingsViewModel.hpp"

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

namespace jellyfinqt::ui {

class AppViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(int state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString stateName READ stateName NOTIFY stateChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool authenticated READ authenticated NOTIFY stateChanged)
    Q_PROPERTY(bool needsAuth READ needsAuth NOTIFY stateChanged)
    Q_PROPERTY(bool quickConnectPending READ quickConnectPending NOTIFY stateChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString serverName READ serverName NOTIFY serverInfoChanged)
    Q_PROPERTY(QString serverVersion READ serverVersion NOTIFY serverInfoChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY serverInfoChanged)
    Q_PROPERTY(bool quickConnectEnabled READ quickConnectEnabled NOTIFY quickConnectChanged)
    Q_PROPERTY(QString quickConnectCode READ quickConnectCode NOTIFY quickConnectChanged)
    Q_PROPERTY(QString currentUsername READ currentUsername NOTIFY currentUserChanged)
    Q_PROPERTY(QVariantList publicUsers READ publicUsers NOTIFY publicUsersChanged)
    Q_PROPERTY(QVariantList discoveredServers READ discoveredServers NOTIFY discoveredServersChanged)
    Q_PROPERTY(QVariantList savedServers READ savedServers NOTIFY savedServersChanged)
    Q_PROPERTY(QVariantList libraries READ libraries NOTIFY librariesChanged)

    // Phase 2 navigation & child view models
    Q_PROPERTY(jellyfinqt::ui::HomeViewModel *home READ home CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::LibraryViewModel *library READ library CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::DetailViewModel *detail READ detail CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::SearchViewModel *search READ search CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::PlayerViewModel *player READ player CONSTANT)
    Q_PROPERTY(jellyfinqt::ui::SettingsViewModel *settings READ settings CONSTANT)
    Q_PROPERTY(bool playerActive READ playerActive NOTIFY playerActiveChanged)
    Q_PROPERTY(QString currentPage READ currentPage NOTIFY navigationChanged)
    Q_PROPERTY(QString activeLibraryId READ activeLibraryId NOTIFY navigationChanged)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY navigationChanged)

    Q_PROPERTY(QString activeStyleName READ activeStyleName CONSTANT)
    Q_PROPERTY(QString activeQuickStyleName READ activeQuickStyleName CONSTANT)
    Q_PROPERTY(QString activeIconTheme READ activeIconTheme CONSTANT)
    Q_PROPERTY(QString activeFontSummary READ activeFontSummary CONSTANT)

public:
    AppViewModel(core::session::SessionManager &sessionManager,
                 HomeViewModel &homeViewModel,
                 LibraryViewModel &libraryViewModel,
                 DetailViewModel &detailViewModel,
                 SearchViewModel &searchViewModel,
                 PlayerViewModel *playerViewModel = nullptr,
                 SettingsViewModel *settingsViewModel = nullptr,
                 QObject *parent = nullptr);

    static void setInstance(AppViewModel *instance);
    static AppViewModel *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    int state() const;
    QString stateName() const;
    bool busy() const;
    bool authenticated() const;
    bool needsAuth() const;
    bool quickConnectPending() const;
    QString errorMessage() const;
    QString serverName() const;
    QString serverVersion() const;
    QString serverUrl() const;
    bool quickConnectEnabled() const;
    QString quickConnectCode() const;
    QString currentUsername() const;
    QVariantList publicUsers() const;
    QVariantList discoveredServers() const;
    QVariantList savedServers() const;
    QVariantList libraries() const;

    HomeViewModel *home() const;
    LibraryViewModel *library() const;
    DetailViewModel *detail() const;
    SearchViewModel *search() const;
    PlayerViewModel *player() const;
    SettingsViewModel *settings() const;
    bool playerActive() const;
    QString currentPage() const;
    QString activeLibraryId() const;
    bool canGoBack() const;

    QString activeStyleName() const;
    QString activeQuickStyleName() const;
    QString activeIconTheme() const;
    QString activeFontSummary() const;

    Q_INVOKABLE void discoverServers();
    Q_INVOKABLE void connectToServer(const QString &url);
    Q_INVOKABLE void connectToSavedServer(const QString &serverId);
    Q_INVOKABLE void removeSavedServer(const QString &serverId);
    Q_INVOKABLE void disconnectServer();
    Q_INVOKABLE void login(const QString &username, const QString &password);
    Q_INVOKABLE void startQuickConnect();
    Q_INVOKABLE void cancelQuickConnect();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void clearError();

    Q_INVOKABLE void navigateHome();
    Q_INVOKABLE void navigateLibrary(const QString &libraryId,
                                     const QString &libraryName,
                                     const QString &collectionType);
    Q_INVOKABLE void navigateSearch();
    Q_INVOKABLE void navigateSettings();
    Q_INVOKABLE void openItemDetail(const QString &itemId);
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void refreshCurrentPage();

signals:
    void stateChanged();
    void busyChanged();
    void errorMessageChanged();
    void serverInfoChanged();
    void publicUsersChanged();
    void discoveredServersChanged();
    void savedServersChanged();
    void quickConnectChanged();
    void currentUserChanged();
    void librariesChanged();
    void navigationChanged();
    void playerActiveChanged();

private:
    struct NavEntry {
        QString page;
        QString itemId;
        QString libraryId;
        QString libraryName;
        QString collectionType;
    };

    void pushCurrentToBackStack();
    void resetNavigationToHome();

    static AppViewModel *s_instance;
    core::session::SessionManager &m_session;
    HomeViewModel &m_home;
    LibraryViewModel &m_library;
    DetailViewModel &m_detail;
    SearchViewModel &m_search;
    PlayerViewModel *m_player = nullptr;
    SettingsViewModel *m_settings = nullptr;

    QString m_currentPage = QStringLiteral("home");
    QString m_activeLibraryId;
    QVector<NavEntry> m_backStack;
};

} // namespace jellyfinqt::ui
