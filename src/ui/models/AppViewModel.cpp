#include "ui/models/AppViewModel.hpp"

#include <QApplication>
#include <QFont>
#include <QIcon>
#include <QJSEngine>
#include <QQmlEngine>
#include <QQuickStyle>
#include <QStyle>
#include <QVariantMap>

namespace jellyfinqt::ui {

using SessionState = core::session::SessionManager::State;

AppViewModel *AppViewModel::s_instance = nullptr;

AppViewModel::AppViewModel(core::session::SessionManager &sessionManager,
                           HomeViewModel &homeViewModel,
                           LibraryViewModel &libraryViewModel,
                           DetailViewModel &detailViewModel,
                           SearchViewModel &searchViewModel,
                           PlayerViewModel *playerViewModel,
                           SettingsViewModel *settingsViewModel,
                           QObject *parent)
    : QObject(parent)
    , m_session(sessionManager)
    , m_home(homeViewModel)
    , m_library(libraryViewModel)
    , m_detail(detailViewModel)
    , m_search(searchViewModel)
    , m_player(playerViewModel)
    , m_settings(settingsViewModel)
{
    if (m_player) {
        connect(m_player, &PlayerViewModel::activeChanged,
                this, &AppViewModel::playerActiveChanged);
    }
    connect(&m_session, &core::session::SessionManager::stateChanged,
            this, [this](SessionState newState) {
                if (newState != SessionState::Authenticated) {
                    m_home.clear();
                    m_library.clear();
                    m_detail.clear();
                    m_search.clear();
                    resetNavigationToHome();
                } else {
                    m_home.setLibraries(m_session.libraries());
                    m_home.refresh();
                }
                emit stateChanged();
            });
    connect(&m_session, &core::session::SessionManager::busyChanged,
            this, [this](bool) { emit busyChanged(); });
    connect(&m_session, &core::session::SessionManager::errorOccurred,
            this, [this](const QString &) { emit errorMessageChanged(); });
    connect(&m_session, &core::session::SessionManager::serverInfoChanged,
            this, &AppViewModel::serverInfoChanged);
    connect(&m_session, &core::session::SessionManager::publicUsersChanged,
            this, &AppViewModel::publicUsersChanged);
    connect(&m_session, &core::session::SessionManager::discoveredServersChanged,
            this, &AppViewModel::discoveredServersChanged);
    connect(&m_session, &core::session::SessionManager::savedServersChanged,
            this, &AppViewModel::savedServersChanged);
    connect(&m_session, &core::session::SessionManager::quickConnectChanged,
            this, &AppViewModel::quickConnectChanged);
    connect(&m_session, &core::session::SessionManager::currentUserChanged,
            this, &AppViewModel::currentUserChanged);
    connect(&m_session, &core::session::SessionManager::librariesChanged,
            this, [this]() {
                emit librariesChanged();
                if (m_session.state() == SessionState::Authenticated) {
                    m_home.setLibraries(m_session.libraries());
                    m_home.refresh();
                }
            });
}

void AppViewModel::setInstance(AppViewModel *instance)
{
    s_instance = instance;
}

AppViewModel *AppViewModel::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(s_instance != nullptr);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

int AppViewModel::state() const
{
    return static_cast<int>(m_session.state());
}

QString AppViewModel::stateName() const
{
    switch (m_session.state()) {
    case SessionState::Disconnected:
        return QStringLiteral("Disconnected");
    case SessionState::Connecting:
        return QStringLiteral("Connecting");
    case SessionState::NeedsAuth:
        return QStringLiteral("NeedsAuth");
    case SessionState::Authenticating:
        return QStringLiteral("Authenticating");
    case SessionState::QuickConnectPending:
        return QStringLiteral("QuickConnectPending");
    case SessionState::Authenticated:
        return QStringLiteral("Authenticated");
    }
    return QStringLiteral("Unknown");
}

bool AppViewModel::busy() const
{
    return m_session.isBusy();
}

bool AppViewModel::authenticated() const
{
    return m_session.state() == SessionState::Authenticated;
}

bool AppViewModel::needsAuth() const
{
    const auto st = m_session.state();
    return st == SessionState::NeedsAuth
        || st == SessionState::Authenticating
        || st == SessionState::QuickConnectPending;
}

bool AppViewModel::quickConnectPending() const
{
    return m_session.state() == SessionState::QuickConnectPending;
}

QString AppViewModel::errorMessage() const
{
    return m_session.lastError();
}

QString AppViewModel::serverName() const
{
    return m_session.serverInfo().serverName;
}

QString AppViewModel::serverVersion() const
{
    return m_session.serverInfo().version;
}

QString AppViewModel::serverUrl() const
{
    return m_session.serverUrl();
}

bool AppViewModel::quickConnectEnabled() const
{
    return m_session.isQuickConnectEnabled();
}

QString AppViewModel::quickConnectCode() const
{
    return m_session.quickConnectCode();
}

QString AppViewModel::currentUsername() const
{
    return m_session.currentUser().name;
}

QVariantList AppViewModel::publicUsers() const
{
    QVariantList list;
    for (const auto &user : m_session.publicUsers()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), user.id);
        map.insert(QStringLiteral("name"), user.name);
        map.insert(QStringLiteral("hasPassword"), user.hasPassword);
        list.push_back(map);
    }
    return list;
}

