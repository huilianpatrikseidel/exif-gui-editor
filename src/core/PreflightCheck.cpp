#include "core/PreflightCheck.h"

#include "common/I18n.h"
#include "common/Utf8.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace {

constexpr int64_t kFourGigabytes = 4LL * 1024 * 1024 * 1024;
constexpr int64_t kMaxMoovBytes = 128LL * 1024 * 1024;

constexpr uint32_t fourCC(const char (&code)[5]) noexcept {
    return (static_cast<uint32_t>(static_cast<uint8_t>(code[0])) << 24) |
           (static_cast<uint32_t>(static_cast<uint8_t>(code[1])) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(code[2])) << 8) |
           static_cast<uint32_t>(static_cast<uint8_t>(code[3]));
}

uint32_t readBE32(const uint8_t* p) noexcept {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

uint64_t readBE64(const uint8_t* p) noexcept {
    return (static_cast<uint64_t>(readBE32(p)) << 32) |
           static_cast<uint64_t>(readBE32(p + 4));
}

struct AtomHeader {
    uint32_t type = 0;
    int64_t payloadSize = 0;
    int headerBytes = 8;
    bool valid = false;
    bool extendsToEnd = false;
};

AtomHeader readHeader(std::ifstream& device, int64_t bytesLeft) {
    AtomHeader header;
    if (bytesLeft < 8) return header;

    uint8_t buffer[16] = {};
    device.read(reinterpret_cast<char*>(buffer), 8);
    if (device.gcount() != 8) return header;

    const uint32_t size32 = readBE32(buffer);
    header.type = readBE32(buffer + 4);

    if (size32 == 1) {
        device.read(reinterpret_cast<char*>(buffer + 8), 8);
        if (device.gcount() != 8) return header;
        const uint64_t size64 = readBE64(buffer + 8);
        if (size64 < 16) return header;
        header.headerBytes = 16;
        header.payloadSize = static_cast<int64_t>(size64) - 16;
    } else if (size32 == 0) {
        header.extendsToEnd = true;
        header.payloadSize = bytesLeft - 8;
    } else if (size32 < 8) {
        return header;
    } else {
        header.payloadSize = static_cast<int64_t>(size32) - 8;
    }

    header.valid = header.payloadSize >= 0 &&
                   header.payloadSize <= bytesLeft - header.headerBytes;
    return header;
}

bool containsAtom(const uint8_t* data, int64_t size,
                  const std::vector<uint32_t>& wanted, int depth = 0) {
    if (depth > 8) return false;

    int64_t offset = 0;
    while (offset + 8 <= size) {
        const uint8_t* at = data + offset;
        const uint32_t size32 = readBE32(at);
        const uint32_t type = readBE32(at + 4);

        int64_t headerBytes = 8;
        int64_t total = size32;
        if (size32 == 1) {
            if (offset + 16 > size) return false;
            total = static_cast<int64_t>(readBE64(at + 8));
            headerBytes = 16;
        } else if (size32 == 0) {
            total = size - offset;
        }
        if (total < headerBytes || offset + total > size) return false;

        if (std::find(wanted.begin(), wanted.end(), type) != wanted.end()) return true;

        static constexpr uint32_t kContainers[] = {
            fourCC("trak"), fourCC("mdia"), fourCC("minf"), fourCC("stbl"),
            fourCC("moov"), fourCC("udta"), fourCC("edts"), fourCC("dinf"),
        };
        if (std::find(std::begin(kContainers), std::end(kContainers), type) != std::end(kContainers)) {
            if (containsAtom(at + headerBytes, total - headerBytes, wanted, depth + 1)) {
                return true;
            }
        }
        offset += total;
    }
    return false;
}

PreflightCheck::Result inspectQuickTime(const MediaFile& file) {
    PreflightCheck::Result result;

    std::ifstream device(ege::pathFromUtf8(file.path), std::ios::binary);
    if (!device.is_open()) return result;

    const int64_t fileSize = ege::fileSize(file.path);
    int64_t offset = 0;
    std::vector<uint8_t> moov;

    while (offset < fileSize) {
        device.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
        if (!device.good()) break;

        const AtomHeader header = readHeader(device, fileSize - offset);
        if (!header.valid) break;

        if (header.type == fourCC("moof") || header.type == fourCC("mfra") ||
            header.type == fourCC("sidx") || header.type == fourCC("saio")) {
            result.verdict = PreflightCheck::Verdict::FragmentedContainer;
            result.explanation = PreflightCheck::describe(result.verdict);
            return result;
        }

        if (header.type == fourCC("moov") && header.payloadSize <= kMaxMoovBytes) {
            moov.resize(static_cast<size_t>(header.payloadSize));
            device.read(reinterpret_cast<char*>(moov.data()),
                        static_cast<std::streamsize>(header.payloadSize));
            moov.resize(static_cast<size_t>(device.gcount()));
        }

        if (header.extendsToEnd) break;
        offset += header.headerBytes + header.payloadSize;
    }

    if (fileSize > kFourGigabytes && !moov.empty()) {
        const bool hasStco = containsAtom(moov.data(), static_cast<int64_t>(moov.size()), {fourCC("stco")});
        const bool hasCo64 = containsAtom(moov.data(), static_cast<int64_t>(moov.size()), {fourCC("co64")});
        if (hasStco && !hasCo64) {
            result.verdict = PreflightCheck::Verdict::OffsetPromotionNeeded;
            result.explanation = PreflightCheck::describe(result.verdict);
        }
    }

    return result;
}

}  // namespace

