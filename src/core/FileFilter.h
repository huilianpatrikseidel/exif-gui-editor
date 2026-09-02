#pragma once
#include <QDate>
#include <QString>
#include "CoreLibExport.h"
#include "core/MediaFile.h"

// Narrows the batch: which of the loaded files the app should act on.
//
// Unlike the other change types this writes nothing. It decides what the grid
// shows and what buildBatch produces, and those two must agree - a file hidden
// by a filter that still got written would be the worst kind of surprise, so
// both ask this same object.
struct CORELIB_EXPORT FileFilter {
    enum class Kinds {
        Everything,
        PhotosOnly,
        VideosOnly,
    };

    Kinds kinds = Kinds::Everything;

    // Matched against "Make Model" as the grid shows it. Empty accepts every
    // camera, including files that name none.
    QString camera;

    // Inclusive, on the file's capture date. An invalid date is an open end.
    QDate from;
    QDate to;

    // Substring of the file name, case-insensitive. Empty accepts everything.
    QString nameContains;

    bool isNoop() const {
        return kinds == Kinds::Everything && camera.isEmpty() && !from.isValid() &&
               !to.isValid() && nameContains.isEmpty();
    }

    bool accepts(const MediaFile& file) const;

    // "Make Model", trimmed, as both the filter and the grid spell it. Empty
    // when the file names no camera - which is itself a value worth filtering
    // on, so the UI offers it explicitly rather than treating it as "any".
    static QString cameraOf(const MediaFile& file);
};
