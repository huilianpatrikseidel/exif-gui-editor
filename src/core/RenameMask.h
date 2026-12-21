#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"

// Validates and previews ExifTool `-d` filename rename masks, including sequential
// gallery-order counter tokens (`%n`, `%02n`..`%06n`).
// Invariant: exifToolDateFormat(seq) passes a resolved pattern to ExifTool `-d`;
// preview() is strictly for UI display.
class CORELIB_EXPORT RenameMask {
public:
    explicit RenameMask(const std::string& mask);

    [[nodiscard]] bool isValid() const { return m_error.empty(); }
    [[nodiscard]] std::string error() const { return m_error; }
    [[nodiscard]] std::string raw() const { return m_mask; }

    /// True if the mask contains any capture date/time token (`%Y`, `%m`, `%d`, `%H`, `%M`, `%S`, `%j`, `%b`).
    [[nodiscard]] bool requiresDate() const noexcept { return m_requiresDate; }
    /// True if the mask contains a gallery-order sequence token (`%n`, `%02n`..`%06n`).
    [[nodiscard]] bool usesSequence() const noexcept { return m_usesSequence; }

    // Verbatim mask string (preserves user-facing syntax).
    [[nodiscard]] std::string dateFormat() const { return m_mask; }

    // Resolves gallery sequence tokens (`%n`, `%03n`) and escapes single-percent filename tokens
    // (%f, %e, %-c, %c) as %%f, %%e, %%-c, %%c for ExifTool's -d option.
    [[nodiscard]] std::string exifToolDateFormat(size_t sequenceNumber = 1) const;

    [[nodiscard]] std::string preview(const ege::DateTime& when,
                                      const std::string& originalFileName,
                                      size_t sequenceNumber = 1) const;

    static std::string defaultMask();
    static std::vector<std::string> describeTokens();

private:
    std::string substituteDates(const ege::DateTime& when, size_t sequenceNumber) const;

    std::string m_mask;
    std::string m_error;
    bool m_requiresDate = false;
    bool m_usesSequence = false;
};
