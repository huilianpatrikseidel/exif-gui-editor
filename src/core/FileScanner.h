#pragma once

#include <atomic>
#include <string>
#include <vector>

#include "core/CoreLibExport.h"
#include "core/MediaFile.h"

class CORELIB_EXPORT FileScanner {
public:
    struct Options {
        bool recursive = true;
        bool includeReadOnly = true;
        bool followSymlinks = false;
    };

    static std::vector<MediaFile> scan(const std::vector<std::string>& paths,
                                       const Options& options,
                                       const std::atomic_bool* cancelled = nullptr);
};
