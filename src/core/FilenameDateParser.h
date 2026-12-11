#pragma once

#include <string>
#include <vector>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"

// Deterministic parser extracting capture timestamps from common camera/phone filenames.
class CORELIB_EXPORT FilenameDateParser {
public:
    struct Result {
        ege::DateTime dateTime;
        std::string pattern;  // which rule matched, for UI/tests
        bool hasTime = false;

        [[nodiscard]] bool ok() const { return dateTime.isValid(); }
    };

    static Result parse(const std::string& fileName);
    static std::vector<std::string> knownPatterns();
};
