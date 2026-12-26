#include "imaging/ThumbnailProvider.h"

#include <guik/platform/thumbnail_provider.hpp>

bool ThumbnailProvider::canDecodeDirectly(const std::string& filePath) {
    return guik::SystemThumbnailProvider::canDecodeDirectly(filePath);
}

bool ThumbnailProvider::platformThumbnailsAvailable() {
    return guik::SystemThumbnailProvider::platformVideoThumbnailsAvailable();
}

ThumbnailProvider::Result ThumbnailProvider::thumbnailFor(const std::string& filePath,
                                                          int maxWidth, int maxHeight) {
    Result result;
    if (maxWidth <= 0 || maxHeight <= 0 || filePath.empty()) return result;

    const auto res = guik::SystemThumbnailProvider::thumbnailForFile(filePath, maxWidth, maxHeight);
    if (!res.ok()) return result;

    result.image.width = res.image.width;
    result.image.height = res.image.height;
    result.image.rgba = std::move(res.image.rgba);
    switch (res.source) {
        case guik::ThumbnailSource::PlatformCache:
        case guik::ThumbnailSource::DiskCache:
            result.source = Source::Shell;
            break;
        case guik::ThumbnailSource::Decoded:
            result.source = Source::Decoded;
            break;
        default:
            result.source = Source::None;
            break;
    }
    return result;
}
