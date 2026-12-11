#include "imaging/WatermarkRenderer.h"

#include "common/Utf8.h"

#include <guik/render/font_manager.hpp>

#include <algorithm>
#include <cmath>
#include <mutex>

namespace {

guik::FontManager& sharedFontManager() {
    static guik::FontManager s_fm;
    static std::once_flag s_once;
    std::call_once(s_once, []() {
        // Initializes seamlessly from guik_core's embedded Jost Bold font!
        s_fm.initialize();
    });
    return s_fm;
}

std::mutex& sharedFontMutex() {
    static std::mutex s_mtx;
    return s_mtx;
}

void blendPixel(uint8_t* dst, uint8_t sr, uint8_t sg, uint8_t sb, float alpha) noexcept {
    if (alpha <= 0.0f) return;
    if (alpha >= 1.0f) {
        dst[0] = sr;
        dst[1] = sg;
        dst[2] = sb;
        dst[3] = 255;
        return;
    }
    const float inv = 1.0f - alpha;
    dst[0] = static_cast<uint8_t>(std::clamp(sr * alpha + dst[0] * inv, 0.0f, 255.0f));
    dst[1] = static_cast<uint8_t>(std::clamp(sg * alpha + dst[1] * inv, 0.0f, 255.0f));
    dst[2] = static_cast<uint8_t>(std::clamp(sb * alpha + dst[2] * inv, 0.0f, 255.0f));
    dst[3] = 255;
}

void blitShapedText(ege::ImageBuffer& img,
                    guik::FontManager& fm,
                    const guik::ShapedRun& run,
                    int rasterPx,
                    float scale,
                    int baseX,
                    int baseY,
                    uint8_t r, uint8_t g, uint8_t b, float opacity) {
    const auto& atlas = fm.atlasPixels();
    constexpr int32_t kAtlasStride = guik::FontManager::kAtlasSize;

    float penX = static_cast<float>(baseX);
    const float penY = static_cast<float>(baseY);

    for (const auto& sg : run.glyphs) {
        const guik::AtlasGlyph* ag = fm.getOrRasterizeGlyph(
            guik::FontFamilyKind::UiSans, 700, rasterPx, sg.glyph_id);
        if (ag && ag->width > 0 && ag->height > 0) {
            const float gx0 = penX + (sg.x_offset + static_cast<float>(ag->bearing_x)) * scale;
            const float gy0 = penY - (sg.y_offset + static_cast<float>(ag->bearing_y)) * scale;
            const int dstW = std::max(1, static_cast<int>(std::round(ag->width * scale)));
            const int dstH = std::max(1, static_cast<int>(std::round(ag->height * scale)));
            const int ix0 = static_cast<int>(std::round(gx0));
            const int iy0 = static_cast<int>(std::round(gy0));

            for (int dy = 0; dy < dstH; ++dy) {
                const int py = iy0 + dy;
                if (py < 0 || py >= img.height) continue;
                const int sy = std::clamp(static_cast<int>(dy / scale), 0, ag->height - 1);
                const size_t atlasRow = static_cast<size_t>(ag->atlas_y + sy) * kAtlasStride;
                for (int dx = 0; dx < dstW; ++dx) {
                    const int px = ix0 + dx;
                    if (px < 0 || px >= img.width) continue;
                    const int sx = std::clamp(static_cast<int>(dx / scale), 0, ag->width - 1);
                    const uint8_t cov = atlas[atlasRow + static_cast<size_t>(ag->atlas_x + sx)];
                    if (cov == 0) continue;
                    const float a = (static_cast<float>(cov) / 255.0f) * opacity;
                    const size_t dstOff = (static_cast<size_t>(py) * img.width + px) * 4u;
                    blendPixel(&img.rgba[dstOff], r, g, b, a);
                }
            }
        }
        penX += sg.x_advance * scale;
    }
}

}  // namespace

bool WatermarkRenderer::isSupported(const std::string& filePath) {
    const std::string ext = ege::extensionLowerOf(filePath);
    return ext == "jpg" || ext == "jpeg";
}

