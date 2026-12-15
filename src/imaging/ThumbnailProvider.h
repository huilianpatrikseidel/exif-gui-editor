#pragma once

#include <string>

#include "imaging/ImageBuffer.h"
#include "imaging/ImagingLibExport.h"

// Produces RGBA8 thumbnails for photos, RAW files, and videos.
//
// Strategy:
//   1. Fast direct decode via stb_image + EXIF orientation (JPEG/PNG/BMP/GIF/TGA).
//   2. OS shell / video decoders:
//      - Windows: IShellItemImageFactory -> Windows Media Foundation (IMFSourceReader) -> Shell icon.
//      - macOS: ImageIO / AVFoundation (platform bridge).
//      - Linux: FreeDesktop thumbnail cache (~/.cache/thumbnails) -> video extraction chain
//        (ffmpegthumbnailer -> ffmpeg -> gst-launch-1.0).
class IMAGINGLIB_EXPORT ThumbnailProvider {
public:
    enum class Source {
        None,
        Decoded,
        Shell,
        ShellIcon,
    };

    struct Result {
        ege::ImageBuffer image;
        Source source = Source::None;

        [[nodiscard]] bool ok() const { return image.isValid(); }
    };

    static Result thumbnailFor(const std::string& filePath, int maxWidth, int maxHeight);
    static bool canDecodeDirectly(const std::string& filePath);
    static bool platformThumbnailsAvailable();
};
