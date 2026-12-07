#include "core/jellyfin/JellyfinClient.hpp"
#include "core/jellyfin/DeviceProfile.hpp"
#include "core/jellyfin/UrlUtils.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSysInfo>
#include <QUrlQuery>

#include <utility>

namespace jellyfinqt::core::jellyfin {

JellyfinClient::JellyfinClient(QObject *parent, QNetworkAccessManager *networkManager)
    : QObject(parent)
    , m_nam(networkManager ? networkManager : new QNetworkAccessManager(this))
    , m_deviceName(QSysInfo::machineHostName())
{
    if (m_deviceName.isEmpty()) {
        m_deviceName = QStringLiteral("LinuxDesktop");
    }
}

void JellyfinClient::setBaseUrl(const QString &baseUrl)
{
    m_baseUrl = normalizeServerUrl(baseUrl);
}

QString JellyfinClient::baseUrl() const
{
    return m_baseUrl;
}

void JellyfinClient::setDeviceId(const QString &deviceId)
{
    m_deviceId = deviceId;
}

QString JellyfinClient::deviceId() const
{
    return m_deviceId;
}

void JellyfinClient::setClientName(const QString &clientName)
{
    m_clientName = clientName;
}

QString JellyfinClient::clientName() const
{
    return m_clientName;
}

void JellyfinClient::setClientVersion(const QString &clientVersion)
{
    m_clientVersion = clientVersion;
}

QString JellyfinClient::clientVersion() const
{
    return m_clientVersion;
}

void JellyfinClient::setDeviceName(const QString &deviceName)
{
    m_deviceName = deviceName;
}

QString JellyfinClient::deviceName() const
{
    return m_deviceName;
}

void JellyfinClient::setAccessToken(const QString &token)
{
    m_accessToken = token;
}

QString JellyfinClient::accessToken() const
{
    return m_accessToken;
}

void JellyfinClient::setUserId(const QString &userId)
{
    m_userId = userId;
}

QString JellyfinClient::userId() const
{
    return m_userId;
}

void JellyfinClient::clearAuth()
{
    m_accessToken.clear();
    m_userId.clear();
}

QNetworkRequest JellyfinClient::makeRequest(const QUrl &url, bool includeToken, const QByteArray &accept) const
{
    QNetworkRequest request(url);
    if (accept == "application/json") {
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    }
    request.setRawHeader("Accept", accept);

    const QString token = includeToken ? m_accessToken : QString();
    const QString authHeader = buildAuthorizationHeader(m_clientName, m_deviceName, m_deviceId, m_clientVersion, token);
    request.setRawHeader("Authorization", authHeader.toUtf8());
    request.setTransferTimeout(15000);
    return request;
}

void JellyfinClient::sendJsonRequest(const QString &method,
                                     const QUrl &url,
                                     bool includeToken,
                                     const QByteArray &body,
                                     std::function<void(int, const QByteArray &, const QString &)> cb)
{
    if (!url.isValid()) {
        cb(0, {}, QStringLiteral("Invalid server URL."));
        return;
    }

    const QNetworkRequest request = makeRequest(url, includeToken);
    QNetworkReply *reply = nullptr;
    if (method == QLatin1String("GET")) {
        reply = m_nam->get(request);
    } else if (method == QLatin1String("POST")) {
        reply = m_nam->post(request, body);
    } else if (method == QLatin1String("DELETE")) {
        reply = m_nam->deleteResource(request);
    } else {
        reply = m_nam->sendCustomRequest(request, method.toUtf8(), body);
    }

    connect(reply, &QNetworkReply::finished, this, [reply, cb = std::move(cb)]() {
        const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray payload = reply->readAll();
        const QString transportError =
            (reply->error() != QNetworkReply::NoError && statusCode == 0) ? reply->errorString() : QString();
        reply->deleteLater();
        cb(statusCode, payload, transportError);
    });
}

QJsonDocument JellyfinClient::tryParseJson(const QByteArray &payload)
{
    if (payload.trimmed().isEmpty()) {
        return {};
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(payload, &err);
    if (err.error != QJsonParseError::NoError) {
        return {};
    }
    return doc;
}

QVector<MediaItem> JellyfinClient::parseItemArray(const QJsonArray &arr)
{
    QVector<MediaItem> items;
    items.reserve(arr.size());
    for (const auto &entry : arr) {
        if (entry.isObject()) {
            items.push_back(MediaItem::fromJson(entry.toObject()));
        }
    }
    return items;
}

ApiError JellyfinClient::parseApiError(int statusCode, const QByteArray &payload, const QString &transportError)
{
    ApiError err;
    err.httpStatus = statusCode;
    if (!transportError.isEmpty()) {
        err.code = QStringLiteral("NetworkError");
        err.message = transportError;
        return err;
    }

    const QJsonDocument doc = tryParseJson(payload);
    if (doc.isObject()) {
        const QJsonObject obj = doc.object();
        err.message = obj.value(QStringLiteral("message")).toString();
        if (err.message.isEmpty()) {
            err.message = obj.value(QStringLiteral("title")).toString();
        }
        if (err.message.isEmpty()) {
            err.message = obj.value(QStringLiteral("Message")).toString();
        }
    }

    if (err.message.isEmpty()) {
        if (statusCode == 401) {
            err.message = QStringLiteral("Authentication failed or session expired.");
        } else if (statusCode > 0) {
            err.message = QStringLiteral("HTTP %1 from Jellyfin server.").arg(statusCode);
        } else {
            err.message = QStringLiteral("Request failed.");
        }
    }

    err.code = statusCode > 0 ? QStringLiteral("Http%1").arg(statusCode) : QStringLiteral("UnknownError");
    return err;
}

void JellyfinClient::fetchPublicSystemInfo(const QString &baseUrl,
                                           std::function<void(ApiResult<ServerPublicInfo>)> cb)
{
    const QUrl url = buildApiUrl(normalizeServerUrl(baseUrl), QStringLiteral("/System/Info/Public"));
    sendJsonRequest(QStringLiteral("GET"), url, false, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<ServerPublicInfo>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<ServerPublicInfo>::failure({status, QStringLiteral("InvalidJson"),
                                                                     QStringLiteral("Invalid JSON from /System/Info/Public.")}));
                            return;
                        }
                        cb(ApiResult<ServerPublicInfo>::success(ServerPublicInfo::fromJson(doc.object())));
                    });
}

