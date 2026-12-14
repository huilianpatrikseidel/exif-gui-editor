#include "common/Utf8.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#endif

namespace ege {

#if defined(_WIN32)
std::wstring toWide(std::string_view utf8) {
    if (utf8.empty()) return {};
    const int needed = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

std::string fromWide(std::wstring_view wide) {
    if (wide.empty()) return {};
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
        nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
        out.data(), needed, nullptr, nullptr);
    return out;
}
#endif

std::filesystem::path pathFromUtf8(std::string_view utf8) {
#if defined(_WIN32)
    return std::filesystem::path(toWide(utf8));
#else
    return std::filesystem::path(std::string(utf8));
#endif
}

std::string pathToUtf8(const std::filesystem::path& path, bool native) {
#if defined(_WIN32)
    std::string s = fromWide(path.native());
    if (!native) {
        std::replace(s.begin(), s.end(), '\\', '/');
    }
    return s;
#else
    (void)native;
    return path.string();
#endif
}

std::string toNativeSeparators(std::string_view path) {
    std::string out(path);
#if defined(_WIN32)
    std::replace(out.begin(), out.end(), '/', '\\');
#endif
    return out;
}

std::string fromNativeSeparators(std::string_view path) {
    std::string out(path);
    std::replace(out.begin(), out.end(), '\\', '/');
    return out;
}

std::string cleanPath(std::string_view path) {
    if (path.empty()) return {};
    std::string fwd = fromNativeSeparators(path);
    std::error_code ec;
    auto p = pathFromUtf8(fwd).lexically_normal();
    std::string out = pathToUtf8(p, false);
    // Strip trailing slash except root ("/" or "C:/")
    while (out.size() > 1 && out.back() == '/') {
        if (out.size() == 3 && out[1] == ':') break;
        out.pop_back();
    }
    return out;
}

std::string absolutePath(std::string_view path) {
    if (path.empty()) return {};
    std::error_code ec;
    auto p = std::filesystem::absolute(pathFromUtf8(path), ec);
    if (ec) return cleanPath(path);
    return cleanPath(pathToUtf8(p, false));
}

std::string fileNameOf(std::string_view path) {
    if (path.empty()) return {};
    std::string s = fromNativeSeparators(path);
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    const size_t pos = s.find_last_of('/');
    return (pos == std::string::npos) ? s : s.substr(pos + 1);
}

std::string completeBaseNameOf(std::string_view path) {
    const std::string name = fileNameOf(path);
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos || dot == 0) return name;
    return name.substr(0, dot);
}

std::string extensionLowerOf(std::string_view path) {
    const std::string name = fileNameOf(path);
    const size_t dot = name.find_last_of('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= name.size()) return {};
    return toLowerAscii(std::string_view(name).substr(dot + 1));
}

std::string parentDirOf(std::string_view path) {
    if (path.empty()) return {};
    auto p = pathFromUtf8(path).parent_path();
    return pathToUtf8(p, false);
}

std::string joinPath(std::string_view dir, std::string_view child) {
    if (dir.empty()) return std::string(child);
    if (child.empty()) return std::string(dir);
    auto p = pathFromUtf8(dir) / pathFromUtf8(child);
    return pathToUtf8(p, false);
}

bool fileExists(std::string_view path) {
    if (path.empty()) return false;
    std::error_code ec;
    return std::filesystem::exists(pathFromUtf8(path), ec);
}

bool isDirectory(std::string_view path) {
    if (path.empty()) return false;
    std::error_code ec;
    return std::filesystem::is_directory(pathFromUtf8(path), ec);
}

bool isRegularFile(std::string_view path) {
    if (path.empty()) return false;
    std::error_code ec;
    return std::filesystem::is_regular_file(pathFromUtf8(path), ec);
}

int64_t fileSize(std::string_view path) {
    if (path.empty()) return 0;
    std::error_code ec;
    const auto sz = std::filesystem::file_size(pathFromUtf8(path), ec);
    return ec ? 0 : static_cast<int64_t>(sz);
}

int64_t activeFileWrittenBytes(std::string_view path) {
    if (path.empty()) return 0;
#if defined(_WIN32)
    const std::wstring wPath = toWide(toNativeSeparators(path));
    HANDLE h = CreateFileW(
        wPath.c_str(),
        FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        FILE_STANDARD_INFO info{};
        int64_t bytes = 0;
        if (GetFileInformationByHandleEx(h, FileStandardInfo, &info, sizeof(info))) {
            bytes = static_cast<int64_t>(info.EndOfFile.QuadPart);
        } else {
            LARGE_INTEGER sz{};
            if (GetFileSizeEx(h, &sz)) {
                bytes = static_cast<int64_t>(sz.QuadPart);
            }
        }
        CloseHandle(h);
        if (bytes > 0) return bytes;
    }
    return fileSize(path);
#else
    return fileSize(path);
#endif
}

bool removeFile(std::string_view path) {
    if (path.empty()) return false;
    std::error_code ec;
    return std::filesystem::remove(pathFromUtf8(path), ec);
}

bool copyFile(std::string_view src, std::string_view dst, bool overwrite) {
    if (src.empty() || dst.empty()) return false;
    std::error_code ec;
    const auto opts = overwrite
        ? std::filesystem::copy_options::overwrite_existing
        : std::filesystem::copy_options::none;
    return std::filesystem::copy_file(pathFromUtf8(src), pathFromUtf8(dst), opts, ec);
}

bool createDirectories(std::string_view dir) {
    if (dir.empty()) return false;
    std::error_code ec;
    const auto p = pathFromUtf8(dir);
    if (std::filesystem::exists(p, ec)) return std::filesystem::is_directory(p, ec);
    return std::filesystem::create_directories(p, ec);
}

std::string trim(std::string_view s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return std::string(s.substr(start, end - start));
}

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::string toUpperAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return out;
}

