#include "ui/FileViewFilterSort.h"

#include <algorithm>
#include <unordered_set>

#include "common/Utf8.h"

namespace ege {

void FileViewFilterSort::rebuild(const std::vector<MediaFile>& files,
                                 const std::vector<FileEditState>& edits,
                                 const std::vector<DatePlanner::Plan>& plans) {
    m_visibleRows.clear();
    m_visibleRows.reserve(files.size());
    for (size_t row = 0; row < files.size(); ++row) {
        if (m_filter.accepts(files[row])) {
            m_visibleRows.push_back(row);
        }
    }
    if (m_sortOrder.field == FileSortOrder::Field::Path && m_sortOrder.ascending) {
        return;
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

    std::stable_sort(m_visibleRows.begin(), m_visibleRows.end(), [&](size_t a, size_t b) {
        int cmp = 0;
        switch (m_sortOrder.field) {
            case FileSortOrder::Field::Path:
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
