#include "ui/FileViewFilterSort.h"

#include <algorithm>
#include <numeric>
#include <unordered_set>

#include "common/Utf8.h"

namespace ege {

void FileViewFilterSort::resetOrder(size_t count) {
    m_customOrder.resize(count);
    std::iota(m_customOrder.begin(), m_customOrder.end(), 0);
}

void FileViewFilterSort::appendOrder(size_t oldCount, size_t newCount) {
    ensureValidCustomOrder(oldCount);
    for (size_t i = oldCount; i < newCount; ++i) {
        m_customOrder.push_back(i);
    }
}

void FileViewFilterSort::setCustomOrder(std::vector<size_t> order, size_t fileCount) {
    m_customOrder = std::move(order);
    ensureValidCustomOrder(fileCount);
}

void FileViewFilterSort::setStickyIds(const std::vector<uint64_t>& ids) {
    m_stickyIds.clear();
    m_stickyIds.reserve(ids.size());
    for (uint64_t id : ids) {
        if (id != 0) m_stickyIds.insert(id);
    }
}

void FileViewFilterSort::ensureValidCustomOrder(size_t fileCount) const {
    std::vector<size_t> cleaned;
    cleaned.reserve(fileCount);
    std::vector<bool> seen(fileCount, false);
    for (size_t idx : m_customOrder) {
        if (idx < fileCount && !seen[idx]) {
            seen[idx] = true;
            cleaned.push_back(idx);
        }
    }
    for (size_t idx = 0; idx < fileCount; ++idx) {
        if (!seen[idx]) cleaned.push_back(idx);
    }
    m_customOrder = std::move(cleaned);
}

std::vector<size_t> FileViewFilterSort::displayOrderRows(
    const std::vector<MediaFile>& files,
    const std::vector<FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans) const {
    if (m_sortOrder.field == FileSortOrder::Field::Custom) {
        ensureValidCustomOrder(files.size());
        return m_customOrder;
    }

    std::vector<size_t> rows(files.size());
    std::iota(rows.begin(), rows.end(), 0);
    if (m_sortOrder.field == FileSortOrder::Field::Path && m_sortOrder.ascending) {
        return rows;
    }

    auto effectiveDate = [&](size_t row) -> DateTime {
        if (row < plans.size() && plans[row].newTime.isValid()) return plans[row].newTime;
        return files[row].captureTime;
    };
    auto hasEffectiveGps = [&](size_t row) -> bool {
        return files[row].position.isValid() ||
               (row < edits.size() && edits[row].geo.mode == GeoChange::Mode::Manual &&
                edits[row].geo.manualPosition.isValid());
    };

    std::stable_sort(rows.begin(), rows.end(), [&](size_t a, size_t b) {
        int cmp = 0;
        switch (m_sortOrder.field) {
            case FileSortOrder::Field::Path:
            case FileSortOrder::Field::Custom:
                cmp = (a < b) ? -1 : ((a > b) ? 1 : 0);
                break;
            case FileSortOrder::Field::CaptureDate: {
                const auto da = effectiveDate(a);
                const auto db = effectiveDate(b);
                if (da.isValid() != db.isValid()) {
                    cmp = da.isValid() ? -1 : 1;
                } else if (da.isValid() && da != db) {
                    cmp = (da < db) ? -1 : 1;
                } else {
                    const std::string na = toLowerAscii(files[a].fileName());
                    const std::string nb = toLowerAscii(files[b].fileName());
                    cmp = (na < nb) ? -1 : ((na > nb) ? 1 : 0);
                }
                break;
            }
            case FileSortOrder::Field::Name: {
                const std::string na = toLowerAscii(files[a].fileName());
                const std::string nb = toLowerAscii(files[b].fileName());
                cmp = (na < nb) ? -1 : ((na > nb) ? 1 : 0);
                break;
            }
            case FileSortOrder::Field::Size:
                if (files[a].sizeBytes != files[b].sizeBytes) {
                    cmp = (files[a].sizeBytes < files[b].sizeBytes) ? -1 : 1;
                }
                break;
            case FileSortOrder::Field::HasGps: {
                const bool ga = hasEffectiveGps(a);
                const bool gb = hasEffectiveGps(b);
                if (ga != gb) cmp = ga ? -1 : 1;
                break;
            }
        }
        if (cmp == 0) return a < b;
        return m_sortOrder.ascending ? (cmp < 0) : (cmp > 0);
    });
    return rows;
}

bool FileViewFilterSort::captureCurrentOrderAsCustom(
    const std::vector<MediaFile>& files,
    const std::vector<FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans) {
    m_customOrder = displayOrderRows(files, edits, plans);
    m_sortOrder = {FileSortOrder::Field::Custom, true};
    return true;
}

bool FileViewFilterSort::applyCustomMove(
    const std::vector<uint64_t>& movedIds,
    size_t targetVisibleIndex,
    const std::vector<MediaFile>& files,
    const std::vector<FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans) {
    if (movedIds.empty() || files.size() < 2) return false;
    if (m_sortOrder.field != FileSortOrder::Field::Custom) {
        captureCurrentOrderAsCustom(files, edits, plans);
    } else {
        ensureValidCustomOrder(files.size());
    }

    std::unordered_set<size_t> movedRows;
    movedRows.reserve(movedIds.size());
    for (uint64_t id : movedIds) {
        if (id >= 1 && static_cast<size_t>(id - 1) < files.size()) {
            movedRows.insert(static_cast<size_t>(id - 1));
        }
    }
    if (movedRows.empty()) return false;

    size_t rawInsert = m_customOrder.size();
    if (targetVisibleIndex < m_visibleRows.size()) {
        const size_t anchorRow = m_visibleRows[targetVisibleIndex];
        auto it = std::find(m_customOrder.begin(), m_customOrder.end(), anchorRow);
        if (it != m_customOrder.end()) {
            rawInsert = static_cast<size_t>(it - m_customOrder.begin());
        }
    } else if (!m_visibleRows.empty()) {
        const size_t lastVisRow = m_visibleRows.back();
        auto it = std::find(m_customOrder.begin(), m_customOrder.end(), lastVisRow);
        if (it != m_customOrder.end()) {
            rawInsert = static_cast<size_t>(it - m_customOrder.begin()) + 1;
        }
    }

    size_t movedBefore = 0;
    for (size_t i = 0; i < rawInsert && i < m_customOrder.size(); ++i) {
        if (movedRows.contains(m_customOrder[i])) ++movedBefore;
    }

    std::vector<size_t> movedBlock;
    std::vector<size_t> remaining;
    movedBlock.reserve(movedRows.size());
    remaining.reserve(m_customOrder.size());
    for (size_t row : m_customOrder) {
        if (movedRows.contains(row)) movedBlock.push_back(row);
        else remaining.push_back(row);
    }
    if (movedBlock.empty() || remaining.empty()) return false;

    const size_t insertAt = std::min(rawInsert - movedBefore, remaining.size());
    std::vector<size_t> reordered;
    reordered.reserve(m_customOrder.size());
    reordered.insert(reordered.end(), remaining.begin(), remaining.begin() + static_cast<ptrdiff_t>(insertAt));
    reordered.insert(reordered.end(), movedBlock.begin(), movedBlock.end());
    reordered.insert(reordered.end(), remaining.begin() + static_cast<ptrdiff_t>(insertAt), remaining.end());

    if (reordered == m_customOrder) return false;
    m_customOrder = std::move(reordered);
    return true;
}

void FileViewFilterSort::rebuild(const std::vector<MediaFile>& files,
                                 const std::vector<FileEditState>& edits,
                                 const std::vector<DatePlanner::Plan>& plans,
                                 const std::vector<bool>& rawWillChange) {
    const std::vector<size_t> ordered = displayOrderRows(files, edits, plans);
    m_visibleRows.clear();
    m_visibleRows.reserve(ordered.size());

    const bool hasEditTriage = (m_filter.editStatus != FileFilter::EditStatusFilter::Everything);
    for (size_t row : ordered) {
        if (row >= files.size()) continue;
        const bool willChg = (row < rawWillChange.size()) ? rawWillChange[row] : false;
        const bool stickyKeep = hasEditTriage &&
                                m_stickyIds.contains(static_cast<uint64_t>(row + 1)) &&
                                m_filter.acceptsAttributes(files[row]);
        if (stickyKeep || m_filter.accepts(files[row], willChg)) {
            m_visibleRows.push_back(row);
        }
    }
}

int FileViewFilterSort::filteredOutCount(size_t totalFiles) const noexcept {
    if (m_filter.isNoop()) return 0;
    return static_cast<int>(totalFiles - m_visibleRows.size());
}

std::vector<std::string> FileViewFilterSort::camerasPresent(const std::vector<MediaFile>& files) {
    std::unordered_set<std::string> seen;
    for (const MediaFile& file : files) {
        const std::string camera = FileFilter::cameraOf(file);
        if (!camera.empty()) seen.insert(camera);
    }
    std::vector<std::string> cameras(seen.begin(), seen.end());
    std::sort(cameras.begin(), cameras.end(), [](const std::string& a, const std::string& b) {
        return toLowerUtf8(a) < toLowerUtf8(b);
    });
    return cameras;
}

}  // namespace ege
