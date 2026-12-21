#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

#include "core/DatePlanner.h"
#include "core/FileFilter.h"
#include "core/MediaFile.h"
#include "ui/AppLibExport.h"
#include "ui/FileEditState.h"

namespace ege {

/// Maintains active meta-filters, sort/custom ordering, sticky selection, and resolved visible rows.
class APPLIB_EXPORT FileViewFilterSort {
public:
    void clearVisible() noexcept {
        m_visibleRows.clear();
        m_customOrder.clear();
        m_stickyIds.clear();
    }

    void resetOrder(size_t count);
    void appendOrder(size_t oldCount, size_t newCount);
    void setCustomOrder(std::vector<size_t> order, size_t fileCount);
    [[nodiscard]] const std::vector<size_t>& customOrder() const noexcept { return m_customOrder; }

    void setStickyIds(const std::vector<uint64_t>& ids);

    void setFilter(const FileFilter& filter) { m_filter = filter; }
    [[nodiscard]] const FileFilter& filter() const noexcept { return m_filter; }

    bool setSortOrder(const FileSortOrder& order) noexcept {
        if (m_sortOrder == order) return false;
        m_sortOrder = order;
        return true;
    }
    [[nodiscard]] FileSortOrder sortOrder() const noexcept { return m_sortOrder; }

    /// Captures the current visual ordering into customOrder and switches sortOrder to Custom.
    bool captureCurrentOrderAsCustom(const std::vector<MediaFile>& files,
                                     const std::vector<FileEditState>& edits,
                                     const std::vector<DatePlanner::Plan>& plans);

    /// Moves movedIds to targetVisibleIndex (index in visibleRows before removal) inside Custom order.
    bool applyCustomMove(const std::vector<uint64_t>& movedIds,
                         size_t targetVisibleIndex,
                         const std::vector<MediaFile>& files,
                         const std::vector<FileEditState>& edits,
                         const std::vector<DatePlanner::Plan>& plans);

    /// Returns the complete display-sorted row permutation across all loaded files.
    [[nodiscard]] std::vector<size_t> displayOrderRows(
        const std::vector<MediaFile>& files,
        const std::vector<FileEditState>& edits,
        const std::vector<DatePlanner::Plan>& plans) const;

    void rebuild(const std::vector<MediaFile>& files,
                 const std::vector<FileEditState>& edits,
                 const std::vector<DatePlanner::Plan>& plans,
                 const std::vector<bool>& rawWillChange = {});

    [[nodiscard]] const std::vector<size_t>& visibleRows() const noexcept { return m_visibleRows; }
    [[nodiscard]] size_t visibleRowCount() const noexcept { return m_visibleRows.size(); }
    [[nodiscard]] size_t sourceRowForVisible(size_t visibleIdx) const noexcept {
        return (visibleIdx < m_visibleRows.size()) ? m_visibleRows[visibleIdx] : 0;
    }

    [[nodiscard]] int filteredOutCount(size_t totalFiles) const noexcept;
    [[nodiscard]] static std::vector<std::string> camerasPresent(const std::vector<MediaFile>& files);

private:
    void ensureValidCustomOrder(size_t fileCount) const;

    FileFilter m_filter;
    FileSortOrder m_sortOrder;
    mutable std::vector<size_t> m_customOrder;
    std::unordered_set<uint64_t> m_stickyIds;
    std::vector<size_t> m_visibleRows;
};

}  // namespace ege
