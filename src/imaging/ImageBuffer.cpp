#include "imaging/ImageBuffer.h"

#include "common/Utf8.h"
#include "imaging/ExifOrientation.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

#if defined(__clang__) || defined(__GNUC__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wunused-function"
#  pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#  pragma GCC diagnostic ignored "-Wsign-compare"
#  pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

#if defined(__clang__) || defined(__GNUC__)
#  pragma GCC diagnostic pop
#endif

namespace ege {

ImageBuffer ImageBuffer::create(int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    ImageBuffer img;
    if (w <= 0 || h <= 0) return img;
    img.width = w;
    img.height = h;
    img.rgba.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
    for (size_t i = 0; i < img.rgba.size(); i += 4) {
        img.rgba[i + 0] = r;
        img.rgba[i + 1] = g;
        img.rgba[i + 2] = b;
        img.rgba[i + 3] = a;
    }
    return img;
}

ImageBuffer ImageBuffer::decodeFromMemory(const uint8_t* data, size_t size, bool applyExif) {
    if (!data || size == 0 || size > static_cast<size_t>(INT_MAX)) return {};

    int w = 0, h = 0, comp = 0;
    stbi_uc* pixels = stbi_load_from_memory(
        data, static_cast<int>(size), &w, &h, &comp, 4);
    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) stbi_image_free(pixels);
        return {};
    }

    ImageBuffer img;
    img.width = w;
    img.height = h;
    const size_t bytes = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
    img.rgba.assign(pixels, pixels + bytes);
    stbi_image_free(pixels);

    if (applyExif) {
        const int orient = readExifOrientationFromMemory(data, size);
        if (orient != 1) {
            return img.oriented(orient);
        }
    }
    return img;
}

ImageBuffer ImageBuffer::decodeFromFile(const std::string& path, bool applyExif) {
    std::ifstream in(pathFromUtf8(path), std::ios::binary | std::ios::ate);
    if (!in.is_open()) return {};
    const auto sz = in.tellg();
    if (sz <= 0 || sz > 512LL * 1024 * 1024) return {};
    in.seekg(0, std::ios::beg);

    std::vector<uint8_t> bytes(static_cast<size_t>(sz));
    if (!in.read(reinterpret_cast<char*>(bytes.data()), sz)) return {};
    return decodeFromMemory(bytes.data(), bytes.size(), applyExif);
}

bool ImageBuffer::saveJpeg(const std::string& path, int quality) const {
    if (!isValid()) return false;
    const std::string dir = parentDirOf(path);
    if (!dir.empty()) createDirectories(dir);

    std::ofstream out(pathFromUtf8(path), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;

    struct WriteCtx {
        std::ofstream* stream;
        bool ok = true;
    } ctx{&out, true};

    auto writeCallback = [](void* context, void* data, int size) {
        auto* c = static_cast<WriteCtx*>(context);
        if (!c->ok || size <= 0) return;
        c->stream->write(static_cast<const char*>(data), size);
        if (!c->stream->good()) c->ok = false;
    };

    const int q = std::clamp(quality, 1, 100);
    const int res = stbi_write_jpg_to_func(
        writeCallback, &ctx, width, height, 4, rgba.data(), q);
    out.flush();
    return res != 0 && ctx.ok && out.good();
}

ImageBuffer ImageBuffer::oriented(int exifOrientation) const {
    if (!isValid() || exifOrientation <= 1 || exifOrientation > 8) return *this;

    const bool swapDims = (exifOrientation >= 5 && exifOrientation <= 8);
    ImageBuffer out;
    out.width = swapDims ? height : width;
    out.height = swapDims ? width : height;
    out.rgba.resize(rgba.size());

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int dx = x, dy = y;
            switch (exifOrientation) {
                case 2: dx = width - 1 - x; dy = y; break;
                case 3: dx = width - 1 - x; dy = height - 1 - y; break;
                case 4: dx = x; dy = height - 1 - y; break;
                case 5: dx = y; dy = x; break;
                case 6: dx = height - 1 - y; dy = x; break;
                case 7: dx = height - 1 - y; dy = width - 1 - x; break;
                case 8: dx = y; dy = width - 1 - x; break;
                default: break;
            }
            const size_t srcOff = (static_cast<size_t>(y) * width + x) * 4u;
            const size_t dstOff = (static_cast<size_t>(dy) * out.width + dx) * 4u;
            std::memcpy(&out.rgba[dstOff], &rgba[srcOff], 4u);
        }
    }
    return out;
}

ImageBuffer ImageBuffer::scaledToFit(int maxW, int maxH) const {
    if (!isValid() || maxW <= 0 || maxH <= 0) return {};
    if (width <= maxW && height <= maxH) return *this;

    const double scale = std::min(static_cast<double>(maxW) / width,
                                  static_cast<double>(maxH) / height);
    const int dstW = std::max(1, static_cast<int>(std::round(width * scale)));
    const int dstH = std::max(1, static_cast<int>(std::round(height * scale)));

    ImageBuffer out;
    out.width = dstW;
    out.height = dstH;
    out.rgba.resize(static_cast<size_t>(dstW) * static_cast<size_t>(dstH) * 4u);

    const double xRatio = static_cast<double>(width) / dstW;
    const double yRatio = static_cast<double>(height) / dstH;

    for (int dy = 0; dy < dstH; ++dy) {
        const double sy0 = dy * yRatio;
        const double sy1 = std::min(static_cast<double>(height), (dy + 1) * yRatio);
        const int iy0 = static_cast<int>(std::floor(sy0));
        const int iy1 = std::min(height - 1, static_cast<int>(std::ceil(sy1)) - 1);

        for (int dx = 0; dx < dstW; ++dx) {
            const double sx0 = dx * xRatio;
            const double sx1 = std::min(static_cast<double>(width), (dx + 1) * xRatio);
            const int ix0 = static_cast<int>(std::floor(sx0));
            const int ix1 = std::min(width - 1, static_cast<int>(std::ceil(sx1)) - 1);

            double r = 0.0, g = 0.0, b = 0.0, a = 0.0, wSum = 0.0;
            for (int sy = iy0; sy <= iy1; ++sy) {
                const double wy = std::min<double>(sy + 1, sy1) - std::max<double>(sy, sy0);
                if (wy <= 0.0) continue;
                for (int sx = ix0; sx <= ix1; ++sx) {
                    const double wx = std::min<double>(sx + 1, sx1) - std::max<double>(sx, sx0);
                    if (wx <= 0.0) continue;
                    const double wt = wx * wy;
                    const size_t off = (static_cast<size_t>(sy) * width + sx) * 4u;
                    r += rgba[off + 0] * wt;
                    g += rgba[off + 1] * wt;
                    b += rgba[off + 2] * wt;
                    a += rgba[off + 3] * wt;
                    wSum += wt;
                }
            }
            const size_t dstOff = (static_cast<size_t>(dy) * dstW + dx) * 4u;
            if (wSum > 0.0) {
                out.rgba[dstOff + 0] = static_cast<uint8_t>(std::clamp(std::round(r / wSum), 0.0, 255.0));
                out.rgba[dstOff + 1] = static_cast<uint8_t>(std::clamp(std::round(g / wSum), 0.0, 255.0));
                out.rgba[dstOff + 2] = static_cast<uint8_t>(std::clamp(std::round(b / wSum), 0.0, 255.0));
                out.rgba[dstOff + 3] = static_cast<uint8_t>(std::clamp(std::round(a / wSum), 0.0, 255.0));
            }
        }
    }
    return out;
}

}  // namespace ege
