#pragma once
#include <QList>
#include <QStringList>
#include <atomic>
#include "CoreLibExport.h"
#include "core/MediaFile.h"

// Turns whatever the user dropped - files, folders, or a mix - into a list of
// media files.
//
// Deliberately free of Qt signals and threads: it is a pure transformation, so
// it can be tested directly and run from QtConcurrent without ceremony.
class CORELIB_EXPORT FileScanner {
public:
    struct Options {
        bool recursive = false;

        // List MKV/AVI/WMV as MediaFile::Kind::ReadOnly instead of dropping
        // them. Showing why a file will be skipped beats it vanishing.
        bool includeReadOnly = true;

        // Follow directory symlinks. Off by default: a self-referential link
        // turns a scan into an infinite walk.
        bool followSymlinks = false;
    };

    // Results are de-duplicated by absolute path and sorted by path, so the grid
    // has a stable order regardless of how the drop was assembled.
    //
    // Pass `cancelled` to abort a long walk; it is polled between entries.
    static QList<MediaFile> scan(const QStringList& paths, const Options& options,
                                 const std::atomic_bool* cancelled = nullptr);
};
