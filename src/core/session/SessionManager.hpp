#pragma once

#include "core/config/AppConfig.hpp"
#include "core/jellyfin/DiscoveryClient.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/jellyfin/JellyfinTypes.hpp"
#include "core/session/ICredentialStore.hpp"

#include <QObject>
#include <QTimer>
#include <QVector>

namespace jellyfinqt::core::session {

class SessionManager final : public QObject {
    Q_OBJECT

public:
    enum class State {
        Disconnected,
        Connecting,
        NeedsAuth,
        Authenticating,
        QuickConnectPending,
        Authenticated,
    };
    Q_ENUM(State)

    SessionManager(config::AppConfig &config,
                   jellyfin::JellyfinClient &client,
                   jellyfin::DiscoveryClient &discovery,
                   ICredentialStore &credentialStore,
                   QObject *parent = nullptr);

    State state() const;
    bool isBusy() const;
    QString lastError() const;
    QString serverUrl() const;
    const jellyfin::ServerPublicInfo &serverInfo() const;
    bool isQuickConnectEnabled() const;
    QString quickConnectCode() const;
    const jellyfin::UserProfile &currentUser() const;
    const QVector<jellyfin::UserProfile> &publicUsers() const;
    const QVector<jellyfin::DiscoveredServer> &discoveredServers() const;
    const QVector<config::SavedServer> &savedServers() const;
    const QVector<jellyfin::LibraryView> &libraries() const;

    void setQuickConnectPollIntervalMs(int intervalMs);

    void restoreSession();
    void discoverServers(int timeoutMs = jellyfin::DiscoveryClient::kDefaultTimeoutMs);
    void connectToServer(const QString &rawUrl);
    void connectToSavedServer(const QString &serverId);
    void removeSavedServer(const QString &serverId);
    void disconnectServer();
    void loginWithPassword(const QString &username, const QString &password);
    void startQuickConnect();
    void cancelQuickConnect();
    void logout();
    void refreshLibraries();
    void clearError();

    static QString credentialKey(const QString &serverId, const QString &userId);

signals:
    void stateChanged(jellyfinqt::core::session::SessionManager::State state);
    void busyChanged(bool busy);
    void errorOccurred(const QString &message);
    void serverInfoChanged();
    void publicUsersChanged();
    void discoveredServersChanged();
    void savedServersChanged();
    void quickConnectChanged();
    void currentUserChanged();
    void librariesChanged();

private slots:
    void onQuickConnectPollTick();

private:
    void setState(State newState);
    void setBusy(bool busy);
    void setError(const QString &message);
    void handleAuthSuccess(const jellyfin::AuthResult &result);
    void fetchServerMetadataAfterConnect(const QString &normalizedUrl, const jellyfin::ServerPublicInfo &info);

    config::AppConfig &m_config;
    jellyfin::JellyfinClient &m_client;
    jellyfin::DiscoveryClient &m_discovery;
    ICredentialStore &m_credentials;

    State m_state = State::Disconnected;
    bool m_busy = false;
    QString m_lastError;

    QString m_pendingUrl;
    jellyfin::ServerPublicInfo m_serverInfo;
    bool m_quickConnectEnabled = false;
    QString m_quickConnectSecret;
    QString m_quickConnectCode;
    bool m_quickConnectExchangeInFlight = false;
    QTimer m_quickConnectTimer;

    jellyfin::UserProfile m_currentUser;
    QVector<jellyfin::UserProfile> m_publicUsers;
    QVector<jellyfin::DiscoveredServer> m_discoveredServers;
    QVector<jellyfin::LibraryView> m_libraries;
};

} // namespace jellyfinqt::core::session
