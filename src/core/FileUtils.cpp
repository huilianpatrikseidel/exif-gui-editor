#include "core/FileUtils.h"

#include "common/Utf8.h"

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <cerrno>
#  include <cstdio>
#  include <cstring>
#endif

bool FileUtils::atomicReplaceFile(const std::string& sourcePath,
                                  const std::string& targetPath,
                                  std::string* error) {
    if (!ege::fileExists(sourcePath)) {
        if (error) *error = "Source replacement file does not exist: " + sourcePath;
        return false;
    }

    if (sourcePath == targetPath) {
        return true;
    }

#if defined(_WIN32)
    const std::wstring wSrc = ege::toWide(ege::toNativeSeparators(sourcePath));
    const std::wstring wDst = ege::toWide(ege::toNativeSeparators(targetPath));
    DWORD lastError = 0;

    if (ege::fileExists(targetPath)) {
        if (ReplaceFileW(
                wDst.c_str(), wSrc.c_str(), nullptr,
                REPLACEFILE_WRITE_THROUGH | REPLACEFILE_IGNORE_MERGE_ERRORS,
                nullptr, nullptr)) {
            return true;
        }
        lastError = GetLastError();
    }

    if (MoveFileExW(wSrc.c_str(), wDst.c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }
    lastError = GetLastError();

    if (ege::fileExists(targetPath)) {
        const DWORD attrs = GetFileAttributesW(wDst.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) {
            SetFileAttributesW(wDst.c_str(), attrs & ~FILE_ATTRIBUTE_READONLY);
            if (ReplaceFileW(
                    wDst.c_str(), wSrc.c_str(), nullptr,
                    REPLACEFILE_WRITE_THROUGH | REPLACEFILE_IGNORE_MERGE_ERRORS,
                    nullptr, nullptr)) {
                SetFileAttributesW(wDst.c_str(), attrs);
                return true;
            }
            if (MoveFileExW(wSrc.c_str(), wDst.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                SetFileAttributesW(wDst.c_str(), attrs);
                return true;
            }
            lastError = GetLastError();
            SetFileAttributesW(wDst.c_str(), attrs);
        }
    }

    if (error) {
        *error = "Failed to replace '" + targetPath + "' with '" + sourcePath +
                 "' (Win32 error " + std::to_string(lastError) + ")";
    }
    return false;
#else
    if (::rename(sourcePath.c_str(), targetPath.c_str()) == 0) {
        return true;
    }
    if (error) {
        *error = "Failed to rename '" + sourcePath + "' to '" + targetPath +
                 "': " + std::strerror(errno);
    }
    return false;
#endif
}

bool FileUtils::createBackupFile(const std::string& sourcePath, std::string* error) {
    if (!ege::isRegularFile(sourcePath)) {
        if (error) *error = "Original file not found for backup: " + sourcePath;
        return false;
    }

    const std::string bakPath = sourcePath + ".bak";
    if (ege::fileExists(bakPath)) {
        // Pristine original policy: if foto.ext.bak already exists, do not overwrite it.
        return true;
    }

    if (!ege::copyFile(sourcePath, bakPath, false)) {
        if (error) *error = "Failed to create backup copy: " + bakPath;
        return false;
    }

    return true;
}