std::string PreflightCheck::describe(Verdict verdict) {
    switch (verdict) {
        case Verdict::Ok:
            return {};
        case Verdict::Missing:
            return ege::tr("PreflightCheck", "file no longer exists");
        case Verdict::UnsupportedFormat:
            return ege::tr("PreflightCheck", "ExifTool cannot write this format");
        case Verdict::FragmentedContainer:
            return ege::tr("PreflightCheck", "fragmented MP4 — cannot be rewritten");
        case Verdict::OffsetPromotionNeeded:
            return ege::tr("PreflightCheck", "over 4 GB with 32-bit offsets — remux required");
    }
    return {};
}

PreflightCheck::Result PreflightCheck::inspect(const MediaFile& file) {
    Result result;

    if (!ege::fileExists(file.path)) {
        result.verdict = Verdict::Missing;
        result.explanation = describe(result.verdict);
        return result;
    }
    if (!file.isWritable()) {
        result.verdict = Verdict::UnsupportedFormat;
        result.explanation = describe(result.verdict);
        return result;
    }
    if (file.kind != MediaFile::Kind::Video) return result;

    return inspectQuickTime(file);
}

PreflightCheck::SpaceCheck PreflightCheck::checkSpace(
    const std::vector<MediaFile>& files,
    const std::string& destinationDirectory,
    bool includeBackups) {
    SpaceCheck check;
    if (files.empty()) return check;

    const bool inPlace = destinationDirectory.empty();

    int64_t largest = 0;
    int64_t total = 0;
    int64_t backupTotal = 0;
    for (const MediaFile& file : files) {
        largest = std::max(largest, file.sizeBytes);
        total += file.sizeBytes;
        if (includeBackups && inPlace && !ege::fileExists(file.path + ".bak")) {
            backupTotal += file.sizeBytes;
        }
    }
    check.required = inPlace ? (backupTotal + largest) : total;

    const std::string volume =
        inPlace ? ege::parentDirOf(files.front().path) : destinationDirectory;

    std::error_code ec;
    const auto sp = std::filesystem::space(ege::pathFromUtf8(volume), ec);
    if (ec) return check;

    check.available = static_cast<int64_t>(sp.available);
    if (check.available >= check.required) return check;

    const auto root = ege::pathFromUtf8(volume).root_path();
    const std::string rootStr = root.empty() ? volume : ege::pathToUtf8(root, true);

    check.ok = false;
    check.explanation = ege::arg3(
        ege::tr("PreflightCheck",
                "Not enough free space on %1: %2 needed, %3 available."),
        rootStr,
        ege::formatDataSize(check.required),
        ege::formatDataSize(check.available));
    return check;
}
