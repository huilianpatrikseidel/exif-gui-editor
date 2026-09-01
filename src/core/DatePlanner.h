#pragma once
#include <QList>
#include "CoreLibExport.h"
#include "core/DateChange.h"
#include "core/MediaFile.h"

// Works out the target capture time for each file.
//
// This is what the grid previews and what TagRecipe writes - the same
// computation, run once. Nothing here touches the disk, so the preview cannot
// drift from the result.
class CORELIB_EXPORT DatePlanner {
public:
    struct Plan {
        QString path;
        QDateTime currentTime;
        QDateTime newTime;
        bool willChange = false;
        // Why this file is being left alone. Shown in the grid, so it has to
        // read as an explanation rather than an error code.
        QString skipReason;
    };

    // Files in grid order; `incrementSeconds` accumulates across that order,
    // counting only files that actually get a new time.
    static QList<Plan> plan(const QList<MediaFile>& files, const DateChange& change);
};
