#include "ui/EditHistoryController.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "ui/FileGridModel.h"
#include "ui/GeoController.h"

namespace ege {

EditHistoryController::EditHistoryController()
    : m_undoStack(200, 400) {
    m_undoStack.onStackChanged.connect([this]() { onStackChanged.emit(); });
}

bool EditHistoryController::sameDate(const DateChange& a, const DateChange& b) {
    return a.mode == b.mode &&
           a.days == b.days && a.hours == b.hours && a.minutes == b.minutes && a.seconds == b.seconds &&
           a.date == b.date && a.time == b.time &&
           a.applyDate == b.applyDate && a.applyTime == b.applyTime &&
           a.useFilenameFallbackTime == b.useFilenameFallbackTime &&
           a.filenameFallbackTime == b.filenameFallbackTime &&
           a.incrementSeconds == b.incrementSeconds &&
           a.setFileModified == b.setFileModified && a.setFileCreated == b.setFileCreated;
}

bool EditHistoryController::sameMetadata(const MetadataChange& a, const MetadataChange& b) {
    return a.copyright == b.copyright && a.creator == b.creator &&
           a.credit == b.credit && a.caption == b.caption &&
           a.keywords == b.keywords && a.timeZoneOffset == b.timeZoneOffset &&
           a.exifOrientation == b.exifOrientation;
}

bool EditHistoryController::samePrivacy(const PrivacyChange& a, const PrivacyChange& b) {
    return a.stripAll == b.stripAll && a.stripCameraIdentity == b.stripCameraIdentity &&
           a.stripGps == b.stripGps && a.keepDates == b.keepDates;
}

bool EditHistoryController::sameWatermark(const WatermarkRenderer::Options& a,
                                          const WatermarkRenderer::Options& b) {
    return a.enabled == b.enabled && a.text == b.text && a.position == b.position &&
           a.sizePercent == b.sizePercent && std::abs(a.opacity - b.opacity) < 1e-6 &&
           a.color.r == b.color.r && a.color.g == b.color.g &&
           a.color.b == b.color.b && a.color.a == b.color.a &&
           a.dropShadow == b.dropShadow;
}

bool EditHistoryController::sameGeo(const GeoChange& a, const GeoChange& b) {
    return a.mode == b.mode && a.trackFile == b.trackFile &&
           a.manualPosition.latitude == b.manualPosition.latitude &&
           a.manualPosition.longitude == b.manualPosition.longitude &&
           a.manualPosition.isValid() == b.manualPosition.isValid() &&
           a.maxInterpolationSecs == b.maxInterpolationSecs &&
           a.maxExtrapolationSecs == b.maxExtrapolationSecs &&
           a.unlimitedTimeWindow == b.unlimitedTimeWindow;
}

bool EditHistoryController::sameEditState(const FileEditState& a, const FileEditState& b) {
    return sameDate(a.date, b.date) && a.dateGroupId == b.dateGroupId &&
           a.renameMaskText == b.renameMaskText &&
           sameGeo(a.geo, b.geo) &&
           sameMetadata(a.metadata, b.metadata) &&
           samePrivacy(a.privacy, b.privacy) &&
           sameWatermark(a.watermark, b.watermark);
}

void EditHistoryController::record(FileGridModel& model,
                                   DraftBindings& drafts,
                                   std::string desc,
                                   uint64_t mergeId,
                                   const std::function<void()>& apply) {
    const auto beforeEdits = model.editStates();
    const auto beforeCustomOrder = model.customOrder();
    const FileSortOrder beforeSortOrder = model.sortOrder();
    const DateChange beforeDraftDate = drafts.draftDate;
    const GeoChange beforeDraftGeo = drafts.geo.draftGeo();
    const WatermarkRenderer::Options beforeDraftWm = drafts.draftWatermark;
    const uint64_t beforeGroupId = drafts.activeDateGroupId;
    const auto beforeTargets = drafts.lastDateTargetIds;

    apply();

    const auto& afterEdits = model.editStates();
    const auto afterCustomOrder = model.customOrder();
    const FileSortOrder afterSortOrder = model.sortOrder();
    const DateChange afterDraftDate = drafts.draftDate;
    const GeoChange afterDraftGeo = drafts.geo.draftGeo();
    const WatermarkRenderer::Options afterDraftWm = drafts.draftWatermark;
    const uint64_t afterGroupId = drafts.activeDateGroupId;
    const auto afterTargets = drafts.lastDateTargetIds;

    std::vector<std::pair<size_t, FileEditState>> beforePatch;
    std::vector<std::pair<size_t, FileEditState>> afterPatch;
    const size_t n = std::min(beforeEdits.size(), afterEdits.size());
    for (size_t i = 0; i < n; ++i) {
        if (!sameEditState(beforeEdits[i], afterEdits[i])) {
            beforePatch.emplace_back(i, beforeEdits[i]);
            afterPatch.emplace_back(i, afterEdits[i]);
        }
    }

    const bool draftsChanged =
        !sameDate(beforeDraftDate, afterDraftDate) ||
        !sameGeo(beforeDraftGeo, afterDraftGeo) ||
        !sameWatermark(beforeDraftWm, afterDraftWm);
    const bool orderChanged =
        (beforeSortOrder != afterSortOrder) || (beforeCustomOrder != afterCustomOrder);

    if (beforePatch.empty() && !draftsChanged && !orderChanged) {
        return;
    }

    FileGridModel* modelPtr = &model;
    DateChange* draftDatePtr = &drafts.draftDate;
    GeoController* geoPtr = &drafts.geo;
    WatermarkRenderer::Options* draftWmPtr = &drafts.draftWatermark;
    uint64_t* groupIdPtr = &drafts.activeDateGroupId;
    std::vector<uint64_t>* targetsPtr = &drafts.lastDateTargetIds;

    auto redoFn = [modelPtr, draftDatePtr, geoPtr, draftWmPtr, groupIdPtr, targetsPtr,
                   afterPatch = std::move(afterPatch),
                   afterDraftDate, afterDraftGeo, afterDraftWm, afterGroupId, afterTargets,
                   afterSortOrder, afterCustomOrder, orderChanged]() {
        *draftDatePtr = afterDraftDate;
        geoPtr->setDraftGeo(afterDraftGeo);
        *draftWmPtr = afterDraftWm;
        *groupIdPtr = afterGroupId;
        *targetsPtr = afterTargets;
        if (orderChanged) {
            modelPtr->restoreCustomOrder(afterSortOrder, afterCustomOrder);
        }
        if (!afterPatch.empty()) {
            modelPtr->applyEditPatch(afterPatch);
        }
    };

    auto undoFn = [modelPtr, draftDatePtr, geoPtr, draftWmPtr, groupIdPtr, targetsPtr,
                   beforePatch = std::move(beforePatch),
                   beforeDraftDate, beforeDraftGeo, beforeDraftWm, beforeGroupId, beforeTargets,
                   beforeSortOrder, beforeCustomOrder, orderChanged]() {
        *draftDatePtr = beforeDraftDate;
        geoPtr->setDraftGeo(beforeDraftGeo);
        *draftWmPtr = beforeDraftWm;
        *groupIdPtr = beforeGroupId;
        *targetsPtr = beforeTargets;
        if (orderChanged) {
            modelPtr->restoreCustomOrder(beforeSortOrder, beforeCustomOrder);
        }
        if (!beforePatch.empty()) {
            modelPtr->applyEditPatch(beforePatch);
        }
    };

    m_undoStack.push(
        std::make_unique<guik::LambdaCommand>(std::move(desc), std::move(redoFn), std::move(undoFn), mergeId),
        false);
    onHistoryApplied.emit();
}

bool EditHistoryController::undo() {
    if (!m_undoStack.undo()) return false;
    onHistoryApplied.emit();
    return true;
}

bool EditHistoryController::redo() {
    if (!m_undoStack.redo()) return false;
    onHistoryApplied.emit();
    return true;
}

bool EditHistoryController::jumpTo(size_t targetCursor) {
    if (!m_undoStack.jumpTo(targetCursor)) return false;
    onHistoryApplied.emit();
    return true;
}

void EditHistoryController::clear() {
    m_undoStack.clear();
}

}  // namespace ege
