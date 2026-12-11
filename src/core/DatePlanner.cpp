#include "core/DatePlanner.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/FilenameDateParser.h"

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
            return parsed.dateTime;
        }
    }
    return {};
}

}  // namespace

std::vector<DatePlanner::Plan> DatePlanner::plan(const std::vector<MediaFile>& files,
                                                 const DateChange& change) {
    std::vector<Plan> plans;
    plans.reserve(files.size());

    int changedSoFar = 0;

    for (const MediaFile& file : files) {
        Plan entry;
        entry.path = file.path;
        entry.currentTime = file.captureTime;

        if (!file.isWritable()) {
            entry.skipReason = ege::tr("DatePlanner", "format cannot be written");
            plans.push_back(std::move(entry));
            continue;
        }
        if (!file.preflightProblem.empty()) {
            entry.skipReason = file.preflightProblem;
            plans.push_back(std::move(entry));
            continue;
        }
        if (change.isNoop()) {
            plans.push_back(std::move(entry));
            continue;
        }

        std::string skipReason;
        ege::DateTime target = targetFor(file, change, &skipReason);
        if (!target.isValid()) {
            entry.skipReason = std::move(skipReason);
            plans.push_back(std::move(entry));
            continue;
        }

        if (change.incrementSeconds != 0) {
            target = target.addSecs(static_cast<int64_t>(change.incrementSeconds) * changedSoFar);
        }

        entry.newTime = target;
        entry.willChange = (target != file.captureTime);
        if (!entry.willChange) {
            entry.skipReason = ege::tr("DatePlanner", "already at this date");
        } else {
            ++changedSoFar;
        }
        plans.push_back(std::move(entry));
    }

    return plans;
}
