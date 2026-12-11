#include "imaging/ExifOrientation.h"

#include "common/Utf8.h"

#include <cstring>
#include <fstream>
#include <vector>

namespace ege {

namespace {

uint16_t readU16(const uint8_t* p, bool littleEndian) noexcept {
    if (littleEndian) {
        return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
    }
    return (static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]);
}

uint32_t readU32(const uint8_t* p, bool littleEndian) noexcept {
    if (littleEndian) {
        return static_cast<uint32_t>(p[0]) |
               (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) |
               (static_cast<uint32_t>(p[3]) << 24);
    }
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

int parseTiffOrientation(const uint8_t* tiff, size_t len) noexcept {
    if (len < 8) return 1;
    bool littleEndian = false;
    if (tiff[0] == 'I' && tiff[1] == 'I') littleEndian = true;
    else if (tiff[0] == 'M' && tiff[1] == 'M') littleEndian = false;
    else return 1;

    if (readU16(tiff + 2, littleEndian) != 42) return 1;
    const uint32_t ifdOffset = readU32(tiff + 4, littleEndian);
    if (ifdOffset + 2 > len) return 1;

    const uint16_t entries = readU16(tiff + ifdOffset, littleEndian);
    size_t pos = ifdOffset + 2;
    for (uint16_t i = 0; i < entries && pos + 12 <= len; ++i, pos += 12) {
        const uint16_t tag = readU16(tiff + pos, littleEndian);
        if (tag == 0x0112) {  // Orientation
            const uint16_t type = readU16(tiff + pos + 2, littleEndian);
            const uint32_t count = readU32(tiff + pos + 4, littleEndian);
            if (type == 3 && count >= 1) {  // SHORT
                const int val = static_cast<int>(readU16(tiff + pos + 8, littleEndian));
                return (val >= 1 && val <= 8) ? val : 1;
            }
        }
    }
    return 1;
}

}  // namespace

int readExifOrientationFromMemory(const uint8_t* data, size_t size) {
    if (!data || size < 12) return 1;
    // Direct TIFF file (II* / MM*)
    if ((data[0] == 'I' && data[1] == 'I') || (data[0] == 'M' && data[1] == 'M')) {
        return parseTiffOrientation(data, size);
    }
    // JPEG SOI (FF D8)
    if (data[0] != 0xFF || data[1] != 0xD8) return 1;

    size_t pos = 2;
    while (pos + 4 <= size) {
        if (data[pos] != 0xFF) break;
        while (pos < size && data[pos] == 0xFF) ++pos;
        if (pos >= size) break;
        const uint8_t marker = data[pos++];
        if (marker == 0xD9 || marker == 0xDA) break;  // EOI or SOS
        if (marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) continue;

        if (pos + 2 > size) break;
        const uint16_t segLen = readU16(data + pos, false);
        if (segLen < 2 || pos + segLen > size) break;

        if (marker == 0xE1 && segLen >= 16) {  // APP1
            const uint8_t* payload = data + pos + 2;
            const size_t payloadLen = segLen - 2;
            if (payloadLen > 6 && std::memcmp(payload, "Exif\0\0", 6) == 0) {
                return parseTiffOrientation(payload + 6, payloadLen - 6);
            }
        }
        pos += segLen;
    }
    return 1;
}

int readExifOrientationFromFile(const std::string& path) {
    std::ifstream in(pathFromUtf8(path), std::ios::binary);
    if (!in.is_open()) return 1;
    // EXIF APP1 is always near the start of JPEG/TIFF headers (first 128 KiB is plenty)
    std::vector<uint8_t> buf(131072);
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    const auto n = static_cast<size_t>(in.gcount());
    return readExifOrientationFromMemory(buf.data(), n);
}

}  // namespace ege
