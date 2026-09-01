#include "FileScanner.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QSet>

#include <algorithm>

namespace {

bool isCancelled(const std::atomic_bool* flag) {
    return flag && flag->load();
}

void consider(const QFileInfo& info, const FileScanner::Options& options,
              QSet<QString>* seen, QList<MediaFile>* out) {
    const MediaFile::Kind kind = MediaFile::kindForPath(info.filePath());
    if (kind == MediaFile::Kind::Unknown) return;
    if (kind == MediaFile::Kind::ReadOnly && !options.includeReadOnly) return;

    const QString absolute = info.absoluteFilePath();
    if (seen->contains(absolute)) return;
    seen->insert(absolute);

    MediaFile file;
    file.path = absolute;
    file.sizeBytes = info.size();
    file.kind = kind;
    out->append(file);
}

}  // namespace

QList<MediaFile> FileScanner::scan(const QStringList& paths, const Options& options,
                                   const std::atomic_bool* cancelled) {
    QList<MediaFile> results;
    QSet<QString> seen;

    for (const QString& path : paths) {
        if (isCancelled(cancelled)) break;

        const QFileInfo info(path);
        if (!info.exists()) continue;

        if (info.isFile()) {
            // A file named explicitly is taken at its word: the user picked it,
            // so it is listed even if the extension is one we would not have
            // walked into on our own.
            consider(info, options, &seen, &results);
            continue;
        }
        if (!info.isDir()) continue;

        QDirIterator::IteratorFlags flags = QDirIterator::NoIteratorFlags;
        if (options.recursive) flags |= QDirIterator::Subdirectories;
        if (options.followSymlinks) flags |= QDirIterator::FollowSymlinks;

        QDirIterator iterator(info.absoluteFilePath(), QDir::Files | QDir::NoDotAndDotDot,
                              flags);
        while (iterator.hasNext()) {
            if (isCancelled(cancelled)) return results;
            iterator.next();
            consider(iterator.fileInfo(), options, &seen, &results);
        }
    }

    std::sort(results.begin(), results.end(),
              [](const MediaFile& a, const MediaFile& b) { return a.path < b.path; });
    return results;
}
