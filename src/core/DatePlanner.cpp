#include "core/DatePlanner.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/FilenameDateParser.h"

#include <unordered_map>

namespace {

ege::DateTime targetFor(const MediaFile& file, const DateChange& change, std::string* skipReason) {
    switch (change.mode) {
        case DateChange::Mode::None:
            return {};

        case DateChange::Mode::Shift: {
            if (!file.captureTime.isValid()) {
                *skipReason = ege::tr("DatePlanner", "no date to shift from");
                return {};
            }
            return change.shifted(file.captureTime);
        }

        case DateChange::Mode::Absolute: {
            ege::Date date = change.date;
            ege::Time time = change.time;

            if (!change.applyDate) {
                if (!file.captureTime.isValid()) {
                    *skipReason = ege::tr("DatePlanner", "no existing date to keep");
                    return {};
                }
                date = file.captureTime.toLocalTime().date;
            }
            if (!change.applyTime) {
                if (!file.captureTime.isValid()) {
                    *skipReason = ege::tr("DatePlanner", "no existing time to keep");
                    return {};
                }
                time = file.captureTime.toLocalTime().time;
            }
            if (!date.isValid() || !time.isValid()) return {};
            return ege::DateTime(date, time, ege::TimeSpec::Local);
        }

        case DateChange::Mode::FromFilename: {
            const FilenameDateParser::Result parsed =
                FilenameDateParser::parse(ege::fileNameOf(file.path));
            if (!parsed.ok()) {
                *skipReason = ege::tr("DatePlanner", "no date in the filename");
                return {};
            }
            if (!parsed.hasTime && change.useFilenameFallbackTime && change.filenameFallbackTime.isValid()) {
                return ege::DateTime(parsed.dateTime.toLocalTime().date,
                                     change.filenameFallbackTime,
                                     ege::TimeSpec::Local);
            }
            return parsed.dateTime;
        }
    }
    return {};
}

DatePlanner::Plan planSingleFile(const MediaFile& file,
                                     const DateChange& change,
                                     int changedSoFar) {
    DatePlanner::Plan entry;
    entry.path = file.path;
    entry.currentTime = file.captureTime;

    if (!file.isWritable()) {
        entry.skipReason = ege::tr("DatePlanner", "format cannot be written");
        return entry;
    }
    if (!file.preflightProblem.empty()) {
        entry.skipReason = file.preflightProblem;
        return entry;
    }
    if (change.isNoop()) {
        return entry;
    }

    std::string skipReason;
    ege::DateTime target = targetFor(file, change, &skipReason);
    if (!target.isValid()) {
        entry.skipReason = std::move(skipReason);
        return entry;
    }

    if (change.incrementSeconds != 0) {
        target = target.addSecs(static_cast<int64_t>(change.incrementSeconds) * changedSoFar);
    }

    entry.newTime = target;
    entry.willChange = (target != file.captureTime);
    if (!entry.willChange) {
        entry.skipReason = ege::tr("DatePlanner", "already at this date");
    }
    return entry;
}

}  // namespace

std::vector<DatePlanner::Plan> DatePlanner::plan(const std::vector<MediaFile>& files,
                                                 const DateChange& change) {
    std::vector<Plan> plans;
    plans.reserve(files.size());

    int changedSoFar = 0;
    for (const MediaFile& file : files) {
        Plan entry = planSingleFile(file, change, changedSoFar);
        if (entry.willChange) ++changedSoFar;
        plans.push_back(std::move(entry));
    }
    return plans;
}

std::vector<DatePlanner::Plan> DatePlanner::planPerFile(const std::vector<MediaFile>& files,
                                                        const std::vector<DateChange>& changes,
                                                        const std::vector<uint64_t>& groupIds,
                                                        const std::vector<size_t>& orderedRows) {
    std::vector<Plan> plans(files.size());
    std::unordered_map<uint64_t, int> changedSoFarByGroup;
    const DateChange emptyChange;

    auto processRow = [&](size_t row) {
        const DateChange& change = (row < changes.size()) ? changes[row] : emptyChange;
        const uint64_t gid = (row < groupIds.size()) ? groupIds[row] : 0;
        int& seqCount = changedSoFarByGroup[gid];
        Plan entry = planSingleFile(files[row], change, seqCount);
        if (entry.willChange) ++seqCount;
        plans[row] = std::move(entry);
    };

    if (orderedRows.empty()) {
        for (size_t i = 0; i < files.size(); ++i) processRow(i);
        return plans;
    }

    std::vector<bool> visited(files.size(), false);
    for (size_t row : orderedRows) {
        if (row >= files.size() || visited[row]) continue;
        visited[row] = true;
        processRow(row);
    }
    for (size_t i = 0; i < files.size(); ++i) {
        if (!visited[i]) processRow(i);
    }
    return plans;
}