void JellyfinClient::fetchPublicUsers(const QString &baseUrl,
                                      std::function<void(ApiResult<QVector<UserProfile>>)> cb)
{
    const QUrl url = buildApiUrl(normalizeServerUrl(baseUrl), QStringLiteral("/Users/Public"));
    sendJsonRequest(QStringLiteral("GET"), url, false, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QVector<UserProfile>>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isArray()) {
                            cb(ApiResult<QVector<UserProfile>>::failure({status, QStringLiteral("InvalidJson"),
                                                                         QStringLiteral("Invalid JSON array from /Users/Public.")}));
                            return;
                        }
                        QVector<UserProfile> users;
                        const QJsonArray arr = doc.array();
                        users.reserve(arr.size());
                        for (const auto &entry : arr) {
                            if (entry.isObject()) {
                                users.push_back(UserProfile::fromJson(entry.toObject()));
                            }
                        }
                        cb(ApiResult<QVector<UserProfile>>::success(std::move(users)));
                    });
}

void JellyfinClient::authenticateByName(const QString &baseUrl,
                                        const QString &username,
                                        const QString &password,
                                        std::function<void(ApiResult<AuthResult>)> cb)
{
    const QUrl url = buildApiUrl(normalizeServerUrl(baseUrl), QStringLiteral("/Users/AuthenticateByName"));
    QJsonObject body;
    body.insert(QStringLiteral("Username"), username);
    body.insert(QStringLiteral("Pw"), password);

    sendJsonRequest(QStringLiteral("POST"), url, false, QJsonDocument(body).toJson(QJsonDocument::Compact),
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<AuthResult>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<AuthResult>::failure({status, QStringLiteral("InvalidJson"),
                                                               QStringLiteral("Invalid JSON from /Users/AuthenticateByName.")}));
                            return;
                        }
                        cb(ApiResult<AuthResult>::success(AuthResult::fromJson(doc.object())));
                    });
}

