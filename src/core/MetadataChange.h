#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/CoreLibExport.h"

struct CORELIB_EXPORT MetadataChange {
    std::string copyright;       // EXIF:Copyright, XMP-dc:Rights, IPTC:CopyrightNotice
    std::string creator;         // EXIF:Artist, XMP-dc:Creator, IPTC:By-line
    std::string credit;          // IPTC:Credit, XMP-photoshop:Credit
    std::string caption;         // EXIF:ImageDescription, XMP-dc:Description, IPTC:Caption-Abstract
    std::vector<std::string> keywords;
    std::string timeZoneOffset;  // e.g. "-03:00", "+02:00", "+00:00"; empty = keep untouched
    int exifOrientation = 0;     // 0 = keep untouched, 1..8 = EXIF Orientation value

    [[nodiscard]] static bool isValidTimeZoneOffset(std::string_view tz) noexcept {
        if (tz.empty()) return false;
        if (tz == "Z" || tz == "z") return true;
        if (tz.size() != 6) return false;
        if (tz[0] != '+' && tz[0] != '-') return false;
        if (tz[3] != ':') return false;
        auto digit = [](char c) { return c >= '0' && c <= '9'; };
        if (!digit(tz[1]) || !digit(tz[2]) || !digit(tz[4]) || !digit(tz[5])) return false;
        const int hh = (tz[1] - '0') * 10 + (tz[2] - '0');
        const int mm = (tz[4] - '0') * 10 + (tz[5] - '0');
        return hh >= 0 && hh <= 14 && mm >= 0 && mm <= 59 && !(hh == 14 && mm > 0);
    }

    [[nodiscard]] static std::string normalizeTimeZoneOffset(std::string_view tz) {
        if (tz == "Z" || tz == "z") return "+00:00";
        return isValidTimeZoneOffset(tz) ? std::string(tz) : std::string{};
    }

    [[nodiscard]] bool hasValidOrientation() const noexcept {
        return exifOrientation >= 1 && exifOrientation <= 8;
    }

    [[nodiscard]] bool isNoop() const {
        return copyright.empty() && creator.empty() && credit.empty() &&
               caption.empty() && keywords.empty() &&
               !isValidTimeZoneOffset(timeZoneOffset) && !hasValidOrientation();
    }
};
