#include <catch2/catch_all.hpp>

#include "common/DateTime.h"
#include "common/PlatformPaths.h"
#include "common/Subprocess.h"
#include "common/Utf8.h"
#include "imaging/ImageBuffer.h"
#include "imaging/ThumbnailProvider.h"
#include "imaging/WatermarkRenderer.h"
#include "test_helpers.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

TEST_CASE("ImageBuffer orientation, scaling, and JPEG round-trip", "[imaging]") {
    ege::ImageBuffer img = ege::ImageBuffer::create(120, 60, 40, 80, 160, 255);
    REQUIRE(img.isValid());

    const auto rot90 = img.oriented(6);
    CHECK(rot90.width == 60);
    CHECK(rot90.height == 120);

    const auto scaled = img.scaledToFit(60, 60);
    CHECK(scaled.width == 60);
    CHECK(scaled.height == 30);

    ege_test::TempDir tmp;
    const std::string jpg = tmp.filePath("roundtrip.jpg");
    REQUIRE(img.saveJpeg(jpg, 95));

    const auto thumb = ThumbnailProvider::thumbnailFor(jpg, 64, 64);
    REQUIRE(thumb.ok());
    CHECK(thumb.source == ThumbnailProvider::Source::Decoded);
    CHECK(thumb.image.width == 64);
    CHECK(thumb.image.height == 32);
}

TEST_CASE("WatermarkRenderer formats tokens and burns antialiased FreeType text onto JPEG", "[imaging]") {
    const ege::DateTime dt(ege::Date(2026, 11, 21), ege::Time(14, 30, 5));
    const std::string txt = WatermarkRenderer::formatText(
        "{date} | {caption} | {copyright} | {camera}",
        dt, "Sunset", "HPS", "EOS R5");
    CHECK(txt == "2026-11-21 | Sunset | HPS | EOS R5");

    ege::ImageBuffer blank = ege::ImageBuffer::create(400, 300, 20, 30, 40, 255);
    WatermarkRenderer::Options opts;
    opts.enabled = true;
    opts.sizePercent = 8;
    opts.opacity = 1.0;
    opts.position = WatermarkRenderer::Center;
    opts.dropShadow = true;

    REQUIRE(WatermarkRenderer::render(blank, opts, "EXIF 2026"));

    // Count bright watermark pixels near center (must be > 100 painted glyph pixels!)
    int brightPixels = 0;
    for (int y = 90; y < 210; ++y) {
        for (int x = 50; x < 350; ++x) {
            const size_t off = (static_cast<size_t>(y) * blank.width + x) * 4u;
            if (blank.rgba[off + 0] > 180 && blank.rgba[off + 1] > 180 && blank.rgba[off + 2] > 180) {
                ++brightPixels;
            }
        }
    }
    CHECK(brightPixels > 100);

    ege_test::TempDir tmp;
    const std::string src = tmp.filePath("src.jpg");
    const std::string dst = tmp.filePath("out/watermarked.jpg");
    REQUIRE(ege_test::writeBlankJpeg(src, 320, 240));
    REQUIRE(WatermarkRenderer::applyToFile(src, dst, opts, "2026-11-21", 95));
    CHECK(ege::fileExists(dst));
}

#if defined(__linux__)
namespace {

struct ScopedEnvVar {
    std::string name;
    std::string oldVal;
    bool hadOld = false;

    ScopedEnvVar(std::string n, const std::string& val) : name(std::move(n)) {
        if (const char* cur = std::getenv(name.c_str())) {
            hadOld = true;
            oldVal = cur;
        }
        ::setenv(name.c_str(), val.c_str(), 1);
    }
    ~ScopedEnvVar() {
        if (hadOld) {
            ::setenv(name.c_str(), oldVal.c_str(), 1);
        } else {
            ::unsetenv(name.c_str());
        }
    }
    ScopedEnvVar(const ScopedEnvVar&) = delete;
    ScopedEnvVar& operator=(const ScopedEnvVar&) = delete;
};

std::string computeMd5ViaSystem(std::string_view data) {
    const std::string md5Exe = ege::findExecutableInPath("md5sum");
    if (md5Exe.empty()) return {};
    ege::Subprocess proc;
    if (!proc.start(md5Exe, {})) return {};
    proc.writeStdin(data);
    proc.closeStdin();
    std::string out, err;
    while (proc.isRunning()) {
        proc.waitForActivity(50, out, err);
    }
    proc.readAvailable(out, err);
    if (!proc.exitedNormally() || proc.exitCode() != 0 || out.size() < 32) return {};
    return out.substr(0, 32);
}

std::string encodeFileUri(std::string_view absPath) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string uri = "file://";
    for (unsigned char c : absPath) {
        const bool unreserved =
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '.' ||
            c == '_' || c == '~' || c == '/';
        if (unreserved) {
            uri.push_back(static_cast<char>(c));
        } else {
            uri.push_back('%');
            uri.push_back(kHex[(c >> 4) & 0x0Fu]);
            uri.push_back(kHex[c & 0x0Fu]);
        }
    }
    return uri;
}

}  // namespace