void JellyfinClient::isQuickConnectEnabled(const QString &baseUrl,
                                           std::function<void(ApiResult<bool>)> cb)
{
    const QUrl url = buildApiUrl(normalizeServerUrl(baseUrl), QStringLiteral("/QuickConnect/Enabled"));
    sendJsonRequest(QStringLiteral("GET"), url, false, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<bool>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QByteArray trimmed = payload.trimmed().toLower();
                        if (trimmed == "true") {
                            cb(ApiResult<bool>::success(true));
                        } else if (trimmed == "false") {
                            cb(ApiResult<bool>::success(false));
                        } else {
                            cb(ApiResult<bool>::failure({status, QStringLiteral("InvalidJson"),
                                                         QStringLiteral("Unexpected response from /QuickConnect/Enabled.")}));
                        }
                    });
}

void JellyfinClient::initiateQuickConnect(const QString &baseUrl,
                                          std::function<void(ApiResult<QuickConnectState>)> cb)
{
    const QUrl url = buildApiUrl(normalizeServerUrl(baseUrl), QStringLiteral("/QuickConnect/Initiate"));
    sendJsonRequest(QStringLiteral("POST"), url, false, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QuickConnectState>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<QuickConnectState>::failure({status, QStringLiteral("InvalidJson"),
                                                                      QStringLiteral("Invalid JSON from /QuickConnect/Initiate.")}));
                            return;
                        }
                        cb(ApiResult<QuickConnectState>::success(QuickConnectState::fromJson(doc.object())));
                    });
}

void JellyfinClient::pollQuickConnect(const QString &baseUrl,
                                      const QString &secret,
                                      std::function<void(ApiResult<QuickConnectState>)> cb)
{
    QUrl url = buildApiUrl(normalizeServerUrl(baseUrl), QStringLiteral("/QuickConnect/Connect"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("secret"), secret);
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("GET"), url, false, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QuickConnectState>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<QuickConnectState>::failure({status, QStringLiteral("InvalidJson"),
                                                                      QStringLiteral("Invalid JSON from /QuickConnect/Connect.")}));
                            return;
                        }
                        cb(ApiResult<QuickConnectState>::success(QuickConnectState::fromJson(doc.object())));
                    });
}

void JellyfinClient::authenticateWithQuickConnect(const QString &baseUrl,
                                                  const QString &secret,
                                                  std::function<void(ApiResult<AuthResult>)> cb)
{
    const QUrl url = buildApiUrl(normalizeServerUrl(baseUrl), QStringLiteral("/Users/AuthenticateWithQuickConnect"));
    QJsonObject body;
    body.insert(QStringLiteral("Secret"), secret);

    sendJsonRequest(QStringLiteral("POST"), url, false, QJsonDocument(body).toJson(QJsonDocument::Compact),
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<AuthResult>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<AuthResult>::failure({status, QStringLiteral("InvalidJson"),
                                                               QStringLiteral("Invalid JSON from /Users/AuthenticateWithQuickConnect.")}));
                            return;
                        }
                        cb(ApiResult<AuthResult>::success(AuthResult::fromJson(doc.object())));
                    });
}

void JellyfinClient::fetchCurrentUser(std::function<void(ApiResult<UserProfile>)> cb)
{
    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/Me"));
    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<UserProfile>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<UserProfile>::failure({status, QStringLiteral("InvalidJson"),
                                                                QStringLiteral("Invalid JSON from /Users/Me.")}));
                            return;
                        }
                        cb(ApiResult<UserProfile>::success(UserProfile::fromJson(doc.object())));
                    });
}

