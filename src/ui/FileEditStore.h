#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include "core/DateChange.h"
#include "core/GeoChange.h"
#include "core/MediaFile.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"
#include "ui/FileEditState.h"

namespace ege {

/// Owns per-file non-destructive edit states and applies batch edits to target rows.
class APPLIB_EXPORT FileEditStore {
public:
    void clear() noexcept { m_edits.clear(); }
    void reset(size_t fileCount);
    void appendEmpty() { m_edits.emplace_back(); }
    void ensureSized(size_t fileCount);

    void restore(std::vector<FileEditState> states, size_t fileCount);
    void applyPatch(const std::vector<std::pair<size_t, FileEditState>>& patch, size_t fileCount);

    [[nodiscard]] const FileEditState* atRow(size_t row) const noexcept;
    [[nodiscard]] const FileEditState* forId(uint64_t id) const noexcept;
    [[nodiscard]] const std::vector<FileEditState>& states() const noexcept { return m_edits; }

    [[nodiscard]] bool hasAnyGalleryEdits() const noexcept;
    [[nodiscard]] bool hasAnyMapEdits() const noexcept;
    [[nodiscard]] bool hasAnyWatermarkEdits() const noexcept;

    [[nodiscard]] DateChange firstDateChange() const;
    [[nodiscard]] std::string firstRenameMaskError() const;
    [[nodiscard]] MetadataChange firstMetadataChange() const;
    [[nodiscard]] PrivacyChange firstPrivacyChange() const;
    [[nodiscard]] WatermarkRenderer::Options firstWatermarkOptions() const;

    [[nodiscard]] std::vector<size_t> targetRows(
        const std::vector<size_t>& visibleRows,
        const std::vector<uint64_t>& targetIds) const;

    void setDateChange(const DateChange& change,
                       uint64_t groupId,
                       size_t fileCount,
                       const std::vector<size_t>& visibleRows,
                       const std::vector<uint64_t>& targetIds);

    size_t mutateDateChanges(
        uint64_t groupId,
        size_t fileCount,
        const std::vector<size_t>& visibleRows,
        const std::vector<uint64_t>& targetIds,
        const std::vector<MediaFile>& files,
        const std::function<bool(size_t row, const MediaFile& file, DateChange& dc)>& mutator);

    void setRenameMask(const std::string& mask,
                       size_t fileCount,
                       const std::vector<size_t>& visibleRows,
                       const std::vector<uint64_t>& targetIds);

    void setMetadataChange(const MetadataChange& change,
                           size_t fileCount,
                           const std::vector<size_t>& visibleRows,
                           const std::vector<uint64_t>& targetIds);

    void setPrivacyChange(const PrivacyChange& change,
                          size_t fileCount,
                          const std::vector<size_t>& visibleRows,
                          const std::vector<uint64_t>& targetIds);

    void setWatermarkOptions(const WatermarkRenderer::Options& options,
                             size_t fileCount,
                             const std::vector<size_t>& visibleRows,
                             const std::vector<uint64_t>& targetIds);

    void setGeoChange(const GeoChange& change,
                      size_t fileCount,
                      const std::vector<size_t>& visibleRows,
                      const std::vector<uint64_t>& targetIds);

    void applyGeoMode(const GeoChange& templateGeo,
                      size_t fileCount,
                      const std::vector<size_t>& visibleRows,
                      const std::vector<uint64_t>& targetIds);

    void setGeoTimeBounds(int maxInterpSecs,
                          int maxExtrapSecs,
                          bool unlimitedTimeWindow,
                          size_t fileCount,
                          const std::vector<size_t>& visibleRows,
                          const std::vector<uint64_t>& targetIds);

    void clearPins(size_t fileCount,
                   const std::vector<size_t>& visibleRows,
                   const std::vector<uint64_t>& targetIds);

private:
    std::vector<FileEditState> m_edits;
};

}  // namespace ege