std::string WatermarkRenderer::formatText(const std::string& pattern,
                                          const ege::DateTime& dateTime,
                                          const std::string& caption,
                                          const std::string& copyright,
                                          const std::string& camera) {
    std::string result = pattern;
    const ege::DateTime local = dateTime.toLocalTime();
    const std::string dateStr = local.isValid() ? local.date.toIsoString() : std::string{};
    const std::string timeStr = local.isValid() ? local.time.toIsoString() : std::string{};
    const std::string dtStr = local.isValid() ? (dateStr + " " + timeStr) : std::string{};

    result = ege::replaceAllIgnoreCase(result, "{datetime}", dtStr);
    result = ege::replaceAllIgnoreCase(result, "{date}", dateStr);
    result = ege::replaceAllIgnoreCase(result, "{time}", timeStr);
    result = ege::replaceAllIgnoreCase(result, "{caption}", caption);
    result = ege::replaceAllIgnoreCase(result, "{copyright}", copyright);
    result = ege::replaceAllIgnoreCase(result, "{camera}", camera);

    return ege::trim(result);
}

bool WatermarkRenderer::render(ege::ImageBuffer& image, const Options& options,
                               const std::string& formattedText) {
    if (!image.isValid()) return false;
    const std::string text = ege::trim(formattedText);
    if (text.empty()) return true;

    const int minDim = std::min(image.width, image.height);
    const int percent = std::clamp(options.sizePercent, 1, 15);
    const int pixelSize = std::max(12, (minDim * percent) / 100);

    // Keep glyph rasterization <= 192px so FontManager's 2048px atlas never overflows on 50 MP photos.
    const int rasterPx = std::min(pixelSize, 192);
    const float scale = static_cast<float>(pixelSize) / static_cast<float>(rasterPx);

    std::lock_guard lock(sharedFontMutex());
    guik::FontManager& fm = sharedFontManager();
    if (!fm.isReady()) return false;

    const guik::ShapedRun run = fm.shapeText(text, guik::FontFamilyKind::UiSans,
                                             static_cast<float>(rasterPx), 700);
    const int textWidth = static_cast<int>(std::round(run.total_width * scale));
    const int textAscent = static_cast<int>(std::round(run.ascent * scale));
    const int textDescent = static_cast<int>(std::round(std::abs(run.descent) * scale));
    const int margin = std::max(10, (minDim * 2) / 100);

    int x = 0;
    int y = 0;
    switch (options.position) {
        case BottomRight:
            x = image.width - textWidth - margin;
            y = image.height - margin - textDescent;
            break;
        case BottomLeft:
            x = margin;
            y = image.height - margin - textDescent;
            break;
        case TopRight:
            x = image.width - textWidth - margin;
            y = margin + textAscent;
            break;
        case TopLeft:
            x = margin;
            y = margin + textAscent;
            break;
        case Center:
            x = (image.width - textWidth) / 2;
            y = (image.height + textAscent) / 2;
            break;
    }

    x = std::clamp(x, 0, std::max(0, image.width - textWidth));
    const float opacity = static_cast<float>(std::clamp(options.opacity, 0.0, 1.0));

    if (options.dropShadow) {
        const float shadowAlpha = (180.0f / 255.0f) * opacity;
        const int offset = std::max(1, pixelSize / 16);
        blitShapedText(image, fm, run, rasterPx, scale, x + offset, y + offset, 0, 0, 0, shadowAlpha);
        blitShapedText(image, fm, run, rasterPx, scale, x - offset, y + offset, 0, 0, 0, shadowAlpha);
        blitShapedText(image, fm, run, rasterPx, scale, x + offset, y - offset, 0, 0, 0, shadowAlpha);
        blitShapedText(image, fm, run, rasterPx, scale, x - offset, y - offset, 0, 0, 0, shadowAlpha);
    }

    blitShapedText(image, fm, run, rasterPx, scale, x, y,
                   options.color.r, options.color.g, options.color.b, opacity);
    return true;
}

bool WatermarkRenderer::applyToFile(const std::string& sourcePath,
                                    const std::string& targetPath,
                                    const Options& options,
                                    const std::string& formattedText,
                                    int quality) {
    ege::ImageBuffer img = ege::ImageBuffer::decodeFromFile(sourcePath, true);
    if (!img.isValid()) return false;

    if (!render(img, options, formattedText)) return false;

    return img.saveJpeg(targetPath, quality);
}