std::string toLowerUtf8(std::string_view s) {
#if defined(_WIN32)
    if (s.empty()) return {};
    std::wstring w = toWide(s);
    if (w.empty()) return toLowerAscii(s);
    CharLowerBuffW(w.data(), static_cast<DWORD>(w.size()));
    return fromWide(w);
#else
    return toLowerAscii(s);
#endif
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    if (a.size() == b.size()) {
        bool ascii = true;
        for (size_t i = 0; i < a.size(); ++i) {
            if (static_cast<unsigned char>(a[i]) >= 0x80 || static_cast<unsigned char>(b[i]) >= 0x80) {
                ascii = false;
                break;
            }
        }
        if (ascii) {
            for (size_t i = 0; i < a.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(a[i])) !=
                    std::tolower(static_cast<unsigned char>(b[i]))) {
                    return false;
                }
            }
            return true;
        }
    }
    return toLowerUtf8(a) == toLowerUtf8(b);
}

bool startsWithIgnoreCase(std::string_view s, std::string_view prefix) {
    if (prefix.size() > s.size()) return false;
    return equalsIgnoreCase(s.substr(0, prefix.size()), prefix);
}

bool endsWithIgnoreCase(std::string_view s, std::string_view suffix) {
    if (suffix.size() > s.size()) return false;
    return equalsIgnoreCase(s.substr(s.size() - suffix.size()), suffix);
}

bool containsIgnoreCase(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) return true;
    const std::string h = toLowerUtf8(haystack);
    const std::string n = toLowerUtf8(needle);
    return h.find(n) != std::string::npos;
}

std::vector<std::string> split(std::string_view s, char delim, bool skipEmpty) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        const size_t pos = s.find(delim, start);
        const std::string_view part = (pos == std::string_view::npos)
            ? s.substr(start)
            : s.substr(start, pos - start);
        if (!skipEmpty || !part.empty()) {
            out.emplace_back(part);
        }
        if (pos == std::string_view::npos) break;
        start = pos + 1;
    }
    return out;
}

std::vector<std::string> splitStr(std::string_view s, std::string_view delim, bool skipEmpty) {
    std::vector<std::string> out;
    if (delim.empty()) {
        if (!skipEmpty || !s.empty()) out.emplace_back(s);
        return out;
    }
    size_t start = 0;
    while (start <= s.size()) {
        const size_t pos = s.find(delim, start);
        const std::string_view part = (pos == std::string_view::npos)
            ? s.substr(start)
            : s.substr(start, pos - start);
        if (!skipEmpty || !part.empty()) {
            out.emplace_back(part);
        }
        if (pos == std::string_view::npos) break;
        start = pos + delim.size();
    }
    return out;
}

std::string join(const std::vector<std::string>& parts, std::string_view sep) {
    if (parts.empty()) return {};
    size_t total = sep.size() * (parts.size() - 1);
    for (const auto& p : parts) total += p.size();
    std::string out;
    out.reserve(total);
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out.append(sep);
        out.append(parts[i]);
    }
    return out;
}

std::string replaceAll(std::string_view input, std::string_view from, std::string_view to) {
    if (from.empty()) return std::string(input);
    std::string out;
    out.reserve(input.size());
    size_t pos = 0;
    while (pos < input.size()) {
        const size_t found = input.find(from, pos);
        if (found == std::string_view::npos) {
            out.append(input.substr(pos));
            break;
        }
        out.append(input.substr(pos, found - pos));
        out.append(to);
        pos = found + from.size();
    }
    return out;
}

