#include "core/FileFilter.h"

#include "common/Utf8.h"

std::string FileFilter::cameraOf(const MediaFile& file) {
    const std::string make = ege::trim(file.cameraMake);
    const std::string model = ege::trim(file.cameraModel);
    if (make.empty()) return model;
    if (model.empty()) return make;
    if (ege::startsWithIgnoreCase(model, make)) return model;
    return make + " " + model;
}

bool FileFilter::acceptsAttributes(const MediaFile& file) const {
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

    switch (gps) {
        case GpsFilter::WithGps:
            if (!file.position.isValid()) return false;
            break;
        case GpsFilter::MissingGps:
            if (file.position.isValid()) return false;
            break;
        case GpsFilter::Everything:
            break;
    }

    if (!camera.empty() && cameraOf(file) != camera) return false;

    if (!nameContains.empty() &&
        !ege::containsIgnoreCase(file.fileName(), nameContains)) {
        return false;
    }

    if (from.isValid() || to.isValid()) {
        if (!file.captureTime.isValid()) return false;
        const ege::Date when = file.captureTime.toLocalTime().date;
        if (from.isValid() && when < from) return false;
        if (to.isValid() && when > to) return false;
    }

    return true;
}

bool FileFilter::accepts(const MediaFile& file, bool rowWillChange) const {
    if (!acceptsAttributes(file)) return false;

    switch (editStatus) {
        case EditStatusFilter::ModifiedOnly:
            if (!rowWillChange) return false;
            break;
        case EditStatusFilter::UnchangedOnly:
            if (rowWillChange) return false;
            break;
        case EditStatusFilter::Everything:
            break;
    }

    return true;
}
