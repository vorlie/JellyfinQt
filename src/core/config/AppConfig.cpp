#include "core/config/AppConfig.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <utility>

namespace jellyfinqt::core::config {

AppConfig::AppConfig()
    : m_configDirPath(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
{
    if (m_configDirPath.isEmpty()) {
        m_configDirPath = QDir::homePath() + QStringLiteral("/.config/JellyfinQt");
    }
    m_deviceId = generateDeviceId();
}

AppConfig::AppConfig(QString configDirPath)
    : m_configDirPath(std::move(configDirPath))
{
    m_deviceId = generateDeviceId();
}

QString AppConfig::configFilePath() const
{
    return QDir(m_configDirPath).filePath(QStringLiteral("config.json"));
}

QString AppConfig::deviceId() const
{
    return m_deviceId;
}

const QVector<SavedServer> &AppConfig::savedServers() const
{
    return m_servers;
}

std::optional<SavedServer> AppConfig::findServer(const QString &serverId) const
{
    for (const auto &server : m_servers) {
        if (server.id == serverId) {
            return server;
        }
    }
    return std::nullopt;
}

void AppConfig::upsertServer(const SavedServer &server)
{
    for (auto &existing : m_servers) {
        if (existing.id == server.id) {
            existing = server;
            return;
        }
    }
    m_servers.push_back(server);
}

bool AppConfig::removeServer(const QString &serverId)
{
    for (qsizetype i = 0; i < m_servers.size(); ++i) {
        if (m_servers[i].id == serverId) {
            m_servers.removeAt(i);
            if (m_activeServerId == serverId) {
                m_activeServerId.clear();
            }
            return true;
        }
    }
    return false;
}

QString AppConfig::activeServerId() const
{
    return m_activeServerId;
}

void AppConfig::setActiveServerId(const QString &serverId)
{
    m_activeServerId = serverId;
}

bool AppConfig::hardwareDecodingEnabled() const
{
    return m_hardwareDecodingEnabled;
}

void AppConfig::setHardwareDecodingEnabled(bool enabled)
{
    m_hardwareDecodingEnabled = enabled;
}

int AppConfig::maxStreamingBitrate() const
{
    return m_maxStreamingBitrate;
}

void AppConfig::setMaxStreamingBitrate(int bitrate)
{
    m_maxStreamingBitrate = bitrate > 0 ? bitrate : kDefaultMaxStreamingBitrate;
}

bool AppConfig::inhibitIdleDuringPlayback() const
{
    return m_inhibitIdleDuringPlayback;
}

void AppConfig::setInhibitIdleDuringPlayback(bool inhibit)
{
    m_inhibitIdleDuringPlayback = inhibit;
}

bool AppConfig::discordRpcEnabled() const
{
    return m_discordRpcEnabled;
}

void AppConfig::setDiscordRpcEnabled(bool enabled)
{
    m_discordRpcEnabled = enabled;
}

QString AppConfig::discordClientId() const
{
    return m_discordClientId;
}

void AppConfig::setDiscordClientId(const QString &clientId)
{
    const QString trimmed = clientId.trimmed();
    m_discordClientId = trimmed.isEmpty()
        ? QString::fromLatin1(kDefaultDiscordClientId)
        : trimmed;
}

QString AppConfig::imgurClientId() const
{
    return m_imgurClientId;
}

void AppConfig::setImgurClientId(const QString &clientId)
{
    m_imgurClientId = clientId.trimmed();
}

bool AppConfig::load()
{
    QFile file(configFilePath());
    if (!file.exists()) {
        m_servers.clear();
        m_activeServerId.clear();
        m_hardwareDecodingEnabled = true;
        m_maxStreamingBitrate = kDefaultMaxStreamingBitrate;
        m_inhibitIdleDuringPlayback = true;
        m_discordRpcEnabled = true;
        m_discordClientId = QString::fromLatin1(kDefaultDiscordClientId);
        m_imgurClientId.clear();
        if (m_deviceId.isEmpty()) {
            m_deviceId = generateDeviceId();
        }
        return true;
    }

    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        return false;
    }

    const QJsonObject root = doc.object();
    const QString loadedDeviceId = root.value(QStringLiteral("deviceId")).toString().trimmed();
    m_deviceId = loadedDeviceId.isEmpty() ? generateDeviceId() : loadedDeviceId;
    m_activeServerId = root.value(QStringLiteral("activeServerId")).toString();

    const QJsonObject settings = root.value(QStringLiteral("settings")).toObject();
    m_hardwareDecodingEnabled = settings.value(QStringLiteral("hardwareDecodingEnabled")).toBool(true);
    m_maxStreamingBitrate = settings.value(QStringLiteral("maxStreamingBitrate")).toInt(kDefaultMaxStreamingBitrate);
    if (m_maxStreamingBitrate <= 0) {
        m_maxStreamingBitrate = kDefaultMaxStreamingBitrate;
    }
    m_inhibitIdleDuringPlayback = settings.value(QStringLiteral("inhibitIdleDuringPlayback")).toBool(true);
    m_discordRpcEnabled = settings.value(QStringLiteral("discordRpcEnabled")).toBool(true);
    const QString loadedDiscordId = settings.value(QStringLiteral("discordClientId")).toString().trimmed();
    if (loadedDiscordId.isEmpty() || loadedDiscordId == QLatin1String("1053747938519679018")) {
        m_discordClientId = QString::fromLatin1(kDefaultDiscordClientId);
    } else {
        m_discordClientId = loadedDiscordId;
    }
    if (settings.contains(QStringLiteral("imgurClientId"))) {
        m_imgurClientId = settings.value(QStringLiteral("imgurClientId")).toString().trimmed();
    } else {
        m_imgurClientId.clear();
    }

    m_servers.clear();
    const QJsonArray serversArray = root.value(QStringLiteral("servers")).toArray();
    m_servers.reserve(serversArray.size());
    for (const auto &entry : serversArray) {
        if (!entry.isObject()) {
            continue;
        }
        const QJsonObject obj = entry.toObject();
        SavedServer server;
        server.id = obj.value(QStringLiteral("id")).toString();
        server.name = obj.value(QStringLiteral("name")).toString();
        server.url = obj.value(QStringLiteral("url")).toString();
        server.lastUserId = obj.value(QStringLiteral("lastUserId")).toString();
        server.lastUsername = obj.value(QStringLiteral("lastUsername")).toString();
        if (!server.id.isEmpty() && !server.url.isEmpty()) {
            m_servers.push_back(std::move(server));
        }
    }

    return true;
}

bool AppConfig::save() const
{
    QDir dir(m_configDirPath);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    QJsonArray serversArray;
    for (const auto &server : m_servers) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), server.id);
        obj.insert(QStringLiteral("name"), server.name);
        obj.insert(QStringLiteral("url"), server.url);
        obj.insert(QStringLiteral("lastUserId"), server.lastUserId);
        obj.insert(QStringLiteral("lastUsername"), server.lastUsername);
        serversArray.append(obj);
    }

    QJsonObject settings;
    settings.insert(QStringLiteral("hardwareDecodingEnabled"), m_hardwareDecodingEnabled);
    settings.insert(QStringLiteral("maxStreamingBitrate"), m_maxStreamingBitrate);
    settings.insert(QStringLiteral("inhibitIdleDuringPlayback"), m_inhibitIdleDuringPlayback);
    settings.insert(QStringLiteral("discordRpcEnabled"), m_discordRpcEnabled);
    settings.insert(QStringLiteral("discordClientId"), m_discordClientId);
    settings.insert(QStringLiteral("imgurClientId"), m_imgurClientId);

    QJsonObject root;
    root.insert(QStringLiteral("deviceId"), m_deviceId);
    root.insert(QStringLiteral("activeServerId"), m_activeServerId);
    root.insert(QStringLiteral("settings"), settings);
    root.insert(QStringLiteral("servers"), serversArray);

    QSaveFile file(configFilePath());
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }

    const QByteArray payload = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return false;
    }

    return file.commit();
}

QString AppConfig::generateDeviceId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace jellyfinqt::core::config
