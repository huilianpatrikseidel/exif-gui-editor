#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>

#include "core/CoreLibExport.h"

class CORELIB_EXPORT FileUtils {
public:
    using BackupProgressFn = std::function<void(int64_t copiedBytes, int64_t totalBytes)>;

    // Atomically replaces targetPath with sourcePath without deleting targetPath first.
    static bool atomicReplaceFile(const std::string& sourcePath,
                                  const std::string& targetPath,
                                  std::string* error = nullptr);

    // Creates a pristine backup copy (<sourcePath>.bak) in 4 MiB chunks with
    // optional progress updates and instant cancellation cleanup. Does not overwrite an existing .bak.
    static bool createBackupFile(const std::string& sourcePath,
                                 std::string* error = nullptr,
                                 const BackupProgressFn& onProgress = {},
                                 const std::atomic_bool* cancelFlag = nullptr);
};