std::string replaceAllIgnoreCase(std::string_view input, std::string_view from, std::string_view to) {
    if (from.empty()) return std::string(input);
    const std::string lowIn = toLowerAscii(input);
    const std::string lowFrom = toLowerAscii(from);
    std::string out;
    out.reserve(input.size());
    size_t pos = 0;
    while (pos < input.size()) {
        const size_t found = lowIn.find(lowFrom, pos);
        if (found == std::string::npos) {
            out.append(input.substr(pos));
            break;
        }
        out.append(input.substr(pos, found - pos));
        out.append(to);
        pos = found + from.size();
    }
    return out;
}

std::string formatDouble(double value, int decimals) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, value);
    // Guarantee '.' decimal separator even if OS LC_NUMERIC was altered
    for (char* p = buf; *p; ++p) {
        if (*p == ',') *p = '.';
    }
    return std::string(buf);
}

double parseDouble(std::string_view s, bool* ok) {
    const std::string t = trim(s);
    if (t.empty()) {
        if (ok) *ok = false;
        return 0.0;
    }
    char* end = nullptr;
    const double val = std::strtod(t.c_str(), &end);
    const bool valid = (end != t.c_str()) && (*end == '\0') && std::isfinite(val);
    if (ok) *ok = valid;
    return valid ? val : 0.0;
}

int parseInt(std::string_view s, bool* ok) {
    const std::string t = trim(s);
    if (t.empty()) {
        if (ok) *ok = false;
        return 0;
    }
    int val = 0;
    const auto [ptr, ec] = std::from_chars(t.data(), t.data() + t.size(), val);
    const bool valid = (ec == std::errc{}) && (ptr == t.data() + t.size());
    if (ok) *ok = valid;
    return valid ? val : 0;
}

int64_t parseInt64(std::string_view s, bool* ok) {
    const std::string t = trim(s);
    if (t.empty()) {
        if (ok) *ok = false;
        return 0;
    }
    int64_t val = 0;
    const auto [ptr, ec] = std::from_chars(t.data(), t.data() + t.size(), val);
    const bool valid = (ec == std::errc{}) && (ptr == t.data() + t.size());
    if (ok) *ok = valid;
    return valid ? val : 0;
}

std::string formatDataSize(int64_t bytes, int precision) {
    static constexpr const char* kUnits[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    if (bytes < 0) bytes = 0;
    if (bytes < 1024) {
        return std::to_string(bytes) + " B";
    }
    double val = static_cast<double>(bytes);
    int unit = 0;
    while (val >= 1024.0 && unit < 4) {
        val /= 1024.0;
        ++unit;
    }
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f %s", precision, val, kUnits[unit]);
    return std::string(buf);
}

std::string formatArgs(std::string_view tmpl, std::initializer_list<std::string_view> args) {
    std::vector<std::string_view> list(args);
    std::string out;
    out.reserve(tmpl.size() + 32);
    for (size_t i = 0; i < tmpl.size(); ++i) {
        if (tmpl[i] == '%' && i + 1 < tmpl.size() && tmpl[i + 1] >= '1' && tmpl[i + 1] <= '9') {
            const size_t idx = static_cast<size_t>(tmpl[i + 1] - '1');
            if (idx < list.size()) {
                out.append(list[idx]);
                ++i;
                continue;
            }
        }
        out.push_back(tmpl[i]);
    }
    return out;
}

std::string localPathFromUrlOrPath(std::string_view input) {
    if (!startsWithIgnoreCase(input, "file:")) return std::string(input);
    std::string_view rest = input.substr(5);
    while (rest.starts_with("//")) rest.remove_prefix(2);
    // On Windows file:///C:/foo -> strip leading '/' before drive letter
#if defined(_WIN32)
    if (rest.size() >= 3 && rest[0] == '/' && std::isalpha(static_cast<unsigned char>(rest[1])) && rest[2] == ':') {
        rest.remove_prefix(1);
    }
#endif
    // Percent-decode UTF-8 bytes
    std::string out;
    out.reserve(rest.size());
    for (size_t i = 0; i < rest.size(); ++i) {
        if (rest[i] == '%' && i + 2 < rest.size()) {
            auto hexVal = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
                return -1;
            };
            const int hi = hexVal(rest[i + 1]);
            const int lo = hexVal(rest[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(rest[i]);
    }
    return out;
}

}  // namespace ege
