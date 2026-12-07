#include "ui/models/ArtworkImageProvider.hpp"

#include <QImage>
#include <QMetaObject>
#include <QPointer>
#include <QQuickTextureFactory>
#include <QRunnable>
#include <QThreadPool>
#include <QUrl>

#include <atomic>

namespace jellyfinqt::ui {

namespace {

class DecodeTask final : public QRunnable {
public:
    DecodeTask(QByteArray bytes, QSize requestedSize, std::function<void(QImage)> onDecoded)
        : m_bytes(std::move(bytes))
        , m_requestedSize(requestedSize)
        , m_onDecoded(std::move(onDecoded))
    {
    }

    void run() override
    {
        QImage image;
        image.loadFromData(m_bytes);
        if (!image.isNull() && m_requestedSize.isValid()
            && (m_requestedSize.width() > 0 || m_requestedSize.height() > 0)) {
            image = image.scaled(m_requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        m_onDecoded(std::move(image));
    }

private:
    QByteArray m_bytes;
    QSize m_requestedSize;
    std::function<void(QImage)> m_onDecoded;
};

class ArtworkImageResponse final : public QQuickImageResponse {
public:
    ArtworkImageResponse(core::jellyfin::JellyfinClient &client,
                         core::cache::ImageCache &cache,
                         QString serverId,
                         const QString &id,
                         const QSize &requestedSize)
    {
        const QStringList parts = id.split(QLatin1Char('/'));
        if (parts.size() < 2) {
            m_error = QStringLiteral("Invalid image URI.");
            emit finished();
            return;
        }

        const QString itemId = QUrl::fromPercentEncoding(parts[0].toUtf8());
        const QString imageType = QUrl::fromPercentEncoding(parts[1].toUtf8());
        int maxWidth = parts.size() >= 3 ? parts[2].toInt() : 400;
        if (maxWidth <= 0) {
            maxWidth = 400;
        }
        const QString tag = parts.size() >= 4 ? QUrl::fromPercentEncoding(parts[3].toUtf8()) : QString();

        const QString cacheKey = core::cache::ImageCache::makeKey(serverId, itemId, imageType, tag, maxWidth);
        if (const auto cached = cache.lookup(cacheKey); cached.has_value()) {
            decodeAsync(*cached, requestedSize);
            return;
        }

        QPointer<ArtworkImageResponse> self(this);
        QMetaObject::invokeMethod(&client, [self, &client, &cache, cacheKey, itemId, imageType, tag, maxWidth, requestedSize]() {
            if (!self || self->m_cancelled.load()) {
                return;
            }
            const QUrl url = client.buildImageUrl(itemId, imageType, tag, maxWidth);
            if (!url.isValid()) {
                self->finishWithError(QStringLiteral("Unable to build image URL."));
                return;
            }
            client.fetchImageBytes(url, [self, &cache, cacheKey, requestedSize](auto result) {
                if (!self || self->m_cancelled.load()) {
                    return;
                }
                if (!result.ok()) {
                    self->finishWithError(result.error().message);
                    return;
                }
                cache.store(cacheKey, result.value());
                self->decodeAsync(result.value(), requestedSize);
            });
        }, Qt::QueuedConnection);
    }

    QQuickTextureFactory *textureFactory() const override
    {
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    QString errorString() const override
    {
        return m_error;
    }

    void cancel() override
    {
        m_cancelled.store(true);
    }

private:
    void decodeAsync(const QByteArray &bytes, const QSize &requestedSize)
    {
        QPointer<ArtworkImageResponse> self(this);
        auto *task = new DecodeTask(bytes, requestedSize, [self](QImage decoded) {
            if (!self) {
                return;
            }
            QMetaObject::invokeMethod(self, [self, img = std::move(decoded)]() mutable {
                if (!self) {
                    return;
                }
                if (self->m_cancelled.load()) {
                    self->finishWithError(QStringLiteral("Cancelled."));
                    return;
                }
                if (img.isNull()) {
                    self->finishWithError(QStringLiteral("Failed to decode artwork image."));
                    return;
                }
                self->m_image = std::move(img);
                emit self->finished();
            }, Qt::QueuedConnection);
        });
        task->setAutoDelete(true);
        QThreadPool::globalInstance()->start(task);
    }

    void finishWithError(const QString &msg)
    {
        m_error = msg;
        emit finished();
    }

    QImage m_image;
    QString m_error;
    std::atomic<bool> m_cancelled{false};
};

} // namespace

ArtworkImageProvider::ArtworkImageProvider(core::jellyfin::JellyfinClient &client,
                                           core::cache::ImageCache &imageCache)
    : m_client(client)
    , m_imageCache(imageCache)
{
}

void ArtworkImageProvider::setServerId(const QString &serverId)
{
    m_serverId = serverId;
}

QQuickImageResponse *ArtworkImageProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    return new ArtworkImageResponse(m_client, m_imageCache, m_serverId, id, requestedSize);
}

} // namespace jellyfinqt::ui
