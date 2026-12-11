#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "imaging/ImagingLibExport.h"

namespace ege {

/// Reads the TIFF/EXIF Orientation tag (0x0112) from JPEG APP1 data.
/// Returns a value in [1..8], defaulting to 1 (normal) if missing or non-JPEG.
IMAGINGLIB_EXPORT int readExifOrientationFromMemory(const uint8_t* data, size_t size);
IMAGINGLIB_EXPORT int readExifOrientationFromFile(const std::string& path);

}  // namespace ege
