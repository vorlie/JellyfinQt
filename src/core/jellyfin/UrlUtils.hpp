#pragma once

#include <QString>
#include <QUrl>

namespace jellyfinqt::core::jellyfin {

QString normalizeServerUrl(const QString &rawInput);
QUrl buildApiUrl(const QString &normalizedBaseUrl, const QString &relativePath);
QString buildAuthorizationHeader(const QString &clientName,
                                 const QString &deviceName,
                                 const QString &deviceId,
                                 const QString &clientVersion,
                                 const QString &accessToken = QString());

} // namespace jellyfinqt::core::jellyfin
