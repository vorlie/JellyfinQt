#include "mock_server/MockJellyfinServer.hpp"

#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTcpSocket>
#include <QUrlQuery>

namespace jellyfinqt::tests {

namespace {

QJsonObject makeMovieJson(const QString &id,
                          const QString &name,
                          int year,
                          bool played,
                          bool favorite,
                          qint64 resumeTicks = 0)
{
    QJsonObject userData;
    userData.insert(QStringLiteral("Played"), played);
    userData.insert(QStringLiteral("IsFavorite"), favorite);
    userData.insert(QStringLiteral("PlaybackPositionTicks"), resumeTicks);

    QJsonObject imageTags;
    imageTags.insert(QStringLiteral("Primary"), QStringLiteral("tag-") + id);

    QJsonObject videoStream;
    videoStream.insert(QStringLiteral("Index"), 0);
    videoStream.insert(QStringLiteral("Type"), QStringLiteral("Video"));
    videoStream.insert(QStringLiteral("Codec"), QStringLiteral("hevc"));
    videoStream.insert(QStringLiteral("Height"), 2160);
    videoStream.insert(QStringLiteral("Width"), 3840);

    QJsonObject audioStream;
    audioStream.insert(QStringLiteral("Index"), 1);
    audioStream.insert(QStringLiteral("Type"), QStringLiteral("Audio"));
    audioStream.insert(QStringLiteral("Codec"), QStringLiteral("aac"));
    audioStream.insert(QStringLiteral("Language"), QStringLiteral("eng"));

    QJsonObject source;
    source.insert(QStringLiteral("Id"), id);
    source.insert(QStringLiteral("MediaStreams"), QJsonArray{videoStream, audioStream});

    QJsonObject item;
    item.insert(QStringLiteral("Id"), id);
    item.insert(QStringLiteral("Name"), name);
    item.insert(QStringLiteral("Type"), QStringLiteral("Movie"));
    item.insert(QStringLiteral("ProductionYear"), year);
    item.insert(QStringLiteral("OfficialRating"), QStringLiteral("PG-13"));
    item.insert(QStringLiteral("CommunityRating"), 8.5);
    item.insert(QStringLiteral("RunTimeTicks"), 72'000'000'000LL);
    item.insert(QStringLiteral("Overview"), QStringLiteral("Overview for ") + name);
    item.insert(QStringLiteral("Genres"), QJsonArray{QStringLiteral("Sci-Fi"), QStringLiteral("Drama")});
    item.insert(QStringLiteral("Studios"), QJsonArray{QJsonObject{{QStringLiteral("Name"), QStringLiteral("Studio G")}}});
    item.insert(QStringLiteral("UserData"), userData);
    item.insert(QStringLiteral("ImageTags"), imageTags);
    item.insert(QStringLiteral("BackdropImageTags"), QJsonArray{QStringLiteral("bd-") + id});
    item.insert(QStringLiteral("MediaSources"), QJsonArray{source});
    item.insert(QStringLiteral("Chapters"), QJsonArray{
        QJsonObject{{QStringLiteral("Name"), QStringLiteral("Intro")}, {QStringLiteral("StartPositionTicks"), 0}},
        QJsonObject{{QStringLiteral("Name"), QStringLiteral("Inciting Incident")}, {QStringLiteral("StartPositionTicks"), 6'000'000'000LL}},
        QJsonObject{{QStringLiteral("Name"), QStringLiteral("Climax")}, {QStringLiteral("StartPositionTicks"), 36'000'000'000LL}},
    });
    return item;
}

QJsonObject makeSeriesJson(const QString &id, const QString &name, int year, int unplayed)
{
    QJsonObject userData;
    userData.insert(QStringLiteral("Played"), unplayed == 0);
    userData.insert(QStringLiteral("IsFavorite"), false);
    userData.insert(QStringLiteral("UnplayedItemCount"), unplayed);

    QJsonObject imageTags;
    imageTags.insert(QStringLiteral("Primary"), QStringLiteral("tag-") + id);

    QJsonObject item;
    item.insert(QStringLiteral("Id"), id);
    item.insert(QStringLiteral("Name"), name);
    item.insert(QStringLiteral("Type"), QStringLiteral("Series"));
    item.insert(QStringLiteral("ProductionYear"), year);
    item.insert(QStringLiteral("Overview"), QStringLiteral("Series overview for ") + name);
    item.insert(QStringLiteral("UserData"), userData);
    item.insert(QStringLiteral("ImageTags"), imageTags);
    item.insert(QStringLiteral("Chapters"), QJsonArray{
        QJsonObject{{QStringLiteral("Name"), QStringLiteral("Prologue")}, {QStringLiteral("StartPositionTicks"), 0}},
        QJsonObject{{QStringLiteral("Name"), QStringLiteral("Part 1")}, {QStringLiteral("StartPositionTicks"), 3'000'000'000LL}},
    });
    return item;
}

QJsonObject makeEpisodeJson(const QString &id,
                            const QString &name,
                            const QString &seriesId,
                            const QString &seriesName,
                            int seasonNum,
                            int episodeNum,
                            bool played,
                            qint64 resumeTicks)
{
    QJsonObject userData;
    userData.insert(QStringLiteral("Played"), played);
    userData.insert(QStringLiteral("PlaybackPositionTicks"), resumeTicks);

    QJsonObject imageTags;
    imageTags.insert(QStringLiteral("Primary"), QStringLiteral("tag-") + id);

    QJsonObject item;
    item.insert(QStringLiteral("Id"), id);
    item.insert(QStringLiteral("Name"), name);
    item.insert(QStringLiteral("Type"), QStringLiteral("Episode"));
    item.insert(QStringLiteral("SeriesId"), seriesId);
    item.insert(QStringLiteral("SeriesName"), seriesName);
    item.insert(QStringLiteral("SeriesPrimaryImageTag"), QStringLiteral("tag-") + seriesId);
    item.insert(QStringLiteral("ParentIndexNumber"), seasonNum);
    item.insert(QStringLiteral("IndexNumber"), episodeNum);
    item.insert(QStringLiteral("RunTimeTicks"), 24'000'000'000LL);
    item.insert(QStringLiteral("Overview"), QStringLiteral("Episode overview for ") + name);
    item.insert(QStringLiteral("UserData"), userData);
    item.insert(QStringLiteral("ImageTags"), imageTags);
    item.insert(QStringLiteral("Chapters"), QJsonArray{
        QJsonObject{{QStringLiteral("Name"), QStringLiteral("Prologue")}, {QStringLiteral("StartPositionTicks"), 0}},
        QJsonObject{{QStringLiteral("Name"), QStringLiteral("Part 1")}, {QStringLiteral("StartPositionTicks"), 3'000'000'000LL}},
    });
    return item;
}

QJsonObject makeBoxSetJson(const QString &id,
                           const QString &name,
                           int childCount,
                           const QString &displayOrder)
{
    QJsonObject userData;
    userData.insert(QStringLiteral("Played"), false);
    userData.insert(QStringLiteral("IsFavorite"), false);

    QJsonObject imageTags;
    imageTags.insert(QStringLiteral("Primary"), QStringLiteral("tag-") + id);

    QJsonObject item;
    item.insert(QStringLiteral("Id"), id);
    item.insert(QStringLiteral("Name"), name);
    item.insert(QStringLiteral("Type"), QStringLiteral("BoxSet"));
    item.insert(QStringLiteral("ChildCount"), childCount);
    item.insert(QStringLiteral("DisplayOrder"), displayOrder);
    item.insert(QStringLiteral("Overview"), QStringLiteral("Collection overview for ") + name);
    item.insert(QStringLiteral("UserData"), userData);
    item.insert(QStringLiteral("ImageTags"), imageTags);
    item.insert(QStringLiteral("BackdropImageTags"), QJsonArray{QStringLiteral("bd-") + id});
    return item;
}

} // namespace

MockJellyfinServer::MockJellyfinServer(QObject *parent)
    : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, &MockJellyfinServer::onNewConnection);
}

MockJellyfinServer::~MockJellyfinServer()
{
    stop();
}

bool MockJellyfinServer::start()
{
    return m_server.listen(QHostAddress::LocalHost, 0);
}

void MockJellyfinServer::stop()
{
    m_server.close();
}

std::uint16_t MockJellyfinServer::port() const
{
    return m_server.serverPort();
}

QString MockJellyfinServer::baseUrl() const
{
    return QStringLiteral("http://127.0.0.1:%1").arg(m_server.serverPort());
}

void MockJellyfinServer::setServerId(const QString &id)
{
    m_serverId = id;
}

void MockJellyfinServer::setServerName(const QString &name)
{
    m_serverName = name;
}

void MockJellyfinServer::setServerVersion(const QString &version)
{
    m_serverVersion = version;
}

void MockJellyfinServer::setQuickConnectEnabled(bool enabled)
{
    m_quickConnectEnabled = enabled;
}

void MockJellyfinServer::setQuickConnectAuthorized(bool authorized)
{
    m_quickConnectAuthorized = authorized;
}

void MockJellyfinServer::setValidPassword(const QString &username, const QString &password)
{
    m_validUsername = username;
    m_validPassword = password;
}

void MockJellyfinServer::setValidToken(const QString &token, const QString &userId, const QString &username)
{
    m_activeToken = token;
    m_activeUserId = userId;
    m_validUsername = username;
}

void MockJellyfinServer::setForceTranscode(bool forceTranscode)
{
    m_forceTranscode = forceTranscode;
}

const QVector<RecordedRequest> &MockJellyfinServer::requests() const
{
    return m_requests;
}

void MockJellyfinServer::clearRequests()
{
    m_requests.clear();
}

void MockJellyfinServer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *socket = m_server.nextPendingConnection();
        connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
            handleSocketData(socket);
        });
        connect(socket, &QTcpSocket::disconnected, this, [this, socket]() {
            m_buffers.remove(socket);
            socket->deleteLater();
        });
    }
}

void MockJellyfinServer::handleSocketData(QTcpSocket *socket)
{
    QByteArray &buf = m_buffers[socket];
    buf.append(socket->readAll());

    const qsizetype headerEnd = buf.indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        return;
    }

    const QByteArray headerBlock = buf.left(headerEnd);
    const QList<QByteArray> lines = headerBlock.split('\n');
    if (lines.isEmpty()) {
        writeStatusResponse(socket, 400);
        return;
    }

    const QList<QByteArray> requestLine = lines.first().trimmed().split(' ');
    if (requestLine.size() < 2) {
        writeStatusResponse(socket, 400);
        return;
    }

    RecordedRequest req;
    req.method = QString::fromUtf8(requestLine[0]);
    const QString target = QString::fromUtf8(requestLine[1]);
    const qsizetype qPos = target.indexOf(QLatin1Char('?'));
    if (qPos >= 0) {
        req.path = target.left(qPos);
        req.query = target.mid(qPos + 1);
    } else {
        req.path = target;
    }

    int contentLength = 0;
    for (qsizetype i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines[i].trimmed();
        const qsizetype colon = line.indexOf(':');
        if (colon <= 0) {
            continue;
        }
        const QString name = QString::fromUtf8(line.left(colon)).trimmed().toLower();
        const QString value = QString::fromUtf8(line.mid(colon + 1)).trimmed();
        req.headers.insert(name, value);
        if (name == QLatin1String("content-length")) {
            contentLength = value.toInt();
        }
    }

    const qsizetype bodyStart = headerEnd + 4;
    if (buf.size() < bodyStart + contentLength) {
        return;
    }

    req.body = buf.mid(bodyStart, contentLength);
    buf.remove(0, bodyStart + contentLength);
    m_requests.push_back(req);
    dispatchRequest(socket, req);
}

QString MockJellyfinServer::extractMediaBrowserToken(const QString &authHeader)
{
    if (!authHeader.startsWith(QStringLiteral("MediaBrowser "))) {
        return {};
    }
    static const QRegularExpression tokenRegex(QStringLiteral("Token=\"([^\"]*)\""));
    const QRegularExpressionMatch match = tokenRegex.match(authHeader);
    return match.hasMatch() ? match.captured(1) : QString();
}

void MockJellyfinServer::dispatchRequest(QTcpSocket *socket, const RecordedRequest &req)
{
    const QString authHeader = req.headers.value(QStringLiteral("authorization"));
    const QString token = extractMediaBrowserToken(authHeader);
    const bool isAuthorized = !token.isEmpty() && token == m_activeToken;

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/System/Info/Public")) {
        QJsonObject obj;
        obj.insert(QStringLiteral("Id"), m_serverId);
        obj.insert(QStringLiteral("ServerName"), m_serverName);
        obj.insert(QStringLiteral("Version"), m_serverVersion);
        obj.insert(QStringLiteral("LocalAddress"), baseUrl());
        obj.insert(QStringLiteral("StartupWizardCompleted"), true);
        writeJsonResponse(socket, 200, QJsonDocument(obj).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/Users/Public")) {
        QJsonObject user;
        user.insert(QStringLiteral("Id"), m_activeUserId);
        user.insert(QStringLiteral("Name"), m_validUsername);
        user.insert(QStringLiteral("ServerId"), m_serverId);
        user.insert(QStringLiteral("HasPassword"), true);
        writeJsonResponse(socket, 200, QJsonDocument(QJsonArray{user}).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("POST") && req.path == QLatin1String("/Users/AuthenticateByName")) {
        const QJsonObject body = QJsonDocument::fromJson(req.body).object();
        if (body.value(QStringLiteral("Username")).toString() != m_validUsername
            || body.value(QStringLiteral("Pw")).toString() != m_validPassword) {
            QJsonObject err;
            err.insert(QStringLiteral("message"), QStringLiteral("Invalid username or password."));
            writeJsonResponse(socket, 401, QJsonDocument(err).toJson(QJsonDocument::Compact));
            return;
        }

        m_activeToken = QStringLiteral("tok-pw-valid-001");
        QJsonObject user;
        user.insert(QStringLiteral("Id"), m_activeUserId);
        user.insert(QStringLiteral("Name"), m_validUsername);
        user.insert(QStringLiteral("ServerId"), m_serverId);

        QJsonObject resp;
        resp.insert(QStringLiteral("AccessToken"), m_activeToken);
        resp.insert(QStringLiteral("ServerId"), m_serverId);
        resp.insert(QStringLiteral("User"), user);
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/QuickConnect/Enabled")) {
        writeJsonResponse(socket, 200, m_quickConnectEnabled ? "true" : "false");
        return;
    }

    if (req.method == QLatin1String("POST") && req.path == QLatin1String("/QuickConnect/Initiate")) {
        QJsonObject resp;
        resp.insert(QStringLiteral("Secret"), m_quickConnectSecret);
        resp.insert(QStringLiteral("Code"), m_quickConnectCode);
        resp.insert(QStringLiteral("Authenticated"), false);
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/QuickConnect/Connect")) {
        const QUrlQuery query(req.query);
        if (query.queryItemValue(QStringLiteral("secret")) != m_quickConnectSecret) {
            writeStatusResponse(socket, 404);
            return;
        }
        QJsonObject resp;
        resp.insert(QStringLiteral("Secret"), m_quickConnectSecret);
        resp.insert(QStringLiteral("Code"), m_quickConnectCode);
        resp.insert(QStringLiteral("Authenticated"), m_quickConnectAuthorized);
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("POST") && req.path == QLatin1String("/Users/AuthenticateWithQuickConnect")) {
        const QJsonObject body = QJsonDocument::fromJson(req.body).object();
        if (body.value(QStringLiteral("Secret")).toString() != m_quickConnectSecret || !m_quickConnectAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        m_activeToken = QStringLiteral("tok-qc-valid-002");
        QJsonObject user;
        user.insert(QStringLiteral("Id"), m_activeUserId);
        user.insert(QStringLiteral("Name"), m_validUsername);
        user.insert(QStringLiteral("ServerId"), m_serverId);

        QJsonObject resp;
        resp.insert(QStringLiteral("AccessToken"), m_activeToken);
        resp.insert(QStringLiteral("ServerId"), m_serverId);
        resp.insert(QStringLiteral("User"), user);
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/Users/Me")) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        QJsonObject user;
        user.insert(QStringLiteral("Id"), m_activeUserId);
        user.insert(QStringLiteral("Name"), m_validUsername);
        user.insert(QStringLiteral("ServerId"), m_serverId);
        writeJsonResponse(socket, 200, QJsonDocument(user).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("POST") && req.path == QLatin1String("/Sessions/Logout")) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        m_activeToken.clear();
        writeStatusResponse(socket, 204);
        return;
    }

    if (req.method == QLatin1String("GET")
        && req.path == QStringLiteral("/Users/%1/Views").arg(m_activeUserId)) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        QJsonObject movies{
            {QStringLiteral("Id"), QStringLiteral("lib-movies")},
            {QStringLiteral("Name"), QStringLiteral("Movies")},
            {QStringLiteral("CollectionType"), QStringLiteral("movies")},
        };
        QJsonObject shows{
            {QStringLiteral("Id"), QStringLiteral("lib-shows")},
            {QStringLiteral("Name"), QStringLiteral("TV Shows")},
            {QStringLiteral("CollectionType"), QStringLiteral("tvshows")},
        };
        QJsonObject resp{{QStringLiteral("Items"), QJsonArray{movies, shows}}};
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET")
        && req.path == QStringLiteral("/Users/%1/Items/Resume").arg(m_activeUserId)) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QJsonArray items{
            makeMovieJson(QStringLiteral("mov-1"), QStringLiteral("Arrival"), 2016,
                          m_playedItems.contains(QStringLiteral("mov-1")),
                          m_favoriteItems.contains(QStringLiteral("mov-1")),
                          18'000'000'000LL),
        };
        writeJsonResponse(socket, 200, QJsonDocument(QJsonObject{{QStringLiteral("Items"), items}}).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/Shows/NextUp")) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QJsonArray items{
            makeEpisodeJson(QStringLiteral("ep-2"), QStringLiteral("Episode Two"),
                            QStringLiteral("ser-1"), QStringLiteral("Andor"),
                            1, 2, false, 0),
        };
        writeJsonResponse(socket, 200, QJsonDocument(QJsonObject{{QStringLiteral("Items"), items}}).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET")
        && req.path == QStringLiteral("/Users/%1/Items/Latest").arg(m_activeUserId)) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QUrlQuery q(req.query);
        const QString parentId = q.queryItemValue(QStringLiteral("ParentId"));
        QJsonArray items;
        if (parentId == QLatin1String("lib-shows")) {
            items.append(makeSeriesJson(QStringLiteral("ser-1"), QStringLiteral("Andor"), 2022, 11));
        } else {
            items.append(makeMovieJson(QStringLiteral("mov-1"), QStringLiteral("Arrival"), 2016, false, false));
        }
        // Jellyfin's /Items/Latest returns a top-level JSON array.
        writeJsonResponse(socket, 200, QJsonDocument(items).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET")
        && req.path == QStringLiteral("/Users/%1/Items").arg(m_activeUserId)) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QUrlQuery q(req.query);
        const QString parentId = q.queryItemValue(QStringLiteral("ParentId"));
        const QString searchTerm = q.queryItemValue(QStringLiteral("SearchTerm")).toLower();
        const QString includeTypes = q.queryItemValue(QStringLiteral("IncludeItemTypes"));
        const int startIndex = q.queryItemValue(QStringLiteral("StartIndex")).toInt();
        const int limit = q.hasQueryItem(QStringLiteral("Limit")) ? q.queryItemValue(QStringLiteral("Limit")).toInt() : 60;

        QVector<QJsonObject> catalog;
        if (parentId == QLatin1String("lib-shows")) {
            catalog.push_back(makeSeriesJson(QStringLiteral("ser-1"), QStringLiteral("Andor"), 2022, 11));
            catalog.push_back(makeSeriesJson(QStringLiteral("ser-2"), QStringLiteral("Severance"), 2022, 9));
        } else if (parentId == QLatin1String("lib-movies")) {
            catalog.push_back(makeMovieJson(QStringLiteral("mov-1"), QStringLiteral("Arrival"), 2016, false, false));
            catalog.push_back(makeMovieJson(QStringLiteral("mov-2"), QStringLiteral("Blade Runner 2049"), 2017, true, true));
            catalog.push_back(makeMovieJson(QStringLiteral("mov-3"), QStringLiteral("Dune"), 2021, false, false));
        } else if (parentId == QLatin1String("lib-boxsets")) {
            catalog.push_back(makeBoxSetJson(QStringLiteral("box-1"), QStringLiteral("Sci-Fi Classics"), 2, QStringLiteral("PremiereDate")));
        } else if (parentId == QLatin1String("box-1")) {
            catalog.push_back(makeMovieJson(QStringLiteral("mov-1"), QStringLiteral("Arrival"), 2016, false, false));
            catalog.push_back(makeMovieJson(QStringLiteral("mov-2"), QStringLiteral("Blade Runner 2049"), 2017, true, true));
        } else {
            catalog.push_back(makeMovieJson(QStringLiteral("mov-1"), QStringLiteral("Arrival"), 2016, false, false));
            catalog.push_back(makeMovieJson(QStringLiteral("mov-2"), QStringLiteral("Blade Runner 2049"), 2017, true, true));
            catalog.push_back(makeSeriesJson(QStringLiteral("ser-1"), QStringLiteral("Andor"), 2022, 11));
            catalog.push_back(makeEpisodeJson(QStringLiteral("ep-1"), QStringLiteral("Kassa"),
                                              QStringLiteral("ser-1"), QStringLiteral("Andor"), 1, 1, true, 0));
        }

        QVector<QJsonObject> filtered;
        for (const auto &obj : catalog) {
            if (!searchTerm.isEmpty()
                && !obj.value(QStringLiteral("Name")).toString().toLower().contains(searchTerm)) {
                continue;
            }
            if (!includeTypes.isEmpty()) {
                const QStringList allowed = includeTypes.split(QLatin1Char(','), Qt::SkipEmptyParts);
                if (!allowed.contains(obj.value(QStringLiteral("Type")).toString())) {
                    continue;
                }
            }
            filtered.push_back(obj);
        }

        QJsonArray pageItems;
        for (int i = startIndex; i < filtered.size() && pageItems.size() < limit; ++i) {
            pageItems.append(filtered.at(i));
        }

        QJsonObject resp;
        resp.insert(QStringLiteral("Items"), pageItems);
        resp.insert(QStringLiteral("TotalRecordCount"), static_cast<int>(filtered.size()));
        resp.insert(QStringLiteral("StartIndex"), startIndex);
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET")
        && req.path.startsWith(QStringLiteral("/Users/%1/Items/").arg(m_activeUserId))) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QString itemId = req.path.mid(QStringLiteral("/Users/%1/Items/").arg(m_activeUserId).size());
        if (itemId == QLatin1String("ser-1")) {
            writeJsonResponse(socket, 200,
                              QJsonDocument(makeSeriesJson(QStringLiteral("ser-1"), QStringLiteral("Andor"), 2022, 11))
                                  .toJson(QJsonDocument::Compact));
            return;
        }
        if (itemId == QLatin1String("box-1")) {
            writeJsonResponse(socket, 200,
                              QJsonDocument(makeBoxSetJson(QStringLiteral("box-1"), QStringLiteral("Sci-Fi Classics"), 2, QStringLiteral("PremiereDate")))
                                  .toJson(QJsonDocument::Compact));
            return;
        }
        if (itemId == QLatin1String("ep-1")) {
            writeJsonResponse(socket, 200,
                              QJsonDocument(makeEpisodeJson(QStringLiteral("ep-1"), QStringLiteral("Kassa"),
                                                            QStringLiteral("ser-1"), QStringLiteral("Andor"),
                                                            1, 1, true, 0))
                                  .toJson(QJsonDocument::Compact));
            return;
        }
        if (itemId == QLatin1String("ep-2")) {
            writeJsonResponse(socket, 200,
                              QJsonDocument(makeEpisodeJson(QStringLiteral("ep-2"), QStringLiteral("That Would Be Me"),
                                                            QStringLiteral("ser-1"), QStringLiteral("Andor"),
                                                            1, 2, false, 0))
                                  .toJson(QJsonDocument::Compact));
            return;
        }
        writeJsonResponse(socket, 200,
                          QJsonDocument(makeMovieJson(itemId, QStringLiteral("Arrival"), 2016,
                                                      m_playedItems.contains(itemId),
                                                      m_favoriteItems.contains(itemId),
                                                      18'000'000'000LL))
                              .toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/Shows/ser-1/Seasons")) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        QJsonObject s1{
            {QStringLiteral("Id"), QStringLiteral("sea-1")},
            {QStringLiteral("Name"), QStringLiteral("Season 1")},
            {QStringLiteral("Type"), QStringLiteral("Season")},
            {QStringLiteral("IndexNumber"), 1},
        };
        writeJsonResponse(socket, 200,
                          QJsonDocument(QJsonObject{{QStringLiteral("Items"), QJsonArray{s1}}})
                              .toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path == QLatin1String("/Shows/ser-1/Episodes")) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QJsonArray eps{
            makeEpisodeJson(QStringLiteral("ep-1"), QStringLiteral("Kassa"),
                            QStringLiteral("ser-1"), QStringLiteral("Andor"),
                            1, 1, true, 0),
            makeEpisodeJson(QStringLiteral("ep-2"), QStringLiteral("That Would Be Me"),
                            QStringLiteral("ser-1"), QStringLiteral("Andor"),
                            1, 2, false, 6'000'000'000LL),
        };
        writeJsonResponse(socket, 200,
                          QJsonDocument(QJsonObject{{QStringLiteral("Items"), eps}})
                              .toJson(QJsonDocument::Compact));
        return;
    }

    const QString playedPrefix = QStringLiteral("/Users/%1/PlayedItems/").arg(m_activeUserId);
    if (req.path.startsWith(playedPrefix)) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QString itemId = req.path.mid(playedPrefix.size());
        if (req.method == QLatin1String("POST")) {
            m_playedItems.insert(itemId);
        } else if (req.method == QLatin1String("DELETE")) {
            m_playedItems.remove(itemId);
        }
        writeJsonResponse(socket, 200, QByteArrayLiteral("{}"));
        return;
    }

    const QString favPrefix = QStringLiteral("/Users/%1/FavoriteItems/").arg(m_activeUserId);
    if (req.path.startsWith(favPrefix)) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QString itemId = req.path.mid(favPrefix.size());
        if (req.method == QLatin1String("POST")) {
            m_favoriteItems.insert(itemId);
        } else if (req.method == QLatin1String("DELETE")) {
            m_favoriteItems.remove(itemId);
        }
        writeJsonResponse(socket, 200, QByteArrayLiteral("{}"));
        return;
    }

    if (req.method == QLatin1String("GET") && req.path.startsWith(QLatin1String("/Items/"))
        && req.path.contains(QLatin1String("/Images/"))) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        // Minimal valid 1x1 transparent PNG
        static const QByteArray kPng = QByteArray::fromBase64(
            "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNkYAAAAAYAAjCB0C8AAAAASUVORK5CYII=");
        writeBytesResponse(socket, 200, QByteArrayLiteral("image/png"), kPng);
        return;
    }

    if (req.method == QLatin1String("POST") && req.path == QLatin1String("/3/image")) {
        const QString auth = req.headers.value(QStringLiteral("authorization"));
        if (!auth.startsWith(QLatin1String("Client-ID ")) || auth.size() <= 10 || req.body.isEmpty()) {
            writeStatusResponse(socket, 400);
            return;
        }
        const QJsonObject data{
            {QStringLiteral("id"), QStringLiteral("mockcover")},
            {QStringLiteral("link"), QStringLiteral("https://i.imgur.com/mockcover.jpg")},
        };
        const QJsonObject resp{
            {QStringLiteral("data"), data},
            {QStringLiteral("success"), true},
            {QStringLiteral("status"), 200},
        };
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("POST") && req.path == QLatin1String("/Sessions/Capabilities/Full")) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        writeStatusResponse(socket, 204);
        return;
    }

    if (req.method == QLatin1String("POST") && req.path.startsWith(QLatin1String("/Items/"))
        && req.path.endsWith(QLatin1String("/PlaybackInfo"))) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        const QString prefix = QStringLiteral("/Items/");
        const QString suffix = QStringLiteral("/PlaybackInfo");
        const QString itemId = req.path.mid(prefix.size(), req.path.size() - prefix.size() - suffix.size());

        const QJsonArray streams{
            QJsonObject{{QStringLiteral("Index"), 0}, {QStringLiteral("Type"), QStringLiteral("Video")},
                        {QStringLiteral("Codec"), QStringLiteral("hevc")}, {QStringLiteral("Width"), 3840},
                        {QStringLiteral("Height"), 2160}},
            QJsonObject{{QStringLiteral("Index"), 1}, {QStringLiteral("Type"), QStringLiteral("Audio")},
                        {QStringLiteral("Codec"), QStringLiteral("aac")}, {QStringLiteral("Language"), QStringLiteral("eng")},
                        {QStringLiteral("DisplayTitle"), QStringLiteral("English AAC")}, {QStringLiteral("IsDefault"), true}},
            QJsonObject{{QStringLiteral("Index"), 2}, {QStringLiteral("Type"), QStringLiteral("Audio")},
                        {QStringLiteral("Codec"), QStringLiteral("dts")}, {QStringLiteral("Language"), QStringLiteral("jpn")},
                        {QStringLiteral("DisplayTitle"), QStringLiteral("Japanese DTS")}},
            QJsonObject{{QStringLiteral("Index"), 3}, {QStringLiteral("Type"), QStringLiteral("Subtitle")},
                        {QStringLiteral("Codec"), QStringLiteral("ass")}, {QStringLiteral("Language"), QStringLiteral("eng")},
                        {QStringLiteral("DisplayTitle"), QStringLiteral("English ASS")}, {QStringLiteral("IsExternal"), false}},
            QJsonObject{{QStringLiteral("Index"), 4}, {QStringLiteral("Type"), QStringLiteral("Subtitle")},
                        {QStringLiteral("Codec"), QStringLiteral("srt")}, {QStringLiteral("Language"), QStringLiteral("spa")},
                        {QStringLiteral("DisplayTitle"), QStringLiteral("Spanish External")},
                        {QStringLiteral("IsExternal"), true},
                        {QStringLiteral("DeliveryMethod"), QStringLiteral("External")},
                        {QStringLiteral("DeliveryUrl"),
                         QStringLiteral("/Videos/%1/%1/Subtitles/4/0/Stream.srt").arg(itemId)}},
        };

        QJsonObject source;
        source.insert(QStringLiteral("Id"), itemId);
        source.insert(QStringLiteral("Name"), QStringLiteral("Main"));
        source.insert(QStringLiteral("Container"), QStringLiteral("mkv"));
        source.insert(QStringLiteral("ETag"), QStringLiteral("etag-123"));
        source.insert(QStringLiteral("RunTimeTicks"), 72'000'000'000LL);
        source.insert(QStringLiteral("SupportsDirectPlay"), !m_forceTranscode);
        source.insert(QStringLiteral("SupportsDirectStream"), !m_forceTranscode);
        source.insert(QStringLiteral("SupportsTranscoding"), true);
        if (m_forceTranscode) {
            source.insert(QStringLiteral("TranscodingUrl"),
                          QStringLiteral("/Videos/%1/master.m3u8?MediaSourceId=%1").arg(itemId));
            source.insert(QStringLiteral("TranscodingSubProtocol"), QStringLiteral("hls"));
        }
        source.insert(QStringLiteral("DefaultAudioStreamIndex"), 1);
        source.insert(QStringLiteral("MediaStreams"), streams);

        QJsonObject resp;
        resp.insert(QStringLiteral("PlaySessionId"), QStringLiteral("ps-session-42"));
        resp.insert(QStringLiteral("MediaSources"), QJsonArray{source});
        writeJsonResponse(socket, 200, QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (req.method == QLatin1String("POST")
        && (req.path == QLatin1String("/Sessions/Playing")
            || req.path == QLatin1String("/Sessions/Playing/Progress")
            || req.path == QLatin1String("/Sessions/Playing/Stopped"))) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        writeStatusResponse(socket, 204);
        return;
    }

    if (req.method == QLatin1String("DELETE") && req.path == QLatin1String("/Videos/ActiveEncodings")) {
        if (!isAuthorized) {
            writeStatusResponse(socket, 401);
            return;
        }
        writeStatusResponse(socket, 204);
        return;
    }

    writeStatusResponse(socket, 404);
}

void MockJellyfinServer::writeJsonResponse(QTcpSocket *socket, int statusCode, const QByteArray &body)
{
    writeBytesResponse(socket, statusCode, QByteArrayLiteral("application/json; charset=utf-8"), body);
}

void MockJellyfinServer::writeBytesResponse(QTcpSocket *socket,
                                            int statusCode,
                                            const QByteArray &contentType,
                                            const QByteArray &body)
{
    QByteArray resp;
    resp.append(QStringLiteral("HTTP/1.1 %1 OK\r\n").arg(statusCode).toUtf8());
    resp.append("Content-Type: " + contentType + "\r\n");
    resp.append("Connection: close\r\n");
    resp.append(QStringLiteral("Content-Length: %1\r\n\r\n").arg(body.size()).toUtf8());
    resp.append(body);
    socket->write(resp);
    socket->disconnectFromHost();
}

void MockJellyfinServer::writeStatusResponse(QTcpSocket *socket, int statusCode, const QByteArray &body)
{
    QByteArray resp;
    resp.append(QStringLiteral("HTTP/1.1 %1 Status\r\n").arg(statusCode).toUtf8());
    resp.append("Connection: close\r\n");
    resp.append(QStringLiteral("Content-Length: %1\r\n\r\n").arg(body.size()).toUtf8());
    resp.append(body);
    socket->write(resp);
    socket->disconnectFromHost();
}

} // namespace jellyfinqt::tests
