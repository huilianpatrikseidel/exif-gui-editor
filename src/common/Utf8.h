#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "common/CommonExport.h"

namespace ege {

// --- UTF-8 / Wide / Filesystem Path Conversions -----------------------------

#if defined(_WIN32)
EGECOMMON_EXPORT std::wstring toWide(std::string_view utf8);
EGECOMMON_EXPORT std::string fromWide(std::wstring_view wide);
#endif

/// Converts a UTF-8 path string to std::filesystem::path cleanly on all OSes
/// (including Windows non-ASCII paths and long paths).
EGECOMMON_EXPORT std::filesystem::path pathFromUtf8(std::string_view utf8);

/// Converts std::filesystem::path back to UTF-8 string using forward slashes
/// (or native slashes if native == true).
EGECOMMON_EXPORT std::string pathToUtf8(const std::filesystem::path& path, bool native = false);

EGECOMMON_EXPORT std::string toNativeSeparators(std::string_view path);
EGECOMMON_EXPORT std::string fromNativeSeparators(std::string_view path);
EGECOMMON_EXPORT std::string cleanPath(std::string_view path);
EGECOMMON_EXPORT std::string absolutePath(std::string_view path);

EGECOMMON_EXPORT std::string fileNameOf(std::string_view path);
EGECOMMON_EXPORT std::string completeBaseNameOf(std::string_view path);
EGECOMMON_EXPORT std::string extensionLowerOf(std::string_view path);
EGECOMMON_EXPORT std::string parentDirOf(std::string_view path);
EGECOMMON_EXPORT std::string joinPath(std::string_view dir, std::string_view child);

EGECOMMON_EXPORT bool fileExists(std::string_view path);
EGECOMMON_EXPORT bool isDirectory(std::string_view path);
EGECOMMON_EXPORT bool isRegularFile(std::string_view path);
EGECOMMON_EXPORT int64_t fileSize(std::string_view path);
/// Queries live written byte count (NTFS EndOfFile via FILE_READ_ATTRIBUTES on Windows)
/// for files being actively appended by external processes such as ExifTool.
EGECOMMON_EXPORT int64_t activeFileWrittenBytes(std::string_view path);
EGECOMMON_EXPORT bool removeFile(std::string_view path);
EGECOMMON_EXPORT bool copyFile(std::string_view src, std::string_view dst, bool overwrite = false);
EGECOMMON_EXPORT bool createDirectories(std::string_view dir);

// --- String Utilities (UTF-8 aware where relevant) --------------------------

EGECOMMON_EXPORT std::string trim(std::string_view s);
EGECOMMON_EXPORT std::string toLowerAscii(std::string_view s);
EGECOMMON_EXPORT std::string toUpperAscii(std::string_view s);
EGECOMMON_EXPORT std::string toLowerUtf8(std::string_view s);

EGECOMMON_EXPORT bool equalsIgnoreCase(std::string_view a, std::string_view b);
EGECOMMON_EXPORT bool startsWithIgnoreCase(std::string_view s, std::string_view prefix);
EGECOMMON_EXPORT bool endsWithIgnoreCase(std::string_view s, std::string_view suffix);
EGECOMMON_EXPORT bool containsIgnoreCase(std::string_view haystack, std::string_view needle);

EGECOMMON_EXPORT std::vector<std::string> split(std::string_view s, char delim, bool skipEmpty = false);
EGECOMMON_EXPORT std::vector<std::string> splitStr(std::string_view s, std::string_view delim, bool skipEmpty = false);
EGECOMMON_EXPORT std::string join(const std::vector<std::string>& parts, std::string_view sep);

EGECOMMON_EXPORT std::string replaceAll(std::string_view input, std::string_view from, std::string_view to);
EGECOMMON_EXPORT std::string replaceAllIgnoreCase(std::string_view input, std::string_view from, std::string_view to);

// --- Number & Size Formatting (Locale-independent '.' for ExifTool/GPX) -----

EGECOMMON_EXPORT std::string formatDouble(double value, int decimals);
EGECOMMON_EXPORT double parseDouble(std::string_view s, bool* ok = nullptr);
EGECOMMON_EXPORT int parseInt(std::string_view s, bool* ok = nullptr);
EGECOMMON_EXPORT int64_t parseInt64(std::string_view s, bool* ok = nullptr);

/// Formats bytes using IEC units (B, KiB, MiB, GiB, TiB), matching QLocale::DataSizeIecFormat.
EGECOMMON_EXPORT std::string formatDataSize(int64_t bytes, int precision = 1);

/// Replaces %1, %2, %3, ... placeholders in a template string (Qt .arg() style).
EGECOMMON_EXPORT std::string formatArgs(std::string_view tmpl, std::initializer_list<std::string_view> args);

/// Replaces %1 with a1 (convenience overload).
inline std::string arg1(std::string_view tmpl, std::string_view a1) {
    return formatArgs(tmpl, {a1});
}
inline std::string arg2(std::string_view tmpl, std::string_view a1, std::string_view a2) {
    return formatArgs(tmpl, {a1, a2});
}
inline std::string arg3(std::string_view tmpl, std::string_view a1, std::string_view a2, std::string_view a3) {
    return formatArgs(tmpl, {a1, a2, a3});
}

/// Decodes a local file:// URL into a UTF-8 local path, or returns the input unchanged.
EGECOMMON_EXPORT std::string localPathFromUrlOrPath(std::string_view input);

}  // namespace ege