void JellyfinClient::logout(std::function<void(ApiResult<Unit>)> cb)
{
    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Sessions/Logout"));
    sendJsonRequest(QStringLiteral("POST"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

void JellyfinClient::fetchUserViews(std::function<void(ApiResult<QVector<LibraryView>>)> cb)
{
    if (m_userId.isEmpty()) {
        cb(ApiResult<QVector<LibraryView>>::failure({0, QStringLiteral("MissingUserId"),
                                                   QStringLiteral("User ID is required to fetch views.")}));
        return;
    }

    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/%1/Views").arg(m_userId));
    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QVector<LibraryView>>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<QVector<LibraryView>>::failure({status, QStringLiteral("InvalidJson"),
                                                                         QStringLiteral("Invalid JSON from /Users/{id}/Views.")}));
                            return;
                        }
                        QVector<LibraryView> views;
                        const QJsonArray items = doc.object().value(QStringLiteral("Items")).toArray();
                        views.reserve(items.size());
                        for (const auto &entry : items) {
                            if (entry.isObject()) {
                                views.push_back(LibraryView::fromJson(entry.toObject()));
                            }
                        }
                        cb(ApiResult<QVector<LibraryView>>::success(std::move(views)));
                    });
}

void JellyfinClient::fetchResumeItems(int limit, std::function<void(ApiResult<QVector<MediaItem>>)> cb)
{
    if (m_userId.isEmpty()) {
        cb(ApiResult<QVector<MediaItem>>::failure({0, QStringLiteral("MissingUserId"),
                                                 QStringLiteral("User ID is required.")}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/%1/Items/Resume").arg(m_userId));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("MediaTypes"), QStringLiteral("Video"));
    query.addQueryItem(QStringLiteral("Limit"), QString::number(limit));
    query.addQueryItem(QStringLiteral("Fields"), QStringLiteral("PrimaryImageAspectRatio,Overview,MediaSources"));
    query.addQueryItem(QStringLiteral("EnableImageTypes"), QStringLiteral("Primary,Backdrop,Thumb"));
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QVector<MediaItem>>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<QVector<MediaItem>>::failure({status, QStringLiteral("InvalidJson"),
                                                                       QStringLiteral("Invalid JSON from /Items/Resume.")}));
                            return;
                        }
                        cb(ApiResult<QVector<MediaItem>>::success(
                            parseItemArray(doc.object().value(QStringLiteral("Items")).toArray())));
                    });
}

void JellyfinClient::fetchNextUp(int limit, std::function<void(ApiResult<QVector<MediaItem>>)> cb)
{
    if (m_userId.isEmpty()) {
        cb(ApiResult<QVector<MediaItem>>::failure({0, QStringLiteral("MissingUserId"),
                                                 QStringLiteral("User ID is required.")}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Shows/NextUp"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("UserId"), m_userId);
    query.addQueryItem(QStringLiteral("Limit"), QString::number(limit));
    query.addQueryItem(QStringLiteral("Fields"), QStringLiteral("PrimaryImageAspectRatio,Overview,MediaSources"));
    query.addQueryItem(QStringLiteral("EnableImageTypes"), QStringLiteral("Primary,Backdrop,Thumb"));
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QVector<MediaItem>>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<QVector<MediaItem>>::failure({status, QStringLiteral("InvalidJson"),
                                                                       QStringLiteral("Invalid JSON from /Shows/NextUp.")}));
                            return;
                        }
                        cb(ApiResult<QVector<MediaItem>>::success(
                            parseItemArray(doc.object().value(QStringLiteral("Items")).toArray())));
                    });
}

