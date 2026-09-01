#pragma once
#include <QDateTime>
#include <QString>
#include <QStringList>
#include "CoreLibExport.h"

// Recovers a capture time from a filename.
//
// The patterns here are the ones in the library this app was written for -
// Samsung, WhatsApp, Pixel and screenshot naming - rather than a generic
// date-finder. That is deliberate: a loose parser will happily read "2020" out
// of "IMG_2020.jpg" and confidently set every photo to the first of January.
class CORELIB_EXPORT FilenameDateParser {
public:
    struct Result {
        QDateTime dateTime;
        QString pattern;        // which rule matched, for the preview
        bool hasTime = false;   // false when the name carried only a date

        bool ok() const { return dateTime.isValid(); }
    };

    // Takes the file name, not the full path: a folder called "2023-06-24"
    // must not decide the date of everything inside it.
    static Result parse(const QString& fileName);

    // Human-readable descriptions, for the UI to list what it understands.
    static QStringList knownPatterns();
};
