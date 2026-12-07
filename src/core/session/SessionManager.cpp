#include "core/session/SessionManager.hpp"
#include "core/jellyfin/UrlUtils.hpp"

#include <utility>

namespace jellyfinqt::core::session {

SessionManager::SessionManager(config::AppConfig &config,
                               jellyfin::JellyfinClient &client,
                               jellyfin::DiscoveryClient &discovery,
                               ICredentialStore &credentialStore,
                               QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_client(client)
    , m_discovery(discovery)
    , m_credentials(credentialStore)
{
    m_client.setDeviceId(m_config.deviceId());

    m_quickConnectTimer.setInterval(3000);
    connect(&m_quickConnectTimer, &QTimer::timeout, this, &SessionManager::onQuickConnectPollTick);

    connect(&m_discovery, &jellyfin::DiscoveryClient::serverDiscovered,
            this, [this](const jellyfin::DiscoveredServer &server) {
                for (const auto &existing : m_discoveredServers) {
                    if ((!server.id.isEmpty() && existing.id == server.id) || existing.address == server.address) {
                        return;
                    }
                }
                m_discoveredServers.push_back(server);
                emit discoveredServersChanged();
            });

    connect(&m_discovery, &jellyfin::DiscoveryClient::finished,
            this, [this](const QVector<jellyfin::DiscoveredServer> &servers) {
                m_discoveredServers = servers;
                emit discoveredServersChanged();
                setBusy(false);
            });

    connect(&m_discovery, &jellyfin::DiscoveryClient::errorOccurred,
            this, [this](const QString &msg) {
                setError(msg);
                setBusy(false);
            });
}

SessionManager::State SessionManager::state() const
{
    return m_state;
}

bool SessionManager::isBusy() const
{
    return m_busy;
}

QString SessionManager::lastError() const
{
    return m_lastError;
}

QString SessionManager::serverUrl() const
{
    return m_client.baseUrl();
}

const jellyfin::ServerPublicInfo &SessionManager::serverInfo() const
{
    return m_serverInfo;
}

bool SessionManager::isQuickConnectEnabled() const
{
    return m_quickConnectEnabled;
}

QString SessionManager::quickConnectCode() const
{
    return m_quickConnectCode;
}

const jellyfin::UserProfile &SessionManager::currentUser() const
{
    return m_currentUser;
}

const QVector<jellyfin::UserProfile> &SessionManager::publicUsers() const
{
    return m_publicUsers;
}

const QVector<jellyfin::DiscoveredServer> &SessionManager::discoveredServers() const
{
    return m_discoveredServers;
}

const QVector<config::SavedServer> &SessionManager::savedServers() const
{
    return m_config.savedServers();
}

const QVector<jellyfin::LibraryView> &SessionManager::libraries() const
{
    return m_libraries;
}

void SessionManager::setQuickConnectPollIntervalMs(int intervalMs)
{
    m_quickConnectTimer.setInterval(intervalMs > 50 ? intervalMs : 50);
}

QString SessionManager::credentialKey(const QString &serverId, const QString &userId)
{
    return QStringLiteral("%1:%2").arg(serverId, userId);
}

void SessionManager::setState(State newState)
{
    if (m_state == newState) {
        return;
    }
    m_state = newState;
    emit stateChanged(m_state);
}

void SessionManager::setBusy(bool busy)
{
    if (m_busy == busy) {
        return;
    }
    m_busy = busy;
    emit busyChanged(m_busy);
}

void SessionManager::setError(const QString &message)
{
    m_lastError = message;
    emit errorOccurred(m_lastError);
}

void SessionManager::clearError()
{
    if (m_lastError.isEmpty()) {
        return;
    }
    m_lastError.clear();
    emit errorOccurred(m_lastError);
}

void SessionManager::restoreSession()
{
    m_config.load();
    m_client.setDeviceId(m_config.deviceId());
    emit savedServersChanged();

    const QString activeId = m_config.activeServerId();
    if (activeId.isEmpty()) {
        setState(State::Disconnected);
        return;
    }

    const auto saved = m_config.findServer(activeId);
    if (!saved.has_value() || saved->url.isEmpty()) {
        setState(State::Disconnected);
        return;
    }

    clearError();
    setBusy(true);
    setState(State::Connecting);
    m_pendingUrl = jellyfin::normalizeServerUrl(saved->url);
    m_client.setBaseUrl(m_pendingUrl);

    m_client.fetchPublicSystemInfo(m_pendingUrl, [this, savedServer = *saved](auto infoResult) {
        if (!infoResult.ok()) {
            setBusy(false);
            setError(infoResult.error().message);
            setState(State::Disconnected);
            return;
        }

        m_serverInfo = infoResult.value();
        emit serverInfoChanged();

        if (savedServer.lastUserId.isEmpty()) {
            fetchServerMetadataAfterConnect(m_pendingUrl, m_serverInfo);
            return;
        }

        const QString key = credentialKey(m_serverInfo.id, savedServer.lastUserId);
        m_credentials.readToken(key, [this, key, savedServer](std::optional<QString> token, const QString & /*err*/) {
            if (!token.has_value() || token->isEmpty()) {
                fetchServerMetadataAfterConnect(m_pendingUrl, m_serverInfo);
                return;
            }

            m_client.setAccessToken(*token);
            m_client.setUserId(savedServer.lastUserId);

            m_client.fetchCurrentUser([this, key](auto userResult) {
                if (!userResult.ok()) {
                    m_client.clearAuth();
                    if (userResult.error().isUnauthorized()) {
                        m_credentials.deleteToken(key, [](bool, const QString &) {});
                    }
                    setError(userResult.error().message);
                    fetchServerMetadataAfterConnect(m_pendingUrl, m_serverInfo);
                    return;
                }

                m_currentUser = userResult.value();
                emit currentUserChanged();
                setBusy(false);
                setState(State::Authenticated);
                refreshLibraries();
            });
        });
    });
}

void SessionManager::discoverServers(int timeoutMs)
{
    clearError();
    setBusy(true);
    m_discovery.discover(timeoutMs);
}

void SessionManager::connectToServer(const QString &rawUrl)
{
    const QString normalized = jellyfin::normalizeServerUrl(rawUrl);
    if (normalized.isEmpty()) {
        setError(QStringLiteral("Please enter a valid Jellyfin server URL."));
        return;
    }

    cancelQuickConnect();
    clearError();
    setBusy(true);
    setState(State::Connecting);
    m_pendingUrl = normalized;
    m_client.clearAuth();
    m_client.setBaseUrl(normalized);

    m_client.fetchPublicSystemInfo(normalized, [this, normalized](auto result) {
        if (!result.ok()) {
            setBusy(false);
            setError(result.error().message);
            setState(State::Disconnected);
            return;
        }

        m_serverInfo = result.value();
        emit serverInfoChanged();
        fetchServerMetadataAfterConnect(normalized, m_serverInfo);
    });
}

void SessionManager::connectToSavedServer(const QString &serverId)
{
    const auto saved = m_config.findServer(serverId);
    if (!saved.has_value() || saved->url.isEmpty()) {
        return;
    }
    m_config.setActiveServerId(serverId);
    m_config.save();
    restoreSession();
}

void SessionManager::removeSavedServer(const QString &serverId)
{
    if (serverId.isEmpty()) {
        return;
    }
    if (const auto saved = m_config.findServer(serverId); saved.has_value() && !saved->lastUserId.isEmpty()) {
        m_credentials.deleteToken(credentialKey(serverId, saved->lastUserId), [](bool, const QString &) {});
    }
    if (m_config.removeServer(serverId)) {
        m_config.save();
        emit savedServersChanged();
    }
}

void SessionManager::fetchServerMetadataAfterConnect(const QString &normalizedUrl,
                                                     const jellyfin::ServerPublicInfo &)
{
    m_client.fetchPublicUsers(normalizedUrl, [this, normalizedUrl](auto usersResult) {
        if (usersResult.ok()) {
            m_publicUsers = usersResult.value();
        } else {
            m_publicUsers.clear();
        }
        emit publicUsersChanged();

        m_client.isQuickConnectEnabled(normalizedUrl, [this](auto qcResult) {
            m_quickConnectEnabled = qcResult.ok() ? qcResult.value() : false;
            emit quickConnectChanged();

            setBusy(false);
            setState(State::NeedsAuth);
        });
    });
}

void SessionManager::disconnectServer()
{
    cancelQuickConnect();
    m_client.clearAuth();
    m_client.setBaseUrl({});
    m_pendingUrl.clear();
    m_serverInfo = {};
    m_currentUser = {};
    m_publicUsers.clear();
    m_libraries.clear();
    m_quickConnectEnabled = false;
    emit serverInfoChanged();
    emit currentUserChanged();
    emit publicUsersChanged();
    emit librariesChanged();
    emit quickConnectChanged();
    clearError();
    setState(State::Disconnected);
}

void SessionManager::loginWithPassword(const QString &username, const QString &password)
{
    const QString url = m_client.baseUrl();
    if (url.isEmpty()) {
        setError(QStringLiteral("Connect to a Jellyfin server first."));
        return;
    }
    if (username.trimmed().isEmpty()) {
        setError(QStringLiteral("Username is required."));
        return;
    }

    cancelQuickConnect();
    clearError();
    setBusy(true);
    setState(State::Authenticating);

    m_client.authenticateByName(url, username.trimmed(), password, [this](auto result) {
        setBusy(false);
        if (!result.ok()) {
            setError(result.error().message);
            setState(State::NeedsAuth);
            return;
        }
        handleAuthSuccess(result.value());
    });
}

void SessionManager::startQuickConnect()
{
    const QString url = m_client.baseUrl();
    if (url.isEmpty()) {
        setError(QStringLiteral("Connect to a Jellyfin server first."));
        return;
    }

    cancelQuickConnect();
    clearError();
    setBusy(true);

    m_client.initiateQuickConnect(url, [this](auto result) {
        setBusy(false);
        if (!result.ok()) {
            setError(result.error().message);
            setState(State::NeedsAuth);
            return;
        }

        m_quickConnectSecret = result.value().secret;
        m_quickConnectCode = result.value().code;
        m_quickConnectExchangeInFlight = false;
        emit quickConnectChanged();
        setState(State::QuickConnectPending);
        m_quickConnectTimer.start();
    });
}

void SessionManager::cancelQuickConnect()
{
    m_quickConnectTimer.stop();
    m_quickConnectExchangeInFlight = false;
    const bool hadCode = !m_quickConnectCode.isEmpty() || !m_quickConnectSecret.isEmpty();
    m_quickConnectSecret.clear();
    m_quickConnectCode.clear();
    if (hadCode) {
        emit quickConnectChanged();
    }
    if (m_state == State::QuickConnectPending) {
        setState(State::NeedsAuth);
    }
}

void SessionManager::onQuickConnectPollTick()
{
    if (m_state != State::QuickConnectPending || m_quickConnectSecret.isEmpty() || m_quickConnectExchangeInFlight) {
        return;
    }

    const QString url = m_client.baseUrl();
    const QString secret = m_quickConnectSecret;

    m_client.pollQuickConnect(url, secret, [this, url, secret](auto pollResult) {
        if (m_state != State::QuickConnectPending || m_quickConnectSecret != secret) {
            return;
        }
        if (!pollResult.ok()) {
            cancelQuickConnect();
            setError(pollResult.error().message);
            return;
        }
        if (!pollResult.value().authenticated) {
            return;
        }

        m_quickConnectExchangeInFlight = true;
        m_quickConnectTimer.stop();
        setBusy(true);

        m_client.authenticateWithQuickConnect(url, secret, [this](auto authResult) {
            m_quickConnectExchangeInFlight = false;
            m_quickConnectSecret.clear();
            m_quickConnectCode.clear();
            emit quickConnectChanged();
            setBusy(false);

            if (!authResult.ok()) {
                setError(authResult.error().message);
                setState(State::NeedsAuth);
                return;
            }
            handleAuthSuccess(authResult.value());
        });
    });
}

void SessionManager::handleAuthSuccess(const jellyfin::AuthResult &result)
{
    const QString serverId = result.serverId.isEmpty() ? m_serverInfo.id : result.serverId;
    m_client.setAccessToken(result.accessToken);
    m_client.setUserId(result.user.id);

    m_currentUser = result.user;
    emit currentUserChanged();

    config::SavedServer saved;
    saved.id = serverId;
    saved.name = m_serverInfo.serverName;
    saved.url = m_client.baseUrl();
    saved.lastUserId = result.user.id;
    saved.lastUsername = result.user.name;

    m_config.upsertServer(saved);
    m_config.setActiveServerId(serverId);
    m_config.save();
    emit savedServersChanged();

    if (!serverId.isEmpty() && !result.user.id.isEmpty()) {
        const QString key = credentialKey(serverId, result.user.id);
        m_credentials.writeToken(key, result.accessToken, [this](bool ok, const QString &err) {
            if (!ok && !err.isEmpty()) {
                setError(QStringLiteral("Signed in, but could not persist token in keyring: %1").arg(err));
            }
        });
    }

    setState(State::Authenticated);
    refreshLibraries();
}

void SessionManager::logout()
{
    cancelQuickConnect();
    clearError();

    const QString serverId = m_serverInfo.id;
    const QString userId = m_currentUser.id;
    const QString token = m_client.accessToken();

    auto finalizeLogout = [this, serverId, userId]() {
        m_client.clearAuth();
        m_currentUser = {};
        m_libraries.clear();
        emit currentUserChanged();
        emit librariesChanged();

        if (!serverId.isEmpty()) {
            if (auto saved = m_config.findServer(serverId); saved.has_value()) {
                saved->lastUserId.clear();
                saved->lastUsername.clear();
                m_config.upsertServer(*saved);
                m_config.save();
            }
            if (!userId.isEmpty()) {
                m_credentials.deleteToken(credentialKey(serverId, userId), [](bool, const QString &) {});
            }
        }

        setBusy(false);
        setState(State::NeedsAuth);
    };

    if (m_client.baseUrl().isEmpty() || token.isEmpty()) {
        finalizeLogout();
        return;
    }

    setBusy(true);
    m_client.logout([finalizeLogout = std::move(finalizeLogout)](auto) {
        finalizeLogout();
    });
}

void SessionManager::refreshLibraries()
{
    if (m_state != State::Authenticated) {
        return;
    }
    m_client.fetchUserViews([this](auto result) {
        if (!result.ok()) {
            setError(result.error().message);
            return;
        }
        m_libraries = result.value();
        emit librariesChanged();
    });
}

} // namespace jellyfinqt::core::session
