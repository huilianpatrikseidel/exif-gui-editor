#include "core/FileUtils.h"

#include "common/Utf8.h"

#include <algorithm>
#include <vector>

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
#  include <fcntl.h>
#  include <unistd.h>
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

bool FileUtils::createBackupFile(const std::string& sourcePath,
                                 std::string* error,
                                 const BackupProgressFn& onProgress,
                                 const std::atomic_bool* cancelFlag) {
    if (!ege::isRegularFile(sourcePath)) {
        if (error) *error = "Original file not found for backup: " + sourcePath;
        return false;
    }

    const std::string bakPath = sourcePath + ".bak";
    if (ege::fileExists(bakPath)) {
        // Pristine original policy: if foto.ext.bak already exists, do not overwrite it.
        return true;
    }

    if (cancelFlag && cancelFlag->load()) {
        if (error) *error = "Operation cancelled.";
        return false;
    }

    const int64_t totalBytes = ege::fileSize(sourcePath);
    const std::string tmpBakPath = bakPath + ".ege_tmp";
    if (ege::fileExists(tmpBakPath)) {
        ege::removeFile(tmpBakPath);
    }

    if (onProgress) onProgress(0, totalBytes);

    constexpr size_t kChunkSize = 4u * 1024u * 1024u;
    std::vector<char> buffer(kChunkSize);
    int64_t copiedBytes = 0;

#if defined(_WIN32)
    const std::wstring wSrc = ege::toWide(ege::toNativeSeparators(sourcePath));
    const std::wstring wTmp = ege::toWide(ege::toNativeSeparators(tmpBakPath));
    const std::wstring wBak = ege::toWide(ege::toNativeSeparators(bakPath));

    HANDLE hSrc = CreateFileW(
        wSrc.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
        OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hSrc == INVALID_HANDLE_VALUE) {
        if (error) *error = "Failed to open source for backup: " + sourcePath;
        return false;
    }

    HANDLE hDst = CreateFileW(
        wTmp.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hDst == INVALID_HANDLE_VALUE) {
        CloseHandle(hSrc);
        if (error) *error = "Failed to create backup copy: " + bakPath;
        return false;
    }

    bool cancelled = false;
    bool ioOk = true;
    DWORD lastErr = 0;
    for (;;) {
        if (cancelFlag && cancelFlag->load()) {
            cancelled = true;
            break;
        }
        DWORD readBytes = 0;
        if (!ReadFile(hSrc, buffer.data(), static_cast<DWORD>(buffer.size()), &readBytes, nullptr)) {
            ioOk = false;
            lastErr = GetLastError();
            break;
        }
        if (readBytes == 0) break;

        DWORD offset = 0;
        while (offset < readBytes) {
            DWORD written = 0;
            if (!WriteFile(hDst, buffer.data() + offset, readBytes - offset, &written, nullptr) || written == 0) {
                ioOk = false;
                lastErr = GetLastError();
                break;
            }
            offset += written;
        }
        if (!ioOk) break;

        copiedBytes += static_cast<int64_t>(readBytes);
        if (onProgress) onProgress(copiedBytes, totalBytes);
    }

    CloseHandle(hSrc);
    CloseHandle(hDst);

    if (cancelled) {
        ege::removeFile(tmpBakPath);
        if (error) *error = "Operation cancelled.";
        return false;
    }
    if (!ioOk) {
        ege::removeFile(tmpBakPath);
        if (error) {
            *error = "Failed to create backup copy: " + bakPath +
                     " (Win32 error " + std::to_string(lastErr) + ")";
        }
        return false;
    }
    if (!MoveFileExW(wTmp.c_str(), wBak.c_str(), MOVEFILE_WRITE_THROUGH)) {
        const DWORD moveErr = GetLastError();
        if (ege::fileExists(bakPath)) {
            ege::removeFile(tmpBakPath);
            return true;
        }
        ege::removeFile(tmpBakPath);
        if (error) {
            *error = "Failed to finalize backup copy: " + bakPath +
                     " (Win32 error " + std::to_string(moveErr) + ")";
        }
        return false;
    }
    if (onProgress) onProgress(totalBytes > 0 ? totalBytes : copiedBytes, totalBytes);
    return true;
#else
    const int srcFd = ::open(sourcePath.c_str(), O_RDONLY);
    if (srcFd < 0) {
        if (error) *error = "Failed to open source for backup: " + std::string(std::strerror(errno));
        return false;
    }
    const int dstFd = ::open(tmpBakPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (dstFd < 0) {
        ::close(srcFd);
        if (error) *error = "Failed to create backup copy: " + std::string(std::strerror(errno));
        return false;
    }

    bool cancelled = false;
    bool ioOk = true;
    int errNo = 0;
    for (;;) {
        if (cancelFlag && cancelFlag->load()) {
            cancelled = true;
            break;
        }
        const ssize_t n = ::read(srcFd, buffer.data(), buffer.size());
        if (n < 0) {
            if (errno == EINTR) continue;
            ioOk = false;
            errNo = errno;
            break;
        }
        if (n == 0) break;

        ssize_t offset = 0;
        while (offset < n) {
            const ssize_t w = ::write(dstFd, buffer.data() + offset, static_cast<size_t>(n - offset));
            if (w < 0) {
                if (errno == EINTR) continue;
                ioOk = false;
                errNo = errno;
                break;
            }
            offset += w;
        }
        if (!ioOk) break;

        copiedBytes += static_cast<int64_t>(n);
        if (onProgress) onProgress(copiedBytes, totalBytes);
    }

    ::close(srcFd);
    ::close(dstFd);

    if (cancelled) {
        ege::removeFile(tmpBakPath);
        if (error) *error = "Operation cancelled.";
        return false;
    }
    if (!ioOk) {
        ege::removeFile(tmpBakPath);
        if (error) *error = "Failed to create backup copy: " + std::string(std::strerror(errNo));
        return false;
    }
    if (::rename(tmpBakPath.c_str(), bakPath.c_str()) != 0) {
        ege::removeFile(tmpBakPath);
        if (error) *error = "Failed to finalize backup copy: " + std::string(std::strerror(errno));
        return false;
    }
    if (onProgress) onProgress(totalBytes > 0 ? totalBytes : copiedBytes, totalBytes);
    return true;
#endif
}
