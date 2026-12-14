#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "common/DateTime.h"
#include "core/DateChange.h"
#include "core/MediaFile.h"
#include "ui/AppLibExport.h"

class FileGridModel;

namespace ege {

/// Cohesive controller handling Date & Time shift, absolute, and filename-parsing batch edits.
class APPLIB_EXPORT DateEditController {
public:
    using SelectedIdFn = std::function<uint64_t()>;
    using TargetsFn = std::function<const std::vector<uint64_t>&()>;
    using RecordFn = std::function<void(std::string desc, uint64_t mergeId, std::function<void()> apply)>;

    static constexpr uint64_t kMergeDateShift = 1;
    static constexpr uint64_t kMergeDateIncrement = 2;

    DateEditController(FileGridModel& model,
                       SelectedIdFn selectedIdFn,
                       TargetsFn targetsFn,
                       RecordFn recordFn);

    [[nodiscard]] DateChange dateChange() const;
    [[nodiscard]] bool dateMixed() const;

    void setDateChangeForTargets(const DateChange& change, const std::vector<uint64_t>& targetIds);
    void setDateChange(const DateChange& change);
    void setDateMode(DateChange::Mode mode);
    void setDateShift(int days, int hours, int minutes, int seconds);
    void setDateAbsolute(Date date, Time time, bool applyDate, bool applyTime);
    void setDateAbsoluteDate(Date date);
    void setDateAbsoluteTime(Time time);
    void setDateAbsoluteFlags(bool applyDate, bool applyTime);
    void setDateFilenameFallbackTime(bool enabled, Time time);
    void setDateIncrementSeconds(int seconds);
    void setDateFileTimestamps(bool setModified, bool setCreated);
    [[nodiscard]] bool hasFilenameDateInTargets() const;
    bool applyFilenameDateToAbsolute();
    [[nodiscard]] std::vector<std::string> knownFilenamePatterns() const;

    [[nodiscard]] uint64_t allocateDateGroupId(const std::vector<uint64_t>& targets, bool forceNew = false);
    void resetDraft();

    [[nodiscard]] DateChange& draftDate() noexcept { return m_draftDate; }
    [[nodiscard]] uint64_t& activeDateGroupId() noexcept { return m_activeDateGroupId; }
    [[nodiscard]] std::vector<uint64_t>& lastDateTargetIds() noexcept { return m_lastDateTargetIds; }

private:
    [[nodiscard]] std::optional<DateTime> filenameDateTimeForFile(const MediaFile& file,
                                                                  const DateChange& dc) const;

    FileGridModel& m_model;
    SelectedIdFn m_selectedIdFn;
    TargetsFn m_targetsFn;
    RecordFn m_recordFn;

    DateChange m_draftDate;
    uint64_t m_nextDateGroupId = 1;
    uint64_t m_activeDateGroupId = 0;
    std::vector<uint64_t> m_lastDateTargetIds;
};

}  // namespace ege
