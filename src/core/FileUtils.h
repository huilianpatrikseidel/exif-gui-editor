#pragma once

#include <string>

#include "core/CoreLibExport.h"

class CORELIB_EXPORT FileUtils {
public:
    // Atomically replaces targetPath with sourcePath without deleting targetPath first.
    static bool atomicReplaceFile(const std::string& sourcePath,
                                  const std::string& targetPath,
                                  std::string* error = nullptr);

    // Creates a pristine backup copy (<sourcePath>.bak). Does not overwrite an existing .bak.
    static bool createBackupFile(const std::string& sourcePath,
                                 std::string* error = nullptr);
};
