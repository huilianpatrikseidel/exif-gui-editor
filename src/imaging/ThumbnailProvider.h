#pragma once
#include <QImage>
#include <QSize>
#include <QString>
#include "ImagingLibExport.h"

// Produces grid thumbnails for photos and videos.
//
// Photos are decoded through QImageReader, which scales during decode and so
// never materialises a full-size frame.
//
// Videos cannot be handled that way, and decoding a frame out of a 9.8 GB MP4
// to fill a 160 px tile would be absurd. On Windows the shell is asked instead
// (IShellItemImageFactory), which returns the thumbnail Explorer has usually
// already cached and costs nothing when it has.
//
// Thread-safe: intended to be called from QThreadPool workers. The Windows path
// initialises COM per call on whatever thread it lands on.
class IMAGINGLIB_EXPORT ThumbnailProvider {
public:
    enum class Source {
        None,       // nothing could be produced
        Decoded,    // read from the image itself
        Shell,      // the platform's own thumbnail
        ShellIcon,  // a generic per-type icon, not a picture of the content
    };

    struct Result {
        QImage image;
        Source source = Source::None;
        bool isNull() const { return image.isNull(); }
    };

    // Never larger than `size`; aspect ratio preserved.
    static Result thumbnailFor(const QString& filePath, const QSize& size);

    // True when Qt can decode the file itself, i.e. it is a still image.
    static bool canDecodeDirectly(const QString& filePath);

    // Whether the platform thumbnail path is compiled in at all.
    static bool platformThumbnailsAvailable();
};
