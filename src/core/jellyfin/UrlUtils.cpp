#include "core/jellyfin/UrlUtils.hpp"

#include <QStringList>

namespace jellyfinqt::core::jellyfin {

namespace {

QString escapeAuthValue(QString value)
{
    value.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    value.replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return value;
}

} // namespace

QString normalizeServerUrl(const QString &rawInput)
{
    QString trimmed = rawInput.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    const bool hasScheme = trimmed.contains(QStringLiteral("://"));
    if (!hasScheme) {
        trimmed.prepend(QStringLiteral("http://"));
    }

    QUrl url = QUrl::fromUserInput(trimmed);
    if (!url.isValid() || url.host().isEmpty()) {
        return {};
    }

    if (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https")) {
        return {};
    }

    if (!hasScheme && url.port() == -1) {
        url.setPort(8096);
    }

    QString path = url.path();
    while (path.endsWith(QLatin1Char('/'))) {
        path.chop(1);
    }
    url.setPath(path);
    url.setQuery(QString());
    url.setFragment(QString());

    return url.toString(QUrl::StripTrailingSlash);
}

QUrl buildApiUrl(const QString &normalizedBaseUrl, const QString &relativePath)
{
    QUrl base(normalizedBaseUrl);
    if (!base.isValid()) {
        return {};
    }

    QString basePath = base.path();
    while (basePath.endsWith(QLatin1Char('/'))) {
        basePath.chop(1);
    }

    QString rel = relativePath;
    if (!rel.startsWith(QLatin1Char('/'))) {
        rel.prepend(QLatin1Char('/'));
    }

    base.setPath(basePath + rel);
    return base;
}

QString buildAuthorizationHeader(const QString &clientName,
                                 const QString &deviceName,
                                 const QString &deviceId,
                                 const QString &clientVersion,
                                 const QString &accessToken)
{
    QStringList parts;
    parts << QStringLiteral("Client=\"%1\"").arg(escapeAuthValue(clientName));
    parts << QStringLiteral("Device=\"%1\"").arg(escapeAuthValue(deviceName));
    parts << QStringLiteral("DeviceId=\"%1\"").arg(escapeAuthValue(deviceId));
    parts << QStringLiteral("Version=\"%1\"").arg(escapeAuthValue(clientVersion));
    if (!accessToken.isEmpty()) {
        parts << QStringLiteral("Token=\"%1\"").arg(escapeAuthValue(accessToken));
    }

    return QStringLiteral("MediaBrowser ") + parts.join(QStringLiteral(", "));
}

} // namespace jellyfinqt::core::jellyfin
