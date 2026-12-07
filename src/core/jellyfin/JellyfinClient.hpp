#pragma once

#include "core/jellyfin/JellyfinTypes.hpp"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVector>

#include <functional>

class QJsonDocument;

namespace jellyfinqt::core::jellyfin {

class JellyfinClient final : public QObject {
    Q_OBJECT

public:
    explicit JellyfinClient(QObject *parent = nullptr, QNetworkAccessManager *networkManager = nullptr);

    void setBaseUrl(const QString &baseUrl);
    QString baseUrl() const;

    void setDeviceId(const QString &deviceId);
    QString deviceId() const;

    void setClientName(const QString &clientName);
    QString clientName() const;

    void setClientVersion(const QString &clientVersion);
    QString clientVersion() const;

    void setDeviceName(const QString &deviceName);
    QString deviceName() const;

    void setAccessToken(const QString &token);
    QString accessToken() const;

    void setUserId(const QString &userId);
    QString userId() const;

    void clearAuth();

    void fetchPublicSystemInfo(const QString &baseUrl,
                               std::function<void(ApiResult<ServerPublicInfo>)> cb);
    void fetchPublicUsers(const QString &baseUrl,
                          std::function<void(ApiResult<QVector<UserProfile>>)> cb);
    void authenticateByName(const QString &baseUrl,
                            const QString &username,
                            const QString &password,
                            std::function<void(ApiResult<AuthResult>)> cb);
    void isQuickConnectEnabled(const QString &baseUrl,
                               std::function<void(ApiResult<bool>)> cb);
    void initiateQuickConnect(const QString &baseUrl,
                              std::function<void(ApiResult<QuickConnectState>)> cb);
    void pollQuickConnect(const QString &baseUrl,
                          const QString &secret,
                          std::function<void(ApiResult<QuickConnectState>)> cb);
    void authenticateWithQuickConnect(const QString &baseUrl,
                                      const QString &secret,
                                      std::function<void(ApiResult<AuthResult>)> cb);
    void fetchCurrentUser(std::function<void(ApiResult<UserProfile>)> cb);
    void logout(std::function<void(ApiResult<Unit>)> cb);
    void fetchUserViews(std::function<void(ApiResult<QVector<LibraryView>>)> cb);

    // Phase 2: Browsing, Detail, Search & Artwork
    void fetchResumeItems(int limit, std::function<void(ApiResult<QVector<MediaItem>>)> cb);
    void fetchNextUp(int limit, std::function<void(ApiResult<QVector<MediaItem>>)> cb);
    void fetchLatestMedia(const QString &parentId,
                          int limit,
                          std::function<void(ApiResult<QVector<MediaItem>>)> cb);
    void fetchItems(const ItemQueryOptions &options,
                    std::function<void(ApiResult<PagedItems>)> cb);
    void fetchItemDetail(const QString &itemId,
                         std::function<void(ApiResult<MediaItem>)> cb);
    void fetchSeasons(const QString &seriesId,
                      std::function<void(ApiResult<QVector<MediaItem>>)> cb);
    void fetchEpisodes(const QString &seriesId,
                       const QString &seasonId,
                       std::function<void(ApiResult<QVector<MediaItem>>)> cb);
    void setItemPlayed(const QString &itemId,
                       bool played,
                       std::function<void(ApiResult<Unit>)> cb);
    void setItemFavorite(const QString &itemId,
                         bool favorite,
                         std::function<void(ApiResult<Unit>)> cb);

    QUrl buildImageUrl(const QString &itemId,
                       const QString &imageType,
                       const QString &tag,
                       int maxWidth,
                       int quality = 90) const;
    void fetchImageBytes(const QUrl &url,
                         std::function<void(ApiResult<QByteArray>)> cb);

    // Phase 3: PlaybackInfo, Stream URLs & Session Reporting
    QString buildAuthorizationHeaderValue(bool includeToken = true) const;
    QUrl buildDirectPlayUrl(const QString &itemId,
                            const QString &mediaSourceId,
                            const QString &eTag = QString()) const;
    QUrl resolveServerUrl(const QString &relativeOrAbsolute) const;

    void reportCapabilities(std::function<void(ApiResult<Unit>)> cb);
    void fetchPlaybackInfo(const QString &itemId,
                           const QString &mediaSourceId,
                           JellyfinTicks startTimeTicks,
                           std::optional<int> audioStreamIndex,
                           std::optional<int> subtitleStreamIndex,
                           int maxStreamingBitrate,
                           std::function<void(ApiResult<PlaybackInfoResponse>)> cb);
    void reportPlaybackStart(const PlaybackReportInfo &info,
                             std::function<void(ApiResult<Unit>)> cb);
    void reportPlaybackProgress(const PlaybackReportInfo &info,
                                std::function<void(ApiResult<Unit>)> cb);
    void reportPlaybackStopped(const PlaybackReportInfo &info,
                               std::function<void(ApiResult<Unit>)> cb);
    void stopActiveEncodings(const QString &playSessionId,
                             std::function<void(ApiResult<Unit>)> cb);

private:
    QNetworkRequest makeRequest(const QUrl &url, bool includeToken, const QByteArray &accept = "application/json") const;
    void sendJsonRequest(const QString &method,
                         const QUrl &url,
                         bool includeToken,
                         const QByteArray &body,
                         std::function<void(int statusCode, const QByteArray &payload, const QString &transportError)> cb);

    static ApiError parseApiError(int statusCode, const QByteArray &payload, const QString &transportError);
    static QJsonDocument tryParseJson(const QByteArray &payload);
    static QVector<MediaItem> parseItemArray(const QJsonArray &arr);

    QNetworkAccessManager *m_nam = nullptr;
    QString m_baseUrl;
    QString m_deviceId;
    QString m_clientName = QStringLiteral("JellyfinQt");
    QString m_clientVersion = QStringLiteral("1.1.0");
    QString m_deviceName;
    QString m_accessToken;
    QString m_userId;
};

} // namespace jellyfinqt::core::jellyfin
