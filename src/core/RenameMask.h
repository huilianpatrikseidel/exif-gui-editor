#pragma once

#include <string>
#include <vector>

#include "common/DateTime.h"
#include "core/CoreLibExport.h"

// Validates and previews ExifTool `-d` filename rename masks.
// Invariant: dateFormat() passes the mask verbatim to ExifTool `-d`;
// preview() is strictly for UI display.
class CORELIB_EXPORT RenameMask {
public:
    explicit RenameMask(const std::string& mask);

    [[nodiscard]] bool isValid() const { return m_error.empty(); }
    [[nodiscard]] std::string error() const { return m_error; }
    [[nodiscard]] std::string raw() const { return m_mask; }

    // Verbatim mask string (preserves user-facing syntax).
    [[nodiscard]] std::string dateFormat() const { return m_mask; }

    // Escapes single-percent filename tokens (%f, %e, %-c, %c) as %%f, %%e, %%-c, %%c for ExifTool's -d option.
    [[nodiscard]] std::string exifToolDateFormat() const;

    [[nodiscard]] std::string preview(const ege::DateTime& when,
                                      const std::string& originalFileName) const;

    static std::string defaultMask();
    static std::vector<std::string> describeTokens();

private:
    std::string substituteDates(const ege::DateTime& when) const;

    std::string m_mask;
    std::string m_error;
};