TEST_CASE("Linux FreeDesktop thumbnail cache hit and stale mtime invalidation", "[imaging]") {
    const std::string md5Exe = ege::findExecutableInPath("md5sum");
    if (md5Exe.empty()) SKIP("md5sum not available");

    ege_test::TempDir tmp;
    const std::string cacheRoot = tmp.filePath("xdg_cache");
    ScopedEnvVar xdgEnv("XDG_CACHE_HOME", cacheRoot);

    const std::string mediaPath = tmp.filePath("photo_ação.heic");
    {
        std::ofstream f(ege::pathFromUtf8(mediaPath), std::ios::binary);
        f << "dummy-heic";
    }

    const std::string uri = encodeFileUri(ege::absolutePath(mediaPath));
    const std::string hash = computeMd5ViaSystem(uri);
    REQUIRE(hash.size() == 32);

    // Valid 1x1 red RGBA PNG
    static constexpr uint8_t kTinyPng[] = {
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
        0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
        0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00,
        0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0xf0,
        0x1f, 0x00, 0x05, 0x00, 0x01, 0xff, 0x89, 0x99, 0x3d, 0x1d, 0x00, 0x00,
        0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
    };
    const std::string thumbPath = ege::joinPath(
        ege::joinPath(cacheRoot, "thumbnails/large"), hash + ".png");
    ege::createDirectories(ege::parentDirOf(thumbPath));
    {
        std::ofstream out(ege::pathFromUtf8(thumbPath), std::ios::binary);
        out.write(reinterpret_cast<const char*>(kTinyPng), sizeof(kTinyPng));
    }

    // Ensure cache mtime >= source mtime
    const auto now = std::filesystem::file_time_type::clock::now();
    std::filesystem::last_write_time(ege::pathFromUtf8(mediaPath), now - std::chrono::seconds(30));
    std::filesystem::last_write_time(ege::pathFromUtf8(thumbPath), now);

    const auto hit = ThumbnailProvider::thumbnailFor(mediaPath, 256, 256);
    REQUIRE(hit.ok());
    CHECK(hit.source == ThumbnailProvider::Source::Shell);
    CHECK(hit.image.width == 1);
    CHECK(hit.image.height == 1);

    // Advance source mtime beyond cache mtime -> stale cache must be ignored
    std::filesystem::last_write_time(ege::pathFromUtf8(mediaPath), now + std::chrono::seconds(60));
    const auto stale = ThumbnailProvider::thumbnailFor(mediaPath, 256, 256);
    CHECK_FALSE(stale.ok());
}

TEST_CASE("Linux video thumbnail extraction and graceful failure on corrupt/audio files", "[imaging]") {
    ege_test::TempDir tmp;
    const std::string cacheRoot = tmp.filePath("xdg_cache_empty");
    ScopedEnvVar xdgEnv("XDG_CACHE_HOME", cacheRoot);

    // Corrupt MP4 and audio-only M4A should fail gracefully without crashing
    const std::string corruptMp4 = tmp.filePath("corrupt.mp4");
    const std::string audioM4a = tmp.filePath("track.m4a");
    {
        std::ofstream f1(ege::pathFromUtf8(corruptMp4), std::ios::binary);
        f1 << "not-a-valid-mp4";
        std::ofstream f2(ege::pathFromUtf8(audioM4a), std::ios::binary);
        f2 << "not-a-video";
    }
    CHECK_FALSE(ThumbnailProvider::thumbnailFor(corruptMp4, 256, 256).ok());
    CHECK_FALSE(ThumbnailProvider::thumbnailFor(audioM4a, 256, 256).ok());

    const std::string gst = ege::findExecutableInPath("gst-launch-1.0");
    const std::string ffmpeg = ege::findExecutableInPath("ffmpeg");
    if (gst.empty() && ffmpeg.empty()) {
        SKIP("No Linux video decoder/generator (gst-launch-1.0 or ffmpeg) in PATH");
    }

    REQUIRE(ThumbnailProvider::platformThumbnailsAvailable());

    const std::string sampleMp4 = tmp.filePath("vídeo_ação.mp4");
    bool created = false;
    if (!gst.empty()) {
        ege::Subprocess proc;
        if (proc.start(gst, {
                "-q", "videotestsrc", "num-buffers=10",
                "!", "video/x-raw,width=160,height=120",
                "!", "videoconvert",
                "!", "openh264enc",
                "!", "h264parse",
                "!", "mp4mux",
                "!", "filesink", "location=" + sampleMp4})) {
            proc.closeStdin();
            proc.waitForFinished(8000);
            created = proc.exitedNormally() && proc.exitCode() == 0 && ege::fileExists(sampleMp4);
        }
    }
    if (!created && !ffmpeg.empty()) {
        ege::Subprocess proc;
        if (proc.start(ffmpeg, {
                "-y", "-v", "error", "-f", "lavfi", "-i", "testsrc=duration=0.4:size=160x120:rate=25",
                sampleMp4})) {
            proc.closeStdin();
            proc.waitForFinished(8000);
            created = proc.exitedNormally() && proc.exitCode() == 0 && ege::fileExists(sampleMp4);
        }
    }
    if (!created) SKIP("Could not synthesize sample MP4 in test environment");

    const auto thumb = ThumbnailProvider::thumbnailFor(sampleMp4, 128, 128);
    REQUIRE(thumb.ok());
    CHECK(thumb.source == ThumbnailProvider::Source::Decoded);
    CHECK(thumb.image.width == 128);
    CHECK(thumb.image.height == 96);
}
#endif