void JellyfinClient::fetchLatestMedia(const QString &parentId,
                                      int limit,
                                      std::function<void(ApiResult<QVector<MediaItem>>)> cb)
{
    if (m_userId.isEmpty()) {
        cb(ApiResult<QVector<MediaItem>>::failure({0, QStringLiteral("MissingUserId"),
                                                 QStringLiteral("User ID is required.")}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/%1/Items/Latest").arg(m_userId));
    QUrlQuery query;
    if (!parentId.isEmpty()) {
        query.addQueryItem(QStringLiteral("ParentId"), parentId);
    }
    query.addQueryItem(QStringLiteral("Limit"), QString::number(limit));
    query.addQueryItem(QStringLiteral("Fields"), QStringLiteral("PrimaryImageAspectRatio,Overview,ProductionYear,CommunityRating"));
    query.addQueryItem(QStringLiteral("EnableImageTypes"), QStringLiteral("Primary,Backdrop,Thumb"));
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QVector<MediaItem>>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (doc.isArray()) {
                            cb(ApiResult<QVector<MediaItem>>::success(parseItemArray(doc.array())));
                            return;
                        }
                        if (doc.isObject()) {
                            cb(ApiResult<QVector<MediaItem>>::success(
                                parseItemArray(doc.object().value(QStringLiteral("Items")).toArray())));
                            return;
                        }
                        cb(ApiResult<QVector<MediaItem>>::failure({status, QStringLiteral("InvalidJson"),
                                                                   QStringLiteral("Invalid JSON from /Items/Latest.")}));
                    });
}

void JellyfinClient::fetchItems(const ItemQueryOptions &options,
                                std::function<void(ApiResult<PagedItems>)> cb)
{
    if (m_userId.isEmpty()) {
        cb(ApiResult<PagedItems>::failure({0, QStringLiteral("MissingUserId"),
                                           QStringLiteral("User ID is required.")}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/%1/Items").arg(m_userId));
    QUrlQuery query;
    if (!options.parentId.isEmpty()) {
        query.addQueryItem(QStringLiteral("ParentId"), options.parentId);
    }
    if (!options.includeItemTypes.isEmpty()) {
        query.addQueryItem(QStringLiteral("IncludeItemTypes"), options.includeItemTypes.join(QLatin1Char(',')));
    }
    if (!options.sortBy.isEmpty()) {
        query.addQueryItem(QStringLiteral("SortBy"), options.sortBy);
    }
    if (!options.sortOrder.isEmpty()) {
        query.addQueryItem(QStringLiteral("SortOrder"), options.sortOrder);
    }
    if (!options.searchTerm.isEmpty()) {
        query.addQueryItem(QStringLiteral("SearchTerm"), options.searchTerm);
    }
    if (!options.filters.isEmpty()) {
        query.addQueryItem(QStringLiteral("Filters"), options.filters.join(QLatin1Char(',')));
    }
    query.addQueryItem(QStringLiteral("Recursive"), options.recursive ? QStringLiteral("true") : QStringLiteral("false"));
    query.addQueryItem(QStringLiteral("StartIndex"), QString::number(options.startIndex));
    query.addQueryItem(QStringLiteral("Limit"), QString::number(options.limit));
    if (!options.fields.isEmpty()) {
        query.addQueryItem(QStringLiteral("Fields"), options.fields.join(QLatin1Char(',')));
    }
    query.addQueryItem(QStringLiteral("EnableImageTypes"), QStringLiteral("Primary,Backdrop,Thumb"));
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<PagedItems>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<PagedItems>::failure({status, QStringLiteral("InvalidJson"),
                                                               QStringLiteral("Invalid JSON from /Items.")}));
                            return;
                        }
                        cb(ApiResult<PagedItems>::success(PagedItems::fromJson(doc.object())));
                    });
}

void JellyfinClient::fetchItemDetail(const QString &itemId,
                                     std::function<void(ApiResult<MediaItem>)> cb)
{
    if (m_userId.isEmpty() || itemId.isEmpty()) {
        cb(ApiResult<MediaItem>::failure({0, QStringLiteral("MissingArgument"),
                                          QStringLiteral("User ID and Item ID are required.")}));
        return;
    }

    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/%1/Items/%2").arg(m_userId, itemId));
    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<MediaItem>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<MediaItem>::failure({status, QStringLiteral("InvalidJson"),
                                                              QStringLiteral("Invalid JSON from /Users/{id}/Items/{itemId}.")}));
                            return;
                        }
                        cb(ApiResult<MediaItem>::success(MediaItem::fromJson(doc.object())));
                    });
}

