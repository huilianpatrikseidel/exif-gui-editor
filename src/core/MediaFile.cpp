#include "MediaFile.h"

#include <QFileInfo>
#include <QSet>

namespace {

// ExifTool's own read/write matrix decides these lists, not guesswork. See
// docs/03-exiftool-reference/large-files-and-quicktime.md.
const QStringList& photos() {
    static const QStringList list = {
        "jpg", "jpeg", "jpe", "tif", "tiff", "png", "heic", "heif", "avif", "webp",
        // Raw formats ExifTool writes.
        "dng", "cr2", "cr3", "nef", "nrw", "arw", "srf", "sr2", "orf", "ori",
        "rw2", "raf", "srw", "pef", "erf", "3fr", "iiq", "mrw",
    };
    return list;
}

const QStringList& videos() {
    static const QStringList list = {"mp4", "mov", "m4v", "3gp", "3g2", "m4a", "qt"};
    return list;
}

// Recognised so the grid can say *why* they are skipped, rather than letting a
// batch discover it halfway through.
const QStringList& readOnly() {
    static const QStringList list = {
        "mkv", "webm", "avi", "wmv", "asf", "flv", "mts", "m2ts", "mpg", "mpeg",
        "vob", "rm", "ogv", "divx",
    };
    return list;
}

QSet<QString> toSet(const QStringList& list) {
    return QSet<QString>(list.begin(), list.end());
}

}  // namespace

QString MediaFile::fileName() const {
    return QFileInfo(path).fileName();
}

MediaFile::Kind MediaFile::kindForPath(const QString& path) {
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix.isEmpty()) return Kind::Unknown;

    static const QSet<QString> photoSet = toSet(photos());
    static const QSet<QString> videoSet = toSet(videos());
    static const QSet<QString> readOnlySet = toSet(readOnly());

    if (photoSet.contains(suffix)) return Kind::Photo;
    if (videoSet.contains(suffix)) return Kind::Video;
    if (readOnlySet.contains(suffix)) return Kind::ReadOnly;
    return Kind::Unknown;
}

QStringList MediaFile::photoExtensions() { return photos(); }
QStringList MediaFile::videoExtensions() { return videos(); }
QStringList MediaFile::readOnlyExtensions() { return readOnly(); }

QStringList MediaFile::allExtensions() {
    return photos() + videos() + readOnly();
}
