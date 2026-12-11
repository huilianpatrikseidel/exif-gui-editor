#include <catch2/catch_all.hpp>

#include "common/DateTime.h"
#include "imaging/ImageBuffer.h"
#include "imaging/ThumbnailProvider.h"
#include "imaging/WatermarkRenderer.h"
#include "test_helpers.h"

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