void JellyfinClient::fetchSeasons(const QString &seriesId,
                                  std::function<void(ApiResult<QVector<MediaItem>>)> cb)
{
    if (m_userId.isEmpty() || seriesId.isEmpty()) {
        cb(ApiResult<QVector<MediaItem>>::failure({0, QStringLiteral("MissingArgument"),
                                                 QStringLiteral("User ID and Series ID are required.")}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Shows/%1/Seasons").arg(seriesId));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("UserId"), m_userId);
    query.addQueryItem(QStringLiteral("Fields"), QStringLiteral("ItemCounts,Overview,PrimaryImageAspectRatio"));
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QVector<MediaItem>>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<QVector<MediaItem>>::failure({status, QStringLiteral("InvalidJson"),
                                                                       QStringLiteral("Invalid JSON from /Shows/{id}/Seasons.")}));
                            return;
                        }
                        cb(ApiResult<QVector<MediaItem>>::success(
                            parseItemArray(doc.object().value(QStringLiteral("Items")).toArray())));
                    });
}

void JellyfinClient::fetchEpisodes(const QString &seriesId,
                                   const QString &seasonId,
                                   std::function<void(ApiResult<QVector<MediaItem>>)> cb)
{
    if (m_userId.isEmpty() || seriesId.isEmpty()) {
        cb(ApiResult<QVector<MediaItem>>::failure({0, QStringLiteral("MissingArgument"),
                                                 QStringLiteral("User ID and Series ID are required.")}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Shows/%1/Episodes").arg(seriesId));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("UserId"), m_userId);
    if (!seasonId.isEmpty()) {
        query.addQueryItem(QStringLiteral("SeasonId"), seasonId);
    }
    query.addQueryItem(QStringLiteral("Fields"), QStringLiteral("Overview,MediaSources,PrimaryImageAspectRatio"));
    query.addQueryItem(QStringLiteral("EnableImageTypes"), QStringLiteral("Primary,Backdrop,Thumb"));
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("GET"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<QVector<MediaItem>>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<QVector<MediaItem>>::failure({status, QStringLiteral("InvalidJson"),
                                                                       QStringLiteral("Invalid JSON from /Shows/{id}/Episodes.")}));
                            return;
                        }
                        cb(ApiResult<QVector<MediaItem>>::success(
                            parseItemArray(doc.object().value(QStringLiteral("Items")).toArray())));
                    });
}

