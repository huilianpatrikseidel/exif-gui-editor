#include "DatePlanner.h"

#include <QCoreApplication>
#include <QFileInfo>

#include "core/FilenameDateParser.h"

namespace {

QDateTime targetFor(const MediaFile& file, const DateChange& change, QString* skipReason) {
    switch (change.mode) {
        case DateChange::Mode::None:
            return {};

        case DateChange::Mode::Shift: {
            if (!file.captureTime.isValid()) {
                // A shift is relative, so with nothing to shift there is no
                // sensible answer. Saying so beats inventing "now".
                *skipReason = QCoreApplication::translate(
                    "DatePlanner", "no date to shift from");
                return {};
            }
            return change.shifted(file.captureTime);
        }

        case DateChange::Mode::Absolute: {
            QDate date = change.date;
            QTime time = change.time;

            // Either half can be left to the file's own value, which is what the
            // two checkboxes in the original tool mean.
            if (!change.applyDate) {
                if (!file.captureTime.isValid()) {
                    *skipReason = QCoreApplication::translate(
                        "DatePlanner", "no existing date to keep");
                    return {};
                }
                date = file.captureTime.date();
            }
            if (!change.applyTime) {
                if (!file.captureTime.isValid()) {
                    *skipReason = QCoreApplication::translate(
                        "DatePlanner", "no existing time to keep");
                    return {};
                }
                time = file.captureTime.time();
            }
            if (!date.isValid() || !time.isValid()) return {};
            return QDateTime(date, time);
        }

        case DateChange::Mode::FromFilename: {
            const FilenameDateParser::Result parsed =
                FilenameDateParser::parse(QFileInfo(file.path).fileName());
            if (!parsed.ok()) {
                *skipReason = QCoreApplication::translate(
                    "DatePlanner", "no date in the filename");
                return {};
            }
            return parsed.dateTime;
        }
    }
    return {};
}

}  // namespace

QList<DatePlanner::Plan> DatePlanner::plan(const QList<MediaFile>& files,
                                           const DateChange& change) {
    QList<Plan> plans;
    plans.reserve(files.size());

    int changedSoFar = 0;

    for (const MediaFile& file : files) {
        Plan entry;
        entry.path = file.path;
        entry.currentTime = file.captureTime;

        if (!file.isWritable()) {
            entry.skipReason =
                QCoreApplication::translate("DatePlanner", "format cannot be written");
            plans.append(entry);
            continue;
        }
        if (!file.preflightProblem.isEmpty()) {
            // Pre-flight already decided this one is impossible; offering a new
            // date for it would promise something the batch cannot deliver.
            entry.skipReason = file.preflightProblem;
            plans.append(entry);
            continue;
        }
        if (change.isNoop()) {
            plans.append(entry);
            continue;
        }

        QString skipReason;
        QDateTime target = targetFor(file, change, &skipReason);
        if (!target.isValid()) {
            entry.skipReason = skipReason;
            plans.append(entry);
            continue;
        }

        // The increment counts changed files only. Counting skipped ones would
        // leave gaps in a sequence that is supposed to be contiguous.
        if (change.incrementSeconds != 0) {
            target = target.addSecs(static_cast<qint64>(change.incrementSeconds) *
                                    changedSoFar);
        }

        entry.newTime = target;
        entry.willChange = (target != file.captureTime);
        if (!entry.willChange) {
            entry.skipReason =
                QCoreApplication::translate("DatePlanner", "already at this date");
        } else {
            ++changedSoFar;
        }
        plans.append(entry);
    }

    return plans;
}
