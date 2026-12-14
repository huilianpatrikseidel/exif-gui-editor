#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "core/DatePlanner.h"
#include "core/FileFilter.h"
#include "core/MediaFile.h"
#include "ui/AppLibExport.h"
#include "ui/FileEditState.h"

namespace ege {

/// Maintains active file filters, sort ordering, and the resolved visible row indices.
class APPLIB_EXPORT FileViewFilterSort {
public:
    void clearVisible() noexcept { m_visibleRows.clear(); }

    void setFilter(const FileFilter& filter) { m_filter = filter; }
    [[nodiscard]] const FileFilter& filter() const noexcept { return m_filter; }

    bool setSortOrder(const FileSortOrder& order) noexcept {
        if (m_sortOrder == order) return false;
        m_sortOrder = order;
        return true;
    }
    [[nodiscard]] FileSortOrder sortOrder() const noexcept { return m_sortOrder; }

    void rebuild(const std::vector<MediaFile>& files,
                 const std::vector<FileEditState>& edits,
                 const std::vector<DatePlanner::Plan>& plans);

    [[nodiscard]] const std::vector<size_t>& visibleRows() const noexcept { return m_visibleRows; }
    [[nodiscard]] size_t visibleRowCount() const noexcept { return m_visibleRows.size(); }
    [[nodiscard]] size_t sourceRowForVisible(size_t visibleIdx) const noexcept {
        return (visibleIdx < m_visibleRows.size()) ? m_visibleRows[visibleIdx] : 0;
    }

    [[nodiscard]] int filteredOutCount(size_t totalFiles) const noexcept;
    [[nodiscard]] static std::vector<std::string> camerasPresent(const std::vector<MediaFile>& files);

private:
    FileFilter m_filter;
    FileSortOrder m_sortOrder;
    std::vector<size_t> m_visibleRows;
};

}  // namespace ege