void JellyfinClient::setItemPlayed(const QString &itemId,
                                   bool played,
                                   std::function<void(ApiResult<Unit>)> cb)
{
    if (m_userId.isEmpty() || itemId.isEmpty()) {
        cb(ApiResult<Unit>::failure({0, QStringLiteral("MissingArgument"),
                                     QStringLiteral("User ID and Item ID are required.")}));
        return;
    }

    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/%1/PlayedItems/%2").arg(m_userId, itemId));
    sendJsonRequest(played ? QStringLiteral("POST") : QStringLiteral("DELETE"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

void JellyfinClient::setItemFavorite(const QString &itemId,
                                     bool favorite,
                                     std::function<void(ApiResult<Unit>)> cb)
{
    if (m_userId.isEmpty() || itemId.isEmpty()) {
        cb(ApiResult<Unit>::failure({0, QStringLiteral("MissingArgument"),
                                     QStringLiteral("User ID and Item ID are required.")}));
        return;
    }

    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Users/%1/FavoriteItems/%2").arg(m_userId, itemId));
    sendJsonRequest(favorite ? QStringLiteral("POST") : QStringLiteral("DELETE"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

QUrl JellyfinClient::buildImageUrl(const QString &itemId,
                                   const QString &imageType,
                                   const QString &tag,
                                   int maxWidth,
                                   int quality) const
{
    if (m_baseUrl.isEmpty() || itemId.isEmpty() || imageType.isEmpty()) {
        return {};
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Items/%1/Images/%2").arg(itemId, imageType));
    QUrlQuery query;
    if (maxWidth > 0) {
        query.addQueryItem(QStringLiteral("maxWidth"), QString::number(maxWidth));
    }
    if (quality > 0) {
        query.addQueryItem(QStringLiteral("quality"), QString::number(quality));
    }
    if (!tag.isEmpty()) {
        query.addQueryItem(QStringLiteral("tag"), tag);
    }
    url.setQuery(query);
    return url;
}

void JellyfinClient::fetchImageBytes(const QUrl &url,
                                     std::function<void(ApiResult<QByteArray>)> cb)
{
    if (!url.isValid()) {
        cb(ApiResult<QByteArray>::failure({0, QStringLiteral("InvalidUrl"),
                                           QStringLiteral("Invalid image URL.")}));
        return;
    }

    QNetworkReply *reply = m_nam->get(makeRequest(url, true, "image/*"));
    connect(reply, &QNetworkReply::finished, this, [reply, cb = std::move(cb)]() {
        const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray payload = reply->readAll();
        const QString transportError =
            (reply->error() != QNetworkReply::NoError && statusCode == 0) ? reply->errorString() : QString();
        reply->deleteLater();
        if (!transportError.isEmpty() || statusCode < 200 || statusCode >= 300) {
            cb(ApiResult<QByteArray>::failure(parseApiError(statusCode, payload, transportError)));
            return;
        }
        cb(ApiResult<QByteArray>::success(payload));
    });
}

QString JellyfinClient::buildAuthorizationHeaderValue(bool includeToken) const
{
    const QString token = includeToken ? m_accessToken : QString();
    return buildAuthorizationHeader(m_clientName, m_deviceName, m_deviceId, m_clientVersion, token);
}

QUrl JellyfinClient::buildDirectPlayUrl(const QString &itemId,
                                        const QString &mediaSourceId,
                                        const QString &eTag) const
{
    if (m_baseUrl.isEmpty() || itemId.isEmpty()) {
        return {};
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Videos/%1/stream").arg(itemId));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("static"), QStringLiteral("true"));
    if (!mediaSourceId.isEmpty()) {
        query.addQueryItem(QStringLiteral("mediaSourceId"), mediaSourceId);
    }
    if (!m_deviceId.isEmpty()) {
        query.addQueryItem(QStringLiteral("deviceId"), m_deviceId);
    }
    if (!eTag.isEmpty()) {
        query.addQueryItem(QStringLiteral("tag"), eTag);
    }
    url.setQuery(query);
    return url;
}

QUrl JellyfinClient::resolveServerUrl(const QString &relativeOrAbsolute) const
{
    if (relativeOrAbsolute.isEmpty()) {
        return {};
    }
    if (relativeOrAbsolute.startsWith(QLatin1String("http://"))
        || relativeOrAbsolute.startsWith(QLatin1String("https://"))) {
        return QUrl(relativeOrAbsolute);
    }

    const QUrl parsedRel(relativeOrAbsolute);
    const qsizetype qPos = relativeOrAbsolute.indexOf(QLatin1Char('?'));
    const QString pathPart = qPos >= 0 ? relativeOrAbsolute.left(qPos) : relativeOrAbsolute;

    QUrl url = buildApiUrl(m_baseUrl, pathPart);
    if (parsedRel.hasQuery()) {
        url.setQuery(parsedRel.query(QUrl::FullyEncoded), QUrl::StrictMode);
    }
    return url;
}

void JellyfinClient::reportCapabilities(std::function<void(ApiResult<Unit>)> cb)
{
    if (m_baseUrl.isEmpty() || m_accessToken.isEmpty()) {
        cb(ApiResult<Unit>::failure({0, QStringLiteral("NotAuthenticated"),
                                     QStringLiteral("Authentication is required.")}));
        return;
    }

    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Sessions/Capabilities/Full"));
    QJsonObject body;
    body.insert(QStringLiteral("PlayableMediaTypes"), QJsonArray{QStringLiteral("Video")});
    body.insert(QStringLiteral("SupportsMediaControl"), false);
    body.insert(QStringLiteral("SupportsPersistentIdentifier"), true);
    body.insert(QStringLiteral("DeviceProfile"), buildMpvDeviceProfile());

    sendJsonRequest(QStringLiteral("POST"), url, true, QJsonDocument(body).toJson(QJsonDocument::Compact),
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

void JellyfinClient::fetchPlaybackInfo(const QString &itemId,
                                       const QString &mediaSourceId,
                                       JellyfinTicks startTimeTicks,
                                       std::optional<int> audioStreamIndex,
                                       std::optional<int> subtitleStreamIndex,
                                       int maxStreamingBitrate,
                                       std::function<void(ApiResult<PlaybackInfoResponse>)> cb)
{
    if (m_userId.isEmpty() || itemId.isEmpty()) {
        cb(ApiResult<PlaybackInfoResponse>::failure({0, QStringLiteral("MissingArgument"),
                                                     QStringLiteral("User ID and Item ID are required.")}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Items/%1/PlaybackInfo").arg(itemId));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("userId"), m_userId);
    url.setQuery(query);

    QJsonObject body;
    body.insert(QStringLiteral("UserId"), m_userId);
    if (!mediaSourceId.isEmpty()) {
        body.insert(QStringLiteral("MediaSourceId"), mediaSourceId);
    }
    if (startTimeTicks.value > 0) {
        body.insert(QStringLiteral("StartTimeTicks"), static_cast<qint64>(startTimeTicks.value));
    }
    if (audioStreamIndex.has_value()) {
        body.insert(QStringLiteral("AudioStreamIndex"), *audioStreamIndex);
    }
    if (subtitleStreamIndex.has_value()) {
        body.insert(QStringLiteral("SubtitleStreamIndex"), *subtitleStreamIndex);
    }
    body.insert(QStringLiteral("MaxStreamingBitrate"), maxStreamingBitrate);
    body.insert(QStringLiteral("AutoOpenLiveStream"), true);
    body.insert(QStringLiteral("DeviceProfile"), buildMpvDeviceProfile(maxStreamingBitrate));

    sendJsonRequest(QStringLiteral("POST"), url, true, QJsonDocument(body).toJson(QJsonDocument::Compact),
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<PlaybackInfoResponse>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        const QJsonDocument doc = tryParseJson(payload);
                        if (!doc.isObject()) {
                            cb(ApiResult<PlaybackInfoResponse>::failure(
                                {status, QStringLiteral("InvalidJson"),
                                 QStringLiteral("Invalid JSON from /Items/{id}/PlaybackInfo.")}));
                            return;
                        }
                        cb(ApiResult<PlaybackInfoResponse>::success(PlaybackInfoResponse::fromJson(doc.object())));
                    });
}

void JellyfinClient::reportPlaybackStart(const PlaybackReportInfo &info,
                                         std::function<void(ApiResult<Unit>)> cb)
{
    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Sessions/Playing"));
    sendJsonRequest(QStringLiteral("POST"), url, true, QJsonDocument(info.toJson()).toJson(QJsonDocument::Compact),
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

void JellyfinClient::reportPlaybackProgress(const PlaybackReportInfo &info,
                                            std::function<void(ApiResult<Unit>)> cb)
{
    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Sessions/Playing/Progress"));
    sendJsonRequest(QStringLiteral("POST"), url, true, QJsonDocument(info.toJson()).toJson(QJsonDocument::Compact),
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

void JellyfinClient::reportPlaybackStopped(const PlaybackReportInfo &info,
                                           std::function<void(ApiResult<Unit>)> cb)
{
    const QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Sessions/Playing/Stopped"));
    sendJsonRequest(QStringLiteral("POST"), url, true, QJsonDocument(info.toJson()).toJson(QJsonDocument::Compact),
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

void JellyfinClient::stopActiveEncodings(const QString &playSessionId,
                                         std::function<void(ApiResult<Unit>)> cb)
{
    if (m_baseUrl.isEmpty() || playSessionId.isEmpty()) {
        cb(ApiResult<Unit>::success(Unit{}));
        return;
    }

    QUrl url = buildApiUrl(m_baseUrl, QStringLiteral("/Videos/ActiveEncodings"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("deviceId"), m_deviceId);
    query.addQueryItem(QStringLiteral("playSessionId"), playSessionId);
    url.setQuery(query);

    sendJsonRequest(QStringLiteral("DELETE"), url, true, {},
                    [cb = std::move(cb)](int status, const QByteArray &payload, const QString &netErr) {
                        if (!netErr.isEmpty() || status < 200 || status >= 300) {
                            cb(ApiResult<Unit>::failure(parseApiError(status, payload, netErr)));
                            return;
                        }
                        cb(ApiResult<Unit>::success(Unit{}));
                    });
}

} // namespace jellyfinqt::core::jellyfin
