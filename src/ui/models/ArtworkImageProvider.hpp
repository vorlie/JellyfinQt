#pragma once

#include "core/cache/ImageCache.hpp"
#include "core/jellyfin/JellyfinClient.hpp"

#include <QQuickAsyncImageProvider>
#include <QString>

namespace jellyfinqt::ui {

class ArtworkImageProvider final : public QQuickAsyncImageProvider {
public:
    ArtworkImageProvider(core::jellyfin::JellyfinClient &client,
                         core::cache::ImageCache &imageCache);

    void setServerId(const QString &serverId);

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    core::jellyfin::JellyfinClient &m_client;
    core::cache::ImageCache &m_imageCache;
    QString m_serverId;
};

} // namespace jellyfinqt::ui
