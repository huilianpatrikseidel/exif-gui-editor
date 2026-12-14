#include "ui/FileEditStore.h"

#include <algorithm>
#include <unordered_set>

#include "core/RenameMask.h"

namespace ege {

void FileEditStore::reset(size_t fileCount) {
    m_edits.assign(fileCount, FileEditState{});
}

void FileEditStore::ensureSized(size_t fileCount) {
    if (m_edits.size() != fileCount) {
        m_edits.resize(fileCount);
    }
}

void FileEditStore::restore(std::vector<FileEditState> states, size_t fileCount) {
    m_edits = std::move(states);
    ensureSized(fileCount);
}

void FileEditStore::applyPatch(const std::vector<std::pair<size_t, FileEditState>>& patch,
                               size_t fileCount) {
    ensureSized(fileCount);
    for (const auto& [row, st] : patch) {
        if (row < m_edits.size()) {
            m_edits[row] = st;
        }
    }
}

const FileEditState* FileEditStore::atRow(size_t row) const noexcept {
    return (row < m_edits.size()) ? &m_edits[row] : nullptr;
}

const FileEditState* FileEditStore::forId(uint64_t id) const noexcept {
    return (id == 0) ? nullptr : atRow(static_cast<size_t>(id - 1));
}

bool FileEditStore::hasAnyGalleryEdits() const noexcept {
    for (const FileEditState& edit : m_edits) {
        if (!edit.date.isNoop() || !edit.renameMaskText.empty() ||
            !edit.metadata.isNoop() || !edit.privacy.isNoop()) {
            return true;
        }
    }
    return false;
}

bool FileEditStore::hasAnyMapEdits() const noexcept {
    for (const FileEditState& edit : m_edits) {
        if (!edit.geo.isNoop()) return true;
    }
    return false;
}

bool FileEditStore::hasAnyWatermarkEdits() const noexcept {
    for (const FileEditState& edit : m_edits) {
        if (edit.watermark.enabled && !edit.watermark.text.empty()) return true;
    }
    return false;
}

DateChange FileEditStore::firstDateChange() const {
    return m_edits.empty() ? DateChange{} : m_edits.front().date;
}

std::string FileEditStore::firstRenameMaskError() const {
    for (const FileEditState& edit : m_edits) {
        if (edit.renameMaskText.empty()) continue;
        const std::string err = edit.renameMask.error();
        if (!err.empty()) return err;
    }
    return {};
}

MetadataChange FileEditStore::firstMetadataChange() const {
    return m_edits.empty() ? MetadataChange{} : m_edits.front().metadata;
}

PrivacyChange FileEditStore::firstPrivacyChange() const {
    return m_edits.empty() ? PrivacyChange{} : m_edits.front().privacy;
}

WatermarkRenderer::Options FileEditStore::firstWatermarkOptions() const {
    return m_edits.empty() ? WatermarkRenderer::Options{} : m_edits.front().watermark;
}

std::vector<size_t> FileEditStore::targetRows(const std::vector<size_t>& visibleRows,
                                              const std::vector<uint64_t>& targetIds) const {
    if (targetIds.empty()) return visibleRows;
    std::unordered_set<uint64_t> want(targetIds.begin(), targetIds.end());
    std::vector<size_t> rows;
    rows.reserve(std::min(visibleRows.size(), want.size()));
    for (size_t row : visibleRows) {
        const uint64_t id = static_cast<uint64_t>(row + 1);
        if (want.contains(id)) rows.push_back(row);
    }
    return rows;
}

void FileEditStore::setDateChange(const DateChange& change,
                                  uint64_t groupId,
                                  size_t fileCount,
                                  const std::vector<size_t>& visibleRows,
                                  const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        m_edits[row].date = change;
        m_edits[row].dateGroupId = groupId;
    }
}

size_t FileEditStore::mutateDateChanges(
    uint64_t groupId,
    size_t fileCount,
    const std::vector<size_t>& visibleRows,
    const std::vector<uint64_t>& targetIds,
    const std::vector<MediaFile>& files,
    const std::function<bool(size_t row, const MediaFile& file, DateChange& dc)>& mutator) {
    ensureSized(fileCount);
    size_t mutated = 0;
    for (size_t row : targetRows(visibleRows, targetIds)) {
        if (mutator(row, files[row], m_edits[row].date)) {
            m_edits[row].dateGroupId = groupId;
            ++mutated;
        }
    }
    return mutated;
}

void FileEditStore::setRenameMask(const std::string& mask,
                                  size_t fileCount,
                                  const std::vector<size_t>& visibleRows,
                                  const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    const RenameMask compiled(mask);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        m_edits[row].renameMaskText = mask;
        m_edits[row].renameMask = compiled;
    }
}

void FileEditStore::setMetadataChange(const MetadataChange& change,
                                      size_t fileCount,
                                      const std::vector<size_t>& visibleRows,
                                      const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        m_edits[row].metadata = change;
    }
}

void FileEditStore::setPrivacyChange(const PrivacyChange& change,
                                     size_t fileCount,
                                     const std::vector<size_t>& visibleRows,
                                     const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        m_edits[row].privacy = change;
    }
}

void FileEditStore::setWatermarkOptions(const WatermarkRenderer::Options& options,
                                        size_t fileCount,
                                        const std::vector<size_t>& visibleRows,
                                        const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        m_edits[row].watermark = options;
    }
}

void FileEditStore::setGeoChange(const GeoChange& change,
                                 size_t fileCount,
                                 const std::vector<size_t>& visibleRows,
                                 const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        m_edits[row].geo = change;
    }
}

void FileEditStore::applyGeoMode(const GeoChange& templateGeo,
                                 size_t fileCount,
                                 const std::vector<size_t>& visibleRows,
                                 const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        GeoChange& dst = m_edits[row].geo;
        if (templateGeo.mode == GeoChange::Mode::Neighbours &&
            dst.mode == GeoChange::Mode::Manual && dst.manualPosition.isValid()) {
            // Keep manually dropped pins fixed so they serve as Neighbours anchors.
            dst.maxInterpolationSecs = templateGeo.maxInterpolationSecs;
            dst.maxExtrapolationSecs = templateGeo.maxExtrapolationSecs;
            dst.unlimitedTimeWindow = templateGeo.unlimitedTimeWindow;
            continue;
        }
        dst = templateGeo;
        if (dst.mode != GeoChange::Mode::Manual) {
            dst.manualPosition = GeoPoint();
        }
    }
}

void FileEditStore::setGeoTimeBounds(int maxInterpSecs,
                                     int maxExtrapSecs,
                                     bool unlimitedTimeWindow,
                                     size_t fileCount,
                                     const std::vector<size_t>& visibleRows,
                                     const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        GeoChange& dst = m_edits[row].geo;
        dst.maxInterpolationSecs = maxInterpSecs;
        dst.maxExtrapolationSecs = maxExtrapSecs;
        dst.unlimitedTimeWindow = unlimitedTimeWindow;
    }
}

void FileEditStore::clearPins(size_t fileCount,
                              const std::vector<size_t>& visibleRows,
                              const std::vector<uint64_t>& targetIds) {
    ensureSized(fileCount);
    for (size_t row : targetRows(visibleRows, targetIds)) {
        GeoChange& dst = m_edits[row].geo;
        dst.manualPosition = GeoPoint();
        if (dst.mode == GeoChange::Mode::Manual) {
            dst.mode = GeoChange::Mode::None;
        }
    }
}

}  // namespace ege
