#include "FileFilter.h"

QString FileFilter::cameraOf(const MediaFile& file) {
    // Cameras repeat the make inside the model constantly - "Canon" plus
    // "Canon EOS 7D" reads as "Canon Canon EOS 7D" if simply joined.
    const QString make = file.cameraMake.trimmed();
    const QString model = file.cameraModel.trimmed();
    if (make.isEmpty()) return model;
    if (model.isEmpty()) return make;
    if (model.startsWith(make, Qt::CaseInsensitive)) return model;
    return make + " " + model;
}

bool FileFilter::accepts(const MediaFile& file) const {
    switch (kinds) {
        case Kinds::PhotosOnly:
            if (file.kind != MediaFile::Kind::Photo) return false;
            break;
        case Kinds::VideosOnly:
            if (file.kind != MediaFile::Kind::Video) return false;
            break;
        case Kinds::Everything:
            break;
    }

    if (!camera.isEmpty() && cameraOf(file) != camera) return false;

    if (!nameContains.isEmpty() &&
        !file.fileName().contains(nameContains, Qt::CaseInsensitive)) {
        return false;
    }

    if (from.isValid() || to.isValid()) {
        // A file with no date cannot satisfy a date range. Excluding it is the
        // honest answer: including it would put files of unknown date into a
        // batch the user restricted precisely to avoid them.
        if (!file.captureTime.isValid()) return false;
        const QDate when = file.captureTime.date();
        if (from.isValid() && when < from) return false;
        if (to.isValid() && when > to) return false;
    }

    return true;
}
