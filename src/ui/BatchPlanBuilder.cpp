#include "ui/BatchPlanBuilder.h"

#include <algorithm>
#include <unordered_map>

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/FileUtils.h"
#include "geo/TrackLog.h"
#include "imaging/WatermarkRenderer.h"

namespace ege {

BatchPlanBuilder::GeoPlanOutput BatchPlanBuilder::computeGeo(
    const std::vector<MediaFile>& files,
    const std::vector<FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans,
    const std::vector<size_t>& visibleRows,
    const FileFilter& filter) {
    GeoPlanOutput out;
    out.results.reserve(files.size());

    auto effectiveTimeForRow = [&](size_t row, bool trustFileModifyDate) -> DateTime {
        if (row < plans.size() && plans[row].newTime.isValid()) {
            return plans[row].newTime;
        }
        if (files[row].captureTime.isValid() &&
            (trustFileModifyDate || files[row].captureTimeSource != "System:FileModifyDate")) {
            return files[row].captureTime;
        }
        return DateTime();
    };

    std::unordered_map<std::string, std::pair<std::vector<GeoPoint>, std::string>> trackCache;
    std::string neighbourErr;
    auto buildNeighbourAnchors = [&](bool trustFileModifyDate) {
        std::vector<GeoResolver::IndexedAnchor> anchors;
        for (size_t r = 0; r < files.size(); ++r) {
            const MediaFile& mf = files[r];
            const bool hasManual =
                (r < edits.size() && edits[r].geo.mode == GeoChange::Mode::Manual &&
                 edits[r].geo.manualPosition.isValid());
            GeoPoint anchor;
            if (hasManual) {
                anchor = edits[r].geo.manualPosition;
            } else if (mf.position.isValid()) {
                anchor = mf.position;
            } else {
                continue;
            }
            anchor.timestamp = effectiveTimeForRow(r, trustFileModifyDate);
            anchors.push_back(GeoResolver::IndexedAnchor{anchor, r});
        }
        if (anchors.empty() && neighbourErr.empty()) {
            neighbourErr = ege::tr("FileGridModel",
                                   "No file in this batch has a position to work from.");
        }
        return anchors;
    };
    bool builtUnlimitedAnchors = false;
    bool builtStrictAnchors = false;
    std::vector<GeoResolver::IndexedAnchor> unlimitedAnchors;
    std::vector<GeoResolver::IndexedAnchor> strictAnchors;
    auto ensureNeighbourAnchors = [&](bool unlimited) -> const std::vector<GeoResolver::IndexedAnchor>& {
        if (unlimited) {
            if (!builtUnlimitedAnchors) {
                builtUnlimitedAnchors = true;
                unlimitedAnchors = buildNeighbourAnchors(false);
            }
            return unlimitedAnchors;
        }
        if (!builtStrictAnchors) {
            builtStrictAnchors = true;
            strictAnchors = buildNeighbourAnchors(true);
        }
        return strictAnchors;
    };

    const FileEditState emptyEdit;
    std::string activeTrackPath;
    bool anyNeighbours = false;

    for (size_t row = 0; row < files.size(); ++row) {
        const MediaFile& file = files[row];
        const GeoChange& gc = (row < edits.size()) ? edits[row].geo : emptyEdit.geo;

        if (gc.isNoop() || !file.isWritable() || !file.preflightProblem.empty() || !filter.acceptsAttributes(file)) {
            out.results.push_back(GeoResolver::Result{});
            continue;
        }

        if (gc.mode == GeoChange::Mode::Manual) {
            GeoResolver::Result pinned;
            pinned.position = gc.manualPosition;
            pinned.interpolated = true;
            out.results.push_back(pinned);
            continue;
        }

        if (gc.mode == GeoChange::Mode::Neighbours) {
            anyNeighbours = true;
            if (file.position.isValid()) {
                out.results.push_back(GeoResolver::Result{});
                continue;
            }
            const auto& anchors = ensureNeighbourAnchors(gc.unlimitedTimeWindow);
            if (out.trackError.empty() && !neighbourErr.empty()) {
                out.trackError = neighbourErr;
            }
            if (anchors.empty()) {
                out.results.push_back(GeoResolver::Result{});
                continue;
            }
            const DateTime when = effectiveTimeForRow(row, !gc.unlimitedTimeWindow);
            GeoResolver::Options options;
            options.maxInterpolationSecs = gc.maxInterpolationSecs;
            options.maxExtrapolationSecs = gc.maxExtrapolationSecs;
            options.unlimitedTimeWindow = gc.unlimitedTimeWindow;
            out.results.push_back(GeoResolver::resolveIndexed(anchors, when, row, options));
            continue;
        }

        const DateTime when = effectiveTimeForRow(row, true);
        const std::vector<GeoPoint>* anchorsPtr = nullptr;
        if (gc.mode == GeoChange::Mode::TrackLog) {
            if (gc.trackFile.empty()) {
                out.results.push_back(GeoResolver::Result{});
                continue;
            }
            if (activeTrackPath.empty()) activeTrackPath = gc.trackFile;
            auto it = trackCache.find(gc.trackFile);
            if (it == trackCache.end()) {
                std::vector<GeoPoint> pts;
                std::string err;
                if (!TrackLog::canPreview(gc.trackFile)) {
                    err = ege::tr("FileGridModel",
                                  "This format cannot be previewed here, but ExifTool "
                                  "will still read it when writing.");
                } else {
                    pts = TrackLog::load(gc.trackFile, &err);
                }
                it = trackCache.emplace(gc.trackFile, std::make_pair(std::move(pts), std::move(err))).first;
            }
            if (out.trackError.empty() && !it->second.second.empty()) {
                out.trackError = it->second.second;
            }
            anchorsPtr = &it->second.first;
        }

        if (!anchorsPtr || anchorsPtr->empty() || file.position.isValid()) {
            out.results.push_back(GeoResolver::Result{});
            continue;
        }

        GeoResolver::Options options;
        options.maxInterpolationSecs = gc.maxInterpolationSecs;
        options.maxExtrapolationSecs = gc.maxExtrapolationSecs;
        options.unlimitedTimeWindow = false;
        out.results.push_back(GeoResolver::resolve(*anchorsPtr, when, options));
    }

    // Build visual route polyline for MapView (solid for GPX TrackLog, dashed for Neighbours).
    if (!activeTrackPath.empty()) {
        if (const auto it = trackCache.find(activeTrackPath); it != trackCache.end() && it->second.first.size() >= 2) {
            const auto& pts = it->second.first;
            const size_t step = std::max<size_t>(1, pts.size() / 400);
            for (size_t i = 0; i < pts.size(); i += step) {
                if (pts[i].isValid()) out.routePoints.push_back(pts[i]);
            }
            if (pts.back().isValid() && (out.routePoints.empty() ||
                out.routePoints.back().latitude != pts.back().latitude ||
                out.routePoints.back().longitude != pts.back().longitude)) {
                out.routePoints.push_back(pts.back());
            }
            out.routeDashed = false;
        }
    } else if (anyNeighbours) {
        struct OrderedPt {
            GeoPoint pt;
            size_t row = 0;
        };
        std::vector<OrderedPt> chain;
        for (size_t row : visibleRows) {
            if (row >= files.size()) continue;
            const bool isPending = (row < out.results.size() && out.results[row].ok());
            const bool isNeighbourTarget = (row < edits.size() && edits[row].geo.mode == GeoChange::Mode::Neighbours);
            if (!isPending && !isNeighbourTarget) continue;
            GeoPoint p = isPending ? out.results[row].position : files[row].position;
            if (!p.isValid()) continue;
            p.timestamp = effectiveTimeForRow(row, false);
            chain.push_back({p, row});
        }
        const bool allTimed = !chain.empty() && std::all_of(chain.begin(), chain.end(), [](const OrderedPt& o) {
            return o.pt.timestamp.isValid();
        });
        if (allTimed) {
            std::sort(chain.begin(), chain.end(), [](const OrderedPt& a, const OrderedPt& b) {
                if (a.pt.timestamp != b.pt.timestamp) return a.pt.timestamp < b.pt.timestamp;
                return a.row < b.row;
            });
        }
        out.routePoints.reserve(chain.size());
        for (const auto& c : chain) out.routePoints.push_back(c.pt);
        out.routeDashed = true;
    }

    return out;
}

BatchPlanBuilder::RenamePlanOutput BatchPlanBuilder::computeRenamePlans(
    const std::vector<MediaFile>& files,
    const std::vector<FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans,
    const std::vector<size_t>& orderedRows,
    const FileFilter& filter) {
    RenamePlanOutput out;
    out.newNames.resize(files.size());
    out.seqNumbers.assign(files.size(), 1);

    const FileEditState emptyEdit;
    size_t seqCounter = 0;
    std::vector<bool> visited(files.size(), false);

    auto processRow = [&](size_t row) {
        if (row >= files.size() || visited[row]) return;
        visited[row] = true;

        const MediaFile& file = files[row];
        const FileEditState& edit = (row < edits.size()) ? edits[row] : emptyEdit;
        const bool renaming = !edit.renameMaskText.empty() && edit.renameMask.isValid();
        if (!renaming || !file.isWritable() || !file.preflightProblem.empty() ||
            !filter.acceptsAttributes(file)) {
            return;
        }

        const DateTime when = (row < plans.size() && plans[row].newTime.isValid())
            ? plans[row].newTime
            : file.captureTime;
        if (edit.renameMask.requiresDate() && !when.isValid()) return;

        const size_t seqNum = ++seqCounter;
        out.seqNumbers[row] = seqNum;
        out.newNames[row] = edit.renameMask.preview(when, file.fileName(), seqNum);
    };

    for (size_t row : orderedRows) processRow(row);
    for (size_t row = 0; row < files.size(); ++row) processRow(row);
    return out;
}

bool BatchPlanBuilder::rowWillChange(
    size_t row,
    const std::vector<MediaFile>& files,
    const std::vector<FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans,
    const std::vector<GeoResolver::Result>& geoResults,
    const std::vector<std::string>& newNames,
    const FileFilter& filter) {
    if (row >= files.size()) return false;
    const MediaFile& file = files[row];
    if (!file.isWritable() || !file.preflightProblem.empty() || !filter.acceptsAttributes(file)) {
        return false;
    }

    const FileEditState emptyEdit;
    const FileEditState& edit = (row < edits.size()) ? edits[row] : emptyEdit;

    if (row < plans.size() && plans[row].willChange) return true;
    if (row < newNames.size() && !newNames[row].empty() && newNames[row] != file.fileName()) {
        return true;
    }
    if (edit.geo.mode == GeoChange::Mode::TrackLog && !edit.geo.trackFile.empty() &&
        !file.position.isValid() && !TrackLog::canPreview(edit.geo.trackFile)) {
        return true;
    }
    if (row < geoResults.size() && geoResults[row].ok()) return true;
    if (!edit.metadata.isNoop()) return true;
    if (!edit.privacy.isNoop()) return true;
    if (edit.watermark.enabled && WatermarkRenderer::isSupported(file.path)) return true;
    return false;
}

std::vector<BatchRunner::Item> BatchPlanBuilder::buildBatch(
    const std::vector<MediaFile>& files,
    const std::vector<FileEditState>& edits,
    const std::vector<DatePlanner::Plan>& plans,
    const std::vector<GeoResolver::Result>& geoResults,
    const std::vector<std::string>& newNames,
    const std::vector<size_t>& orderedRows,
    const std::vector<size_t>& seqNumbers,
    const FileFilter& filter,
    const TagRecipe::Options& options) {
    std::vector<BatchRunner::Item> items;
    const FileEditState emptyEdit;

    std::vector<size_t> iterOrder;
    iterOrder.reserve(files.size());
    std::vector<bool> seen(files.size(), false);
    for (size_t row : orderedRows) {
        if (row < files.size() && !seen[row]) {
            seen[row] = true;
            iterOrder.push_back(row);
        }
    }
    for (size_t row = 0; row < files.size(); ++row) {
        if (!seen[row]) iterOrder.push_back(row);
    }

    for (size_t row : iterOrder) {
        if (!rowWillChange(row, files, edits, plans, geoResults, newNames, filter)) continue;

        const MediaFile& file = files[row];
        const FileEditState& edit = (row < edits.size()) ? edits[row] : emptyEdit;
        const DatePlanner::Plan& plan = plans[row];
        const bool renaming = !edit.renameMaskText.empty() && edit.renameMask.isValid();

        TagRecipe::Options perFile = options;
        perFile.metadata = edit.metadata;
        perFile.privacy = edit.privacy;
        perFile.setFileModified = edit.date.setFileModified;
        perFile.setFileCreated = edit.date.setFileCreated;
        if (edit.geo.mode == GeoChange::Mode::TrackLog) {
            perFile.geoTrackFile = edit.geo.trackFile;
        }
        perFile.geoMaxInterpolationSecs = edit.geo.maxInterpolationSecs;
        perFile.geoMaxExtrapolationSecs = edit.geo.maxExtrapolationSecs;
        if (row < geoResults.size() && geoResults[row].ok()) {
            perFile.geoPosition = geoResults[row].position;
        }
        if (renaming) {
            const size_t seqNum = (row < seqNumbers.size()) ? seqNumbers[row] : 1;
            perFile.renameMask = edit.renameMask.exifToolDateFormat(seqNum);
            if (plan.newTime.isValid()) {
                perFile.renameSourceTag = "CreateDate";
            } else if (!file.captureTimeSource.empty()) {
                perFile.renameSourceTag = file.captureTimeSource;
            } else if (!edit.renameMask.requiresDate()) {
                perFile.renameSourceTag = "FileModifyDate";
            }
        }

        BatchRunner::Item item;
        item.path = file.path;
        item.sizeBytes = file.sizeBytes;

        const std::string finalName = (renaming && row < newNames.size()) ? newNames[row] : std::string{};
        const bool inPlace = options.destinationDirectory.empty();
        const bool shouldBackup = options.createBackup && inPlace && !options.writeToSidecar;

        const bool applyWm = !options.writeToSidecar && edit.watermark.enabled &&
                             WatermarkRenderer::isSupported(file.path);
        if (applyWm) {
            const DateTime dateForWm = plan.newTime.isValid() ? plan.newTime : file.captureTime;
            const std::string wmText = WatermarkRenderer::formatText(
                edit.watermark.text, dateForWm, edit.metadata.caption, edit.metadata.copyright, file.cameraModel);

            const bool hasDest = !options.destinationDirectory.empty();
            const std::string srcPath = file.path;

            if (hasDest) {
                const std::string destPath = ege::joinPath(options.destinationDirectory, file.fileName());
                item.preAction = [srcPath, destPath, wmOpts = edit.watermark, wmText](std::string* err) {
                    if (!WatermarkRenderer::applyToFile(srcPath, destPath, wmOpts, wmText)) {
                        if (err) *err = "Failed to render watermark to: " + destPath;
                        return false;
                    }
                    return true;
                };

                TagRecipe::Options wmRecipeOpts = perFile;
                wmRecipeOpts.destinationDirectory.clear();
                wmRecipeOpts.overwriteInPlace = false;
                wmRecipeOpts.copyTagsFromFile = srcPath;

                MediaFile destMediaFile = file;
                destMediaFile.path = destPath;
                item.command = TagRecipe::forFile(destMediaFile, plan.newTime, wmRecipeOpts);
            } else {
                const std::string tempPath = srcPath + ".ege_wm_tmp.jpg";

                item.cleanupAction = [tempPath]() {
                    if (ege::fileExists(tempPath)) ege::removeFile(tempPath);
                };

                if (shouldBackup) {
                    item.backupSourcePath = srcPath;
                }
                item.preAction = [srcPath, tempPath, wmOpts = edit.watermark, wmText](std::string* err) {
                    if (ege::fileExists(tempPath)) ege::removeFile(tempPath);
                    if (!WatermarkRenderer::applyToFile(srcPath, tempPath, wmOpts, wmText)) {
                        if (ege::fileExists(tempPath)) ege::removeFile(tempPath);
                        if (err) *err = "Failed to render watermark to temporary file.";
                        return false;
                    }
                    return true;
                };

                TagRecipe::Options wmRecipeOpts = perFile;
                wmRecipeOpts.destinationDirectory.clear();
                wmRecipeOpts.overwriteInPlace = false;
                wmRecipeOpts.copyTagsFromFile = srcPath;
                wmRecipeOpts.renameMask.clear();
                wmRecipeOpts.renameSourceTag.clear();

                MediaFile tempMediaFile = file;
                tempMediaFile.path = tempPath;
                item.command = TagRecipe::forFile(tempMediaFile, plan.newTime, wmRecipeOpts);

                const std::string finalPath = (!finalName.empty() && finalName != file.fileName())
                    ? ege::joinPath(ege::parentDirOf(srcPath), finalName)
                    : srcPath;

                item.postAction = [srcPath, tempPath, finalPath](std::string* err) {
                    if (!FileUtils::atomicReplaceFile(tempPath, srcPath, err)) return false;
                    if (finalPath != srcPath) {
                        return FileUtils::atomicReplaceFile(srcPath, finalPath, err);
                    }
                    return true;
                };
            }
        } else {
            item.command = TagRecipe::forFile(file, plan.newTime, perFile);
            if (shouldBackup) {
                item.backupSourcePath = file.path;
            }
            if (inPlace && !options.writeToSidecar) {
                item.activeTempPath = file.path + "_exiftool_tmp";
            }
        }

        // Atomic companion sidecar rename synchronization
        if (renaming && !finalName.empty() && finalName != file.fileName()) {
            const std::string targetDir = options.destinationDirectory.empty()
                ? ege::parentDirOf(file.path)
                : options.destinationDirectory;
            const std::string finalMediaPath = ege::joinPath(targetDir, finalName);
            const std::string srcPath = file.path;

            if (options.writeToSidecar) {
                const std::string oldSidecarPath = (file.hasSidecar && !file.sidecarPath.empty())
                    ? file.sidecarPath
                    : ege::joinPath(ege::parentDirOf(file.path),
                                    ege::completeBaseNameOf(file.path) + ".xmp");
                const std::string newSidecarName =
                    (file.hasSidecar && ege::endsWithIgnoreCase(file.sidecarPath, file.fileName() + ".xmp"))
                        ? (finalName + ".xmp")
                        : (ege::completeBaseNameOf(finalName) + ".xmp");
                const std::string newSidecarPath = ege::joinPath(targetDir, newSidecarName);

                auto existingPost = item.postAction;
                item.postAction = [existingPost, srcPath, finalMediaPath, oldSidecarPath, newSidecarPath](std::string* err) {
                    if (existingPost && !existingPost(err)) return false;
                    if (ege::fileExists(srcPath) && srcPath != finalMediaPath) {
                        if (!FileUtils::atomicReplaceFile(srcPath, finalMediaPath, err)) return false;
                    }
                    if (ege::fileExists(oldSidecarPath) && oldSidecarPath != newSidecarPath) {
                        if (!FileUtils::atomicReplaceFile(oldSidecarPath, newSidecarPath, err)) return false;
                    }
                    return true;
                };
            } else if (file.hasSidecar && !file.sidecarPath.empty()) {
                const std::string oldSidecarPath = file.sidecarPath;
                const std::string newSidecarName =
                    ege::endsWithIgnoreCase(oldSidecarPath, file.fileName() + ".xmp")
                        ? (finalName + ".xmp")
                        : (ege::completeBaseNameOf(finalName) + ".xmp");
                const std::string newSidecarPath = ege::joinPath(targetDir, newSidecarName);

                auto existingPost = item.postAction;
                item.postAction = [existingPost, oldSidecarPath, newSidecarPath,
                                   isCopy = !options.destinationDirectory.empty()](std::string* err) {
                    if (existingPost && !existingPost(err)) return false;
                    if (ege::fileExists(oldSidecarPath)) {
                        if (isCopy) {
                            if (!ege::copyFile(oldSidecarPath, newSidecarPath, true)) {
                                if (err) *err = "Failed to copy sidecar to: " + newSidecarPath;
                                return false;
                            }
                        } else {
                            if (!FileUtils::atomicReplaceFile(oldSidecarPath, newSidecarPath, err)) {
                                return false;
                            }
                        }
                    }
                    return true;
                };
            }
        }

        if (item.command.isEmpty() && !item.preAction) continue;
        items.push_back(std::move(item));
    }
    return items;
}

}  // namespace ege
