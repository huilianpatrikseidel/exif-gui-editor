#include "ui/DateEditController.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/FilenameDateParser.h"
#include "ui/EditHistoryController.h"
#include "ui/FileEditState.h"
#include "ui/FileGridModel.h"

namespace ege {

DateEditController::DateEditController(FileGridModel& model,
                                       SelectedIdFn selectedIdFn,
                                       TargetsFn targetsFn,
                                       RecordFn recordFn)
    : m_model(model)
    , m_selectedIdFn(std::move(selectedIdFn))
    , m_targetsFn(std::move(targetsFn))
    , m_recordFn(std::move(recordFn)) {
    resetDraft();
}

void DateEditController::resetDraft() {
    m_draftDate = DateChange{};
    m_draftDate.date = Date::currentDate();
    m_draftDate.time = Time(12, 0, 0);
    m_activeDateGroupId = 0;
    m_lastDateTargetIds.clear();
}

DateChange DateEditController::dateChange() const {
    auto [dc, mixed] = inspectEditField(
        &m_model, m_selectedIdFn(), m_draftDate,
        [](const FileEditState& s) { return s.date; },
        EditHistoryController::sameDate);
    if (!mixed && dc.mode == DateChange::Mode::None && !dc.date.isValid()) {
        dc.date = m_draftDate.date;
        dc.time = m_draftDate.time;
    }
    return dc;
}

bool DateEditController::dateMixed() const {
    return inspectEditField(
        &m_model, m_selectedIdFn(), m_draftDate,
        [](const FileEditState& s) { return s.date; },
        EditHistoryController::sameDate).second;
}

uint64_t DateEditController::allocateDateGroupId(const std::vector<uint64_t>& targets, bool forceNew) {
    if (forceNew || m_activeDateGroupId == 0 || targets != m_lastDateTargetIds) {
        m_activeDateGroupId = m_nextDateGroupId++;
        m_lastDateTargetIds = targets;
    }
    return m_activeDateGroupId;
}

void DateEditController::setDateChangeForTargets(const DateChange& change,
                                                 const std::vector<uint64_t>& targetIds) {
    m_recordFn(tr("History", "Change date & time"), 0, [this, change, targetIds]() {
        if (change.date.isValid()) m_draftDate.date = change.date;
        if (change.time.isValid()) m_draftDate.time = change.time;
        const uint64_t gid = allocateDateGroupId(targetIds, change.mode == DateChange::Mode::None);
        m_model.setDateChangeForTargets(change, gid, targetIds);
    });
}

void DateEditController::setDateChange(const DateChange& change) {
    setDateChangeForTargets(change, m_targetsFn());
}

void DateEditController::setDateMode(DateChange::Mode mode) {
    DateChange dc = dateChange();
    if (!dateMixed() && dc.mode == mode) return;
    const auto targets = m_targetsFn();

    std::string desc = tr("History", "Change date mode");
    if (mode == DateChange::Mode::None) desc = tr("History", "Clear date & time edit");

    m_recordFn(std::move(desc), 0, [this, dc, mode, targets]() {
        const uint64_t gid = allocateDateGroupId(targets, mode == DateChange::Mode::None);
        if (dc.mode == DateChange::Mode::FromFilename && mode == DateChange::Mode::Absolute) {
            m_model.mutateDateChangesForTargets(
                gid, targets,
                [&](size_t, const MediaFile& file, DateChange& rowDc) {
                    const auto dt = filenameDateTimeForFile(file, rowDc);
                    rowDc.mode = DateChange::Mode::Absolute;
                    if (dt) {
                        const auto local = dt->toLocalTime();
                        rowDc.date = local.date;
                        rowDc.time = local.time;
                    } else {
                        if (!rowDc.date.isValid()) rowDc.date = m_draftDate.date;
                        if (!rowDc.time.isValid()) rowDc.time = m_draftDate.time;
                    }
                    rowDc.applyDate = true;
                    rowDc.applyTime = true;
                    return true;
                });
            return;
        }
        m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile&, DateChange& rowDc) {
                rowDc.mode = mode;
                if (!rowDc.date.isValid()) rowDc.date = m_draftDate.date;
                if (!rowDc.time.isValid()) rowDc.time = m_draftDate.time;
                return true;
            });
    });
}

void DateEditController::setDateShift(int days, int hours, int minutes, int seconds) {
    DateChange dc = dateChange();
    if (!dateMixed() && dc.days == days && dc.hours == hours &&
        dc.minutes == minutes && dc.seconds == seconds) return;
    dc.days = days;
    dc.hours = hours;
    dc.minutes = minutes;
    dc.seconds = seconds;
    const auto targets = m_targetsFn();
    m_recordFn(tr("History", "Adjust date shift"), kMergeDateShift, [this, dc, targets]() {
        const uint64_t gid = allocateDateGroupId(targets);
        m_model.setDateChangeForTargets(dc, gid, targets);
    });
}

void DateEditController::setDateAbsolute(Date date, Time time, bool applyDate, bool applyTime) {
    DateChange dc = dateChange();
    dc.date = date;
    dc.time = time;
    dc.applyDate = applyDate;
    dc.applyTime = applyTime;
    setDateChange(dc);
}

void DateEditController::setDateAbsoluteDate(Date date) {
    const auto targets = m_targetsFn();
    m_recordFn(tr("History", "Set date"), 0, [this, date, targets]() {
        if (date.isValid()) m_draftDate.date = date;
        const uint64_t gid = allocateDateGroupId(targets);
        m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile&, DateChange& rowDc) {
                rowDc.date = date;
                return true;
            });
    });
}

