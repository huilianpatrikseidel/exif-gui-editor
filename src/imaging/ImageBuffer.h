#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "imaging/ImagingLibExport.h"

namespace ege {

/// Portable RGBA8 (non-premultiplied, 4 bytes/pixel) image buffer.
struct IMAGINGLIB_EXPORT ImageBuffer {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;

    [[nodiscard]] bool isValid() const noexcept {
        return width > 0 && height > 0 &&
               rgba.size() == static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    }
    [[nodiscard]] bool empty() const noexcept { return !isValid(); }

    static ImageBuffer create(int w, int h, uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 255);

    /// Decodes JPEG/PNG/BMP/GIF/TGA/PSD/PNM from file (UTF-8 path) with EXIF orientation applied.
    static ImageBuffer decodeFromFile(const std::string& path, bool applyExifOrientation = true);

    /// Decodes JPEG/PNG/BMP/GIF/TGA from memory bytes with optional EXIF orientation.
    static ImageBuffer decodeFromMemory(const uint8_t* data, size_t size, bool applyExifOrientation = true);

    /// Encodes this RGBA8 buffer as JPEG to a UTF-8 path (creates parent directories).
    bool saveJpeg(const std::string& path, int quality = 95) const;

    /// Returns a copy transformed according to EXIF Orientation tag (1..8).
    [[nodiscard]] ImageBuffer oriented(int exifOrientation) const;

    /// Aspect-preserving resize to fit within (maxW, maxH) using high-quality area averaging.
    [[nodiscard]] ImageBuffer scaledToFit(int maxW, int maxH) const;
};

}  // namespace ege
