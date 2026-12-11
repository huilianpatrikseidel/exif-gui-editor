#include "core/FileScanner.h"

#include "common/Utf8.h"

#include <algorithm>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

namespace {

bool isCancelled(const std::atomic_bool* flag) {
    return flag && flag->load();
}

void consider(const std::string& absolute, int64_t sizeBytes,
              const FileScanner::Options& options,
              std::unordered_set<std::string>& seen,
              std::vector<MediaFile>& out) {
    const MediaFile::Kind kind = MediaFile::kindForPath(absolute);
    if (kind == MediaFile::Kind::Unknown) return;
    if (kind == MediaFile::Kind::ReadOnly && !options.includeReadOnly) return;

    if (!seen.insert(absolute).second) return;

    MediaFile file;
    file.path = absolute;
    file.sizeBytes = sizeBytes;
    file.kind = kind;
    out.push_back(std::move(file));
}

}  // namespace

std::vector<MediaFile> FileScanner::scan(const std::vector<std::string>& paths,
                                         const Options& options,
                                         const std::atomic_bool* cancelled) {
    namespace fs = std::filesystem;
    std::vector<MediaFile> results;
    std::unordered_set<std::string> seen;
    std::unordered_set<std::string> xmpFiles;
    std::unordered_map<std::string, std::string> xmpByLower;

    auto recordFile = [&](const fs::path& p, int64_t sz) {
        const std::string abs = ege::cleanPath(ege::pathToUtf8(p, false));
        if (ege::extensionLowerOf(abs) == "xmp") {
            xmpFiles.insert(abs);
            xmpByLower.emplace(ege::toLowerUtf8(abs), abs);
        } else {
            consider(abs, sz, options, seen, results);
        }
    };

    for (const std::string& rawPath : paths) {
        if (isCancelled(cancelled)) break;

        std::error_code ec;
        const fs::path p = fs::absolute(ege::pathFromUtf8(rawPath), ec);
        if (ec || !fs::exists(p, ec)) continue;

        if (fs::is_regular_file(p, ec)) {
            const auto sz = fs::file_size(p, ec);
            recordFile(p, ec ? 0 : static_cast<int64_t>(sz));
            continue;
        }
        if (!fs::is_directory(p, ec)) continue;

        auto dirOpts = fs::directory_options::skip_permission_denied;
        if (options.followSymlinks) {
            dirOpts |= fs::directory_options::follow_directory_symlink;
        }

        if (options.recursive) {
            fs::recursive_directory_iterator it(p, dirOpts, ec), end;
            for (; !ec && it != end; it.increment(ec)) {
                if (isCancelled(cancelled)) return results;
                std::error_code entryEc;
                if (!it->is_regular_file(entryEc) || entryEc) continue;
                const auto sz = it->file_size(entryEc);
                recordFile(it->path(), entryEc ? 0 : static_cast<int64_t>(sz));
            }
        } else {
            fs::directory_iterator it(p, dirOpts, ec), end;
            for (; !ec && it != end; it.increment(ec)) {
                if (isCancelled(cancelled)) return results;
                std::error_code entryEc;
                if (!it->is_regular_file(entryEc) || entryEc) continue;
                const auto sz = it->file_size(entryEc);
                recordFile(it->path(), entryEc ? 0 : static_cast<int64_t>(sz));
            }
        }
    }

    // O(1) in-memory sidecar discovery: compound (<path>.xmp) beats classic (<base>.xmp).
    auto findXmp = [&](const std::string& candidate) -> std::string {
        if (xmpFiles.contains(candidate)) return candidate;
        const auto it = xmpByLower.find(ege::toLowerUtf8(candidate));
        if (it != xmpByLower.end()) return it->second;
        return {};
    };

    for (MediaFile& file : results) {
        const std::string compound = file.path + ".xmp";
        const std::string classic = ege::joinPath(
            ege::parentDirOf(file.path),
            ege::completeBaseNameOf(file.path) + ".xmp");

        const std::string matchedCompound = findXmp(compound);
        if (!matchedCompound.empty()) {
            file.sidecarPath = matchedCompound;
            file.hasSidecar = true;
        } else {
            const std::string matchedClassic = findXmp(classic);
            if (!matchedClassic.empty()) {
                file.sidecarPath = matchedClassic;
                file.hasSidecar = true;
            }
        }
    }

    std::sort(results.begin(), results.end(),
              [](const MediaFile& a, const MediaFile& b) { return a.path < b.path; });
    return results;
}