QVariantList AppViewModel::discoveredServers() const
{
    QVariantList list;
    for (const auto &srv : m_session.discoveredServers()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), srv.id);
        map.insert(QStringLiteral("name"), srv.name);
        map.insert(QStringLiteral("address"), srv.address);
        list.push_back(map);
    }
    return list;
}

QVariantList AppViewModel::savedServers() const
{
    QVariantList list;
    for (const auto &srv : m_session.savedServers()) {
        QVariantMap map;
        map.insert(QStringLiteral("id"), srv.id);
        map.insert(QStringLiteral("name"), srv.name);
        map.insert(QStringLiteral("url"), srv.url);
        map.insert(QStringLiteral("lastUsername"), srv.lastUsername);
        list.push_back(map);
    }
    return list;
}

QVariantList AppViewModel::libraries() const
{
    QVariantList list;
    for (const auto &lib : m_session.libraries()) {
        if (lib.collectionType == QLatin1String("music")) {
            continue;
        }
        QVariantMap map;
        map.insert(QStringLiteral("id"), lib.id);
        map.insert(QStringLiteral("name"), lib.name);
        map.insert(QStringLiteral("collectionType"), lib.collectionType);
        list.push_back(map);
    }
    return list;
}

HomeViewModel *AppViewModel::home() const
{
    return &m_home;
}

LibraryViewModel *AppViewModel::library() const
{
    return &m_library;
}

DetailViewModel *AppViewModel::detail() const
{
    return &m_detail;
}

SearchViewModel *AppViewModel::search() const
{
    return &m_search;
}

PlayerViewModel *AppViewModel::player() const
{
    return m_player;
}

SettingsViewModel *AppViewModel::settings() const
{
    return m_settings;
}

bool AppViewModel::playerActive() const
{
    return m_player && m_player->active();
}

QString AppViewModel::currentPage() const
{
    return m_currentPage;
}

QString AppViewModel::activeLibraryId() const
{
    return m_activeLibraryId;
}

bool AppViewModel::canGoBack() const
{
    return !m_backStack.isEmpty();
}

QString AppViewModel::activeStyleName() const
{
    if (QApplication::style()) {
        return QApplication::style()->objectName();
    }
    return QStringLiteral("unknown");
}

QString AppViewModel::activeQuickStyleName() const
{
    const QString style = QQuickStyle::name();
    return style.isEmpty() ? QStringLiteral("default") : style;
}

QString AppViewModel::activeIconTheme() const
{
    const QString theme = QIcon::themeName();
    return theme.isEmpty() ? QStringLiteral("hicolor") : theme;
}

