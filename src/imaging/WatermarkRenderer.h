#pragma once

#include <cstdint>
#include <string>

#include "common/DateTime.h"
#include "imaging/ImageBuffer.h"
#include "imaging/ImagingLibExport.h"

class IMAGINGLIB_EXPORT WatermarkRenderer {
public:
    enum Position {
        BottomRight = 0,
        BottomLeft = 1,
        TopRight = 2,
        TopLeft = 3,
        Center = 4
    };

    struct ColorRgba {
        uint8_t r = 255;
        uint8_t g = 255;
        uint8_t b = 255;
        uint8_t a = 255;
    };

    struct Options {
        bool enabled = false;
        std::string text = "{datetime}";
        Position position = BottomRight;
        int sizePercent = 4;       // 1..15% of image's smaller dimension
        double opacity = 0.85;     // 0.0..1.0
        ColorRgba color = {255, 255, 255, 255};
        bool dropShadow = true;
    };

    static bool isSupported(const std::string& filePath);

    static std::string formatText(const std::string& pattern,
                                  const ege::DateTime& dateTime,
                                  const std::string& caption,
                                  const std::string& copyright,
                                  const std::string& camera);

    static bool render(ege::ImageBuffer& image, const Options& options,
                       const std::string& formattedText);

    static bool applyToFile(const std::string& sourcePath,
                            const std::string& targetPath,
                            const Options& options,
                            const std::string& formattedText,
                            int quality = 95);
};
