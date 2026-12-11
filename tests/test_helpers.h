#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "exiftool/ExifToolLocator.h"
#include "imaging/ImageBuffer.h"

namespace ege_test {

struct TempDir {
    std::string path;

    TempDir() {
        static std::atomic<uint64_t> s_counter{0};
        const uint64_t id = ++s_counter;
        const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
        path = ege::joinPath(
            ege::tempDir(),
            "ege_test_" + std::to_string(now) + "_" + std::to_string(id));
        ege::createDirectories(path);
    }

    ~TempDir() {
        std::error_code ec;
        std::filesystem::remove_all(ege::pathFromUtf8(path), ec);
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    [[nodiscard]] std::string filePath(std::string_view rel) const {
        return ege::joinPath(path, rel);
    }
};

inline std::string exifToolForTests() {
#ifdef EGE_VENDORED_EXIFTOOL
    const std::string vendored = EGE_VENDORED_EXIFTOOL;
    if (ege::fileExists(vendored)) return vendored;
#endif
    const ExifToolLocator::Result located = ExifToolLocator::locate();
    return located.ok() ? located.executable : std::string{};
}

inline void appendBE32(std::string& out, uint32_t v) {
    out.push_back(static_cast<char>((v >> 24) & 0xFF));
    out.push_back(static_cast<char>((v >> 16) & 0xFF));
    out.push_back(static_cast<char>((v >> 8) & 0xFF));
    out.push_back(static_cast<char>(v & 0xFF));
}

inline void appendBE16(std::string& out, uint16_t v) {
    out.push_back(static_cast<char>((v >> 8) & 0xFF));
    out.push_back(static_cast<char>(v & 0xFF));
}

inline std::string mp4Atom(const char type[4], const std::string& payload) {
    std::string res;
    res.reserve(8 + payload.size());
    appendBE32(res, static_cast<uint32_t>(8 + payload.size()));
    res.append(type, 4);
    res.append(payload);
    return res;
}

inline bool writeFileBytes(const std::string& path, std::string_view data) {
    const std::string parent = ege::parentDirOf(path);
    if (!parent.empty()) ege::createDirectories(parent);
    std::ofstream out(ege::pathFromUtf8(path), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    return out.good();
}

inline std::string readFileBytes(const std::string& path) {
    std::ifstream in(ege::pathFromUtf8(path), std::ios::binary);
    if (!in.is_open()) return {};
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// Structurally valid MP4 (ftyp + moov/mvhd) for real ExifTool QuickTime tests
inline bool writeMinimalMp4(const std::string& path) {
    std::string ftyp;
    ftyp.append("isom", 4);
    appendBE32(ftyp, 0x00000200u);
    ftyp.append("isomiso2mp41", 12);

    std::string mvhd;
    appendBE32(mvhd, 0);            // version + flags
    appendBE32(mvhd, 3800000000u);  // creation time
    appendBE32(mvhd, 3800000000u);  // modification time
    appendBE32(mvhd, 1000);         // timescale
    appendBE32(mvhd, 5000);         // duration
    appendBE32(mvhd, 0x00010000u);  // rate 1.0
    appendBE16(mvhd, 0x0100u);      // volume 1.0
    appendBE16(mvhd, 0);            // reserved
    appendBE32(mvhd, 0);
    appendBE32(mvhd, 0);
    const uint32_t matrix[9] = {0x00010000u, 0, 0, 0, 0x00010000u, 0, 0, 0, 0x40000000u};
    for (uint32_t v : matrix) appendBE32(mvhd, v);
    for (int i = 0; i < 6; ++i) appendBE32(mvhd, 0);
    appendBE32(mvhd, 2);            // next track id

    const std::string bytes = mp4Atom("ftyp", ftyp) + mp4Atom("moov", mp4Atom("mvhd", mvhd));
    return writeFileBytes(path, bytes);
}

inline bool writeBlankJpeg(const std::string& path, int w = 64, int h = 48) {
    ege::ImageBuffer img = ege::ImageBuffer::create(w, h, 24, 110, 128, 255);
    return img.saveJpeg(path, 92);
}

inline std::string gpxFixture(const std::vector<std::string>& points) {
    std::string doc = "<?xml version='1.0'?>"
                      "<gpx version='1.1' xmlns='http://www.topografix.com/GPX/1/1'>"
                      "<trk><trkseg>";
    for (const auto& p : points) doc += p;
    doc += "</trkseg></trk></gpx>";
    return doc;
}

}  // namespace ege_test
