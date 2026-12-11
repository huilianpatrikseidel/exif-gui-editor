#pragma once

#include <string>
#include <vector>

#include "core/CoreLibExport.h"

struct CORELIB_EXPORT MetadataChange {
    std::string copyright;   // EXIF:Copyright, XMP-dc:Rights, IPTC:CopyrightNotice
    std::string creator;     // EXIF:Artist, XMP-dc:Creator, IPTC:By-line
    std::string credit;      // IPTC:Credit, XMP-photoshop:Credit
    std::string caption;     // EXIF:ImageDescription, XMP-dc:Description, IPTC:Caption-Abstract
    std::vector<std::string> keywords;

    [[nodiscard]] bool isNoop() const {
        return copyright.empty() && creator.empty() && credit.empty() &&
               caption.empty() && keywords.empty();
    }
};
