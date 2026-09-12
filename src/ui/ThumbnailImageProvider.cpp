#include "ThumbnailImageProvider.h"

#include <QMutexLocker>
#include <QUrl>

#include "imaging/ThumbnailProvider.h"

namespace {
// Matches the tile artwork area. Requested rather than taken from the caller so
// every tile shares one cache entry regardless of transient layout sizes.
const QSize kThumbnailSize(160, 112);
// Max number of thumbnails kept in memory (~70 MB maximum).
constexpr int kMaxCachedThumbnails = 1000;
}  // namespace

ThumbnailImageProvider::ThumbnailImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image) {
    m_cache.setMaxCost(kMaxCachedThumbnails);
}

QImage ThumbnailImageProvider::requestImage(const QString& id, QSize* size,
                                            const QSize& requestedSize) {
    Q_UNUSED(requestedSize);

    // Qt hands the id over exactly as it appeared in the URL, still
    // percent-encoded. Decoding here rather than sending a raw path keeps
    // characters like '#' in a filename from truncating the URL.
    const QString path = QUrl::fromPercentEncoding(id.toUtf8());

    {
        QMutexLocker locker(&m_mutex);
        if (QImage* cached = m_cache.object(path)) {
            if (size) *size = cached->size();
            return *cached;
        }
    }

    // Deliberately outside the lock: this decodes an image or calls into the
    // Windows shell, and holding the mutex would serialise every tile.
    const ThumbnailProvider::Result result =
        ThumbnailProvider::thumbnailFor(path, kThumbnailSize);

    QMutexLocker locker(&m_mutex);
    // A null result is cached too. Without that, every repaint would retry a
    // file the platform has already said it cannot render.
    m_cache.insert(path, new QImage(result.image));
    if (size) *size = result.image.size();
    return result.image;
}

void ThumbnailImageProvider::clearCache() {
    QMutexLocker locker(&m_mutex);
    m_cache.clear();
}