void DateEditController::setDateAbsoluteTime(Time time) {
    const auto targets = m_targetsFn();
    m_recordFn(tr("History", "Set time"), 0, [this, time, targets]() {
        if (time.isValid()) m_draftDate.time = time;
        const uint64_t gid = allocateDateGroupId(targets);
        m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile&, DateChange& rowDc) {
                rowDc.time = time;
                return true;
            });
    });
}

void DateEditController::setDateAbsoluteFlags(bool applyDate, bool applyTime) {
    const auto targets = m_targetsFn();
    m_recordFn(tr("History", "Toggle date/time fields"), 0, [this, applyDate, applyTime, targets]() {
        m_draftDate.applyDate = applyDate;
        m_draftDate.applyTime = applyTime;
        const uint64_t gid = allocateDateGroupId(targets);
        m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile&, DateChange& rowDc) {
                rowDc.applyDate = applyDate;
                rowDc.applyTime = applyTime;
                return true;
            });
    });
}

void DateEditController::setDateFilenameFallbackTime(bool enabled, Time time) {
    const auto targets = m_targetsFn();
    m_recordFn(tr("History", "Change filename fallback time"), 0, [this, enabled, time, targets]() {
        m_draftDate.useFilenameFallbackTime = enabled;
        if (time.isValid()) m_draftDate.filenameFallbackTime = time;
        const uint64_t gid = allocateDateGroupId(targets);
        m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile&, DateChange& rowDc) {
                rowDc.useFilenameFallbackTime = enabled;
                if (time.isValid()) rowDc.filenameFallbackTime = time;
                return true;
            });
    });
}

std::optional<DateTime> DateEditController::filenameDateTimeForFile(const MediaFile& file,
                                                                    const DateChange& dc) const {
    const auto parsed = FilenameDateParser::parse(fileNameOf(file.path));
    if (!parsed.ok()) return std::nullopt;
    if (parsed.hasTime) return parsed.dateTime;
    const auto local = parsed.dateTime.toLocalTime();
    Time t = local.time;
    if (dc.useFilenameFallbackTime && dc.filenameFallbackTime.isValid()) {
        t = dc.filenameFallbackTime;
    } else if (dc.time.isValid()) {
        t = dc.time;
    } else if (m_draftDate.time.isValid()) {
        t = m_draftDate.time;
    }
    return DateTime(local.date, t, TimeSpec::Local);
}

bool DateEditController::hasFilenameDateInTargets() const {
    const auto& targets = m_targetsFn();
    if (targets.empty()) {
        const size_t n = m_model.visibleRowCount();
        for (size_t i = 0; i < n; ++i) {
            const MediaFile* f = m_model.fileById(m_model.tileAtVisibleRow(i).id);
            if (f && FilenameDateParser::parse(fileNameOf(f->path)).ok()) return true;
        }
        return false;
    }
    for (uint64_t id : targets) {
        const MediaFile* f = m_model.fileById(id);
        if (f && FilenameDateParser::parse(fileNameOf(f->path)).ok()) return true;
    }
    return false;
}

bool DateEditController::applyFilenameDateToAbsolute() {
    const DateChange baseDc = dateChange();
    const auto targets = m_targetsFn();
    size_t mutated = 0;
    m_recordFn(tr("History", "Apply filename dates"), 0, [&]() {
        const uint64_t gid = allocateDateGroupId(targets);
        mutated = m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile& file, DateChange& rowDc) {
                DateChange ref = rowDc;
                if (!ref.time.isValid()) ref.time = baseDc.time;
                if (!ref.useFilenameFallbackTime && baseDc.useFilenameFallbackTime) {
                    ref.useFilenameFallbackTime = true;
                    ref.filenameFallbackTime = baseDc.filenameFallbackTime;
                }
                const auto dt = filenameDateTimeForFile(file, ref);
                if (!dt) return false;
                const auto local = dt->toLocalTime();
                rowDc.mode = DateChange::Mode::Absolute;
                rowDc.date = local.date;
                rowDc.time = local.time;
                rowDc.applyDate = true;
                return true;
            });
    });
    return mutated > 0;
}

void DateEditController::setDateIncrementSeconds(int seconds) {
    const auto targets = m_targetsFn();
    m_recordFn(tr("History", "Set date increment"), kMergeDateIncrement, [this, seconds, targets]() {
        m_draftDate.incrementSeconds = seconds;
        const uint64_t gid = allocateDateGroupId(targets);
        m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile&, DateChange& rowDc) {
                rowDc.incrementSeconds = seconds;
                return true;
            });
    });
}

void DateEditController::setDateFileTimestamps(bool setModified, bool setCreated) {
    const auto targets = m_targetsFn();
    m_recordFn(tr("History", "Toggle file timestamps"), 0, [this, setModified, setCreated, targets]() {
        m_draftDate.setFileModified = setModified;
        m_draftDate.setFileCreated = setCreated;
        const uint64_t gid = allocateDateGroupId(targets);
        m_model.mutateDateChangesForTargets(
            gid, targets,
            [&](size_t, const MediaFile&, DateChange& rowDc) {
                rowDc.setFileModified = setModified;
                rowDc.setFileCreated = setCreated;
                return true;
            });
    });
}

std::vector<std::string> DateEditController::knownFilenamePatterns() const {
    return FilenameDateParser::knownPatterns();
}

}  // namespace ege
