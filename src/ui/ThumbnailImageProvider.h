#pragma once
#include <QCache>
#include <QMutex>
#include <QQuickImageProvider>
#include "ui/AppLibExport.h"

// Serves grid thumbnails to QML as image://thumbnails/<absolute path>.
//
// Replaces the QThreadPool the widget model used to run. QML's Image element
// with `asynchronous: true` already calls requestImage on a worker thread and
// only asks for what is on screen, so the scheduling that had to be written by
// hand comes for free here.
//
// requestImage is called from several threads at once; the cache is guarded
// and bound to an LRU maximum to avoid unbounded memory usage.
class APPLIB_EXPORT ThumbnailImageProvider : public QQuickImageProvider {
public:
    ThumbnailImageProvider();

    QImage requestImage(const QString& id, QSize* size,
                        const QSize& requestedSize) override;

    void clearCache();

private:
    QMutex m_mutex;
    QCache<QString, QImage> m_cache;
};
