#pragma once
#include <QDateTime>
#include <QString>
#include <QStringList>
#include "CoreLibExport.h"

// Translates the original tool's filename mask into something ExifTool accepts.
//
// The mask mixes two vocabularies, which is why it needs translating at all:
//
//   %Y-%m-%d %H-%M-%S - %%f%%-c.%%e
//   \_______________/   \_________/
//    date components     ExifTool's own tokens, escaped with %%
//
// The mask turns out to be *exactly* an ExifTool `-d` date format, which is how
// the original tool uses it: `-d "<mask>"` together with `-FileName<CreateDate`
// renames from the date, and `%%f` is ExifTool's own escape for `%f`.
//
// An earlier version of this class substituted the date in C++ and emitted
// `-FileName<2026-08-30 - %f.%e`. ExifTool answered
// `Invalid tag name ... Use '=' not '<' to assign a tag value` and renamed
// nothing: without a `$` reference, the right-hand side of `<` is read as a tag
// name. The mask is therefore passed through untouched.
//
// The C++ substitution survives for preview() alone, because the grid has to
// show the resulting name before anything runs.
class CORELIB_EXPORT RenameMask {
public:
    explicit RenameMask(const QString& mask = defaultMask());

    // What EXIF Date Changer ships with.
    static QString defaultMask();

    bool isValid() const { return m_error.isEmpty(); }
    QString error() const { return m_error; }
    QString mask() const { return m_mask; }

    // The mask, verbatim, for ExifTool's -d option.
    QString dateFormat() const { return m_mask; }

    // What the file will be called, for the grid. %-c expands to nothing, since
    // a collision number cannot be known without looking at the destination.
    QString preview(const QDateTime& when, const QString& originalFileName) const;

    // Human-readable list for the UI, e.g. "%Y — year".
    static QStringList describeTokens();

private:
    QString substituteDates(const QDateTime& when) const;

    QString m_mask;
    QString m_error;
};
