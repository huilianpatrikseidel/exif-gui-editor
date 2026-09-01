#pragma once
#include <QList>
#include <QString>
#include "CoreLibExport.h"
#include "core/MediaFile.h"

// Decides, before anything is written, whether a file can be written at all.
//
// The original tool discovers this the hard way: it starts a batch and finds out
// halfway through a multi-gigabyte rewrite. Every check here reads only atom
// headers, so inspecting a 9.8 GB video costs a handful of seeks.
class CORELIB_EXPORT PreflightCheck {
public:
    enum class Verdict {
        Ok,
        Missing,                // vanished between the scan and now
        UnsupportedFormat,      // MKV, AVI, WMV - ExifTool reads but cannot write
        FragmentedContainer,    // moof/mfra/sidx/saio; WriteQuickTime refuses these
        OffsetPromotionNeeded,  // over 4 GB with 32-bit stco offsets
    };

    struct Result {
        Verdict verdict = Verdict::Ok;
        QString explanation;   // shown on the tile, so it has to read as a reason
        bool blocks() const { return verdict != Verdict::Ok; }
    };

    // Structural inspection of one file.
    static Result inspect(const MediaFile& file);

    struct SpaceCheck {
        bool ok = true;
        qint64 required = 0;
        qint64 available = 0;
        QString explanation;
    };

    // ExifTool rewrites through a temporary file. In place that means the peak
    // extra space is the largest single file, since they are processed one at a
    // time; writing to a destination folder it is the sum of all of them.
    static SpaceCheck checkSpace(const QList<MediaFile>& files,
                                 const QString& destinationDirectory);

    static QString describe(Verdict verdict);
};
