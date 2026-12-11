#include "core/MediaFile.h"

#include "common/Utf8.h"

#include <unordered_set>

namespace {

const std::vector<std::string>& photos() {
    static const std::vector<std::string> list = {
        "jpg", "jpeg", "jpe", "tif", "tiff", "png", "heic", "heif", "avif", "webp",
        "dng", "cr2", "cr3", "nef", "nrw", "arw", "srf", "sr2", "orf", "ori",
        "rw2", "raf", "srw", "pef", "erf", "3fr", "iiq", "mrw",
    };
    return list;
}

const std::vector<std::string>& videos() {
    static const std::vector<std::string> list = {
        "mp4", "mov", "m4v", "3gp", "3g2", "m4a", "qt"
    };
    return list;
}

const std::vector<std::string>& readOnly() {
    static const std::vector<std::string> list = {
        "mkv", "webm", "avi", "wmv", "asf", "flv", "mts", "m2ts", "mpg", "mpeg",
        "vob", "rm", "ogv", "divx",
    };
    return list;
}

std::unordered_set<std::string> toSet(const std::vector<std::string>& list) {
    return std::unordered_set<std::string>(list.begin(), list.end());
}

}  // namespace

std::string MediaFile::fileName() const {
    return ege::fileNameOf(path);
}

MediaFile::Kind MediaFile::kindForPath(const std::string& path) {
    const std::string suffix = ege::extensionLowerOf(path);
    if (suffix.empty()) return Kind::Unknown;

    static const auto photoSet = toSet(photos());
    static const auto videoSet = toSet(videos());
    static const auto readOnlySet = toSet(readOnly());

    if (photoSet.contains(suffix)) return Kind::Photo;
    if (videoSet.contains(suffix)) return Kind::Video;
    if (readOnlySet.contains(suffix)) return Kind::ReadOnly;
    return Kind::Unknown;
}

std::vector<std::string> MediaFile::photoExtensions() { return photos(); }
std::vector<std::string> MediaFile::videoExtensions() { return videos(); }
std::vector<std::string> MediaFile::readOnlyExtensions() { return readOnly(); }

std::vector<std::string> MediaFile::allExtensions() {
    std::vector<std::string> all = photos();
    const auto& v = videos();
    const auto& r = readOnly();
    all.insert(all.end(), v.begin(), v.end());
    all.insert(all.end(), r.begin(), r.end());
    return all;
}