QString AppViewModel::activeFontSummary() const
{
    const QFont f = QApplication::font();
    return QStringLiteral("%1, %2pt").arg(f.family()).arg(f.pointSizeF());
}

void AppViewModel::discoverServers()
{
    m_session.discoverServers();
}

void AppViewModel::connectToServer(const QString &url)
{
    m_session.connectToServer(url);
}

void AppViewModel::connectToSavedServer(const QString &serverId)
{
    m_session.connectToSavedServer(serverId);
}

void AppViewModel::removeSavedServer(const QString &serverId)
{
    m_session.removeSavedServer(serverId);
}

void AppViewModel::disconnectServer()
{
    m_session.disconnectServer();
}

void AppViewModel::login(const QString &username, const QString &password)
{
    m_session.loginWithPassword(username, password);
}

void AppViewModel::startQuickConnect()
{
    m_session.startQuickConnect();
}

void AppViewModel::cancelQuickConnect()
{
    m_session.cancelQuickConnect();
}

void AppViewModel::logout()
{
    m_session.logout();
}

void AppViewModel::clearError()
{
    m_session.clearError();
}

void AppViewModel::navigateHome()
{
    m_backStack.clear();
    m_currentPage = QStringLiteral("home");
    m_activeLibraryId.clear();
    emit navigationChanged();
}

void AppViewModel::navigateLibrary(const QString &libraryId,
                                   const QString &libraryName,
                                   const QString &collectionType)
{
    m_backStack.clear();
    m_currentPage = QStringLiteral("library");
    m_activeLibraryId = libraryId;
    m_library.openLibrary(libraryId, libraryName, collectionType);
    emit navigationChanged();
}

void AppViewModel::navigateSearch()
{
    m_backStack.clear();
    m_currentPage = QStringLiteral("search");
    m_activeLibraryId.clear();
    emit navigationChanged();
}

void AppViewModel::navigateSettings()
{
    m_backStack.clear();
    m_currentPage = QStringLiteral("settings");
    m_activeLibraryId.clear();
    if (m_settings) {
        m_settings->refreshStats();
    }
    emit navigationChanged();
}

void AppViewModel::openItemDetail(const QString &itemId)
{
    if (itemId.isEmpty()) {
        return;
    }
    pushCurrentToBackStack();
    m_currentPage = QStringLiteral("detail");
    m_detail.loadItem(itemId);
    emit navigationChanged();
}

void AppViewModel::goBack()
{
    if (m_backStack.isEmpty()) {
        return;
    }
    const NavEntry prev = m_backStack.takeLast();
    m_currentPage = prev.page;
    m_activeLibraryId = prev.libraryId;
    if (prev.page == QLatin1String("detail") && !prev.itemId.isEmpty()) {
        m_detail.loadItem(prev.itemId);
    }
    emit navigationChanged();
}

void AppViewModel::refreshCurrentPage()
{
    if (m_currentPage == QLatin1String("home")) {
        m_session.refreshLibraries();
        m_home.refresh();
    } else if (m_currentPage == QLatin1String("library")) {
        m_library.refresh();
    } else if (m_currentPage == QLatin1String("detail") && !m_detail.itemId().isEmpty()) {
        m_detail.loadItem(m_detail.itemId());
    } else if (m_currentPage == QLatin1String("search")) {
        m_search.executeSearchNow();
    }
}

void AppViewModel::pushCurrentToBackStack()
{
    NavEntry entry;
    entry.page = m_currentPage;
    entry.libraryId = m_activeLibraryId;
    if (m_currentPage == QLatin1String("detail")) {
        entry.itemId = m_detail.itemId();
    } else if (m_currentPage == QLatin1String("library")) {
        entry.libraryName = m_library.libraryName();
        entry.collectionType = m_library.collectionType();
    }
    m_backStack.push_back(std::move(entry));
}

void AppViewModel::resetNavigationToHome()
{
    m_backStack.clear();
    m_currentPage = QStringLiteral("home");
    m_activeLibraryId.clear();
    emit navigationChanged();
}

} // namespace jellyfinqt::ui
