#include "ui/FileTileProjector.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/BatchPlanBuilder.h"

namespace ege {

namespace {

std::string coordClusterKey(const GeoPoint& point) {
    return formatDouble(point.latitude, 5) + "," + formatDouble(point.longitude, 5);
}

FileGridModel::BadgeKind badgeKindFor(const MediaFile& file) {
    if (!file.error.empty()) return FileGridModel::ErrorBadge;
    if (!file.preflightProblem.empty()) return FileGridModel::BlockedBadge;
    switch (file.kind) {
        case MediaFile::Kind::Video:    return FileGridModel::VideoBadge;
        case MediaFile::Kind::ReadOnly: return FileGridModel::ReadOnlyBadge;
        default:                        return FileGridModel::NoBadge;
    }
}

std::string badgeFor(const MediaFile& file) {
    switch (badgeKindFor(file)) {
        case FileGridModel::ErrorBadge:    return tr("FileGridModel", "!");
        case FileGridModel::BlockedBadge:  return tr("FileGridModel", "BLOCKED");
        case FileGridModel::VideoBadge:    return tr("FileGridModel", "VIDEO");
        case FileGridModel::ReadOnlyBadge: return tr("FileGridModel", "READ-ONLY");
        default:                           return {};
    }
}

std::string describeCurrent(const MediaFile& file) {
    if (!file.captureTime.isValid()) {
        return arg1(tr("FileGridModel", "no date — %1"),
                    formatDataSize(file.sizeBytes, 1));
    }
    const std::string when = file.captureTime.toShortDisplayString();
    if (file.captureTimeSource == "System:FileModifyDate") {
        return arg1(tr("FileGridModel", "%1 (file date)"), when);
    }
    return when;
}

std::string secondaryTextFor(const MediaFile& file,
                             const DatePlanner::Plan& plan,
                             bool changeActive,
                             const std::string& newName) {
    if (!file.error.empty()) return file.error;
    if (!file.metadataLoaded) return tr("FileGridModel", "reading…");

    if (!newName.empty() && newName != file.fileName()) {
        return arg1(tr("FileGridModel", "→ %1"), newName);
    }
    if (changeActive && plan.willChange) {
        return arg1(tr("FileGridModel", "→ %1"), plan.newTime.toShortDisplayString());
    }
    if (changeActive && !plan.skipReason.empty()) {
        return arg1(tr("FileGridModel", "unchanged — %1"), plan.skipReason);
    }
    return describeCurrent(file);
}

}  // namespace

bool FileTileProjector::rowWillChange(const Context& ctx, size_t row) {
    return BatchPlanBuilder::rowWillChange(
        row, ctx.files, ctx.edits, ctx.plans, ctx.geoResults, ctx.newNames, ctx.filter);
}

GeoPoint FileTileProjector::placeAnchorFor(const Context& ctx, size_t row) {
    if (row >= ctx.files.size()) return {};
    if (row < ctx.geoResults.size() && ctx.geoResults[row].ok()) {
        return ctx.geoResults[row].position;
    }
    return ctx.files[row].position;
}

std::string FileTileProjector::placeNameFor(
    const std::unordered_map<std::string, GeoPlace>& places,
    const GeoPoint& point) {
    if (!point.isValid()) return {};
    const auto it = places.find(PlaceLookup::cacheKey(point));
    return (it != places.end()) ? it->second.displayName() : std::string{};
}

FileGridModel::TileViewData FileTileProjector::tileAtRow(const Context& ctx, size_t row) {
    FileGridModel::TileViewData td;
    if (row >= ctx.files.size()) return td;

    const MediaFile& file = ctx.files[row];
    const FileEditState emptyEdit;
    const FileEditState& edit = (row < ctx.edits.size()) ? ctx.edits[row] : emptyEdit;
    const DatePlanner::Plan& plan = (row < ctx.plans.size()) ? ctx.plans[row] : DatePlanner::Plan{};
    const bool changeActive = !edit.date.isNoop();
    const std::string& newName = (row < ctx.newNames.size()) ? ctx.newNames[row] : std::string{};

    td.id = static_cast<uint64_t>(row + 1);
    td.path = file.path;
    td.fileName = file.fileName();
    td.extUpper = toUpperAscii(extensionLowerOf(file.path));
    td.kind = file.kind;
    td.sizeBytes = file.sizeBytes;
    td.captureTime = file.captureTime;
    td.secondaryText = secondaryTextFor(file, plan, changeActive, newName);
    td.badge = badgeFor(file);
    td.badgeKind = badgeKindFor(file);
    td.errorText = file.error;
    td.hasPosition = file.position.isValid();
    td.metadataLoaded = file.metadataLoaded;
    td.willChange = rowWillChange(ctx, row);
    td.secondaryChanged = (!newName.empty() && newName != td.fileName) || (changeActive && plan.willChange);
    td.newFileName = newName;
    td.pendingGeo = row < ctx.geoResults.size() && ctx.geoResults[row].ok();
    td.filteredOut = !ctx.filter.accepts(file, td.willChange);
    td.hasSidecar = file.hasSidecar;
    td.sidecarPath = file.sidecarPath;

    const GeoPoint anchor = placeAnchorFor(ctx, row);
    if (anchor.isValid()) {
        if (const auto it = ctx.places.find(PlaceLookup::cacheKey(anchor)); it != ctx.places.end()) {
            td.place = it->second.shortName();
        }
    }

    if (row < ctx.geoResults.size() && ctx.geoResults[row].ok()) {
        const GeoResolver::Result& geo = ctx.geoResults[row];
        td.geoText = geo.interpolated
            ? arg1(tr("FileGridModel", "to %1"), geo.position.toDisplayString())
            : arg1(tr("FileGridModel", "to %1 (nearest fix)"), geo.position.toDisplayString());
    } else if (file.position.isValid()) {
        const std::string coords = file.position.toDisplayString();
        const std::string name = placeNameFor(ctx.places, file.position);
        td.geoText = name.empty()
            ? coords
            : arg2(tr("FileGridModel", "%1 — %2"), name, coords);
    } else if (row < ctx.geoResults.size()) {
        td.geoText = ctx.geoResults[row].reason;
    }

    std::string tip = file.path;
    if (file.hasSidecar && !file.sidecarPath.empty()) {
        tip += "\n" + arg1(tr("FileGridModel", "Sidecar: %1"),
                           fileNameOf(file.sidecarPath));
    }
    if (!newName.empty() && newName != td.fileName) {
        tip += "\n\n" + arg1(tr("FileGridModel", "renamed to %1"), newName);
    }
    if (changeActive && plan.willChange) {
        const std::string oldStr = file.captureTime.isValid()
            ? file.captureTime.toLongDisplayString()
            : tr("FileGridModel", "no date");
        tip += "\n\n" + arg2(tr("FileGridModel", "%1  →  %2"),
                             oldStr, plan.newTime.toLongDisplayString());
    } else if (changeActive && !plan.skipReason.empty()) {
        tip += "\n\n" + arg1(tr("FileGridModel", "unchanged — %1"), plan.skipReason);
    }
    if (!td.geoText.empty()) {
        tip += "\n" + arg1(tr("FileTile", "Location: %1"), td.geoText);
    }
    td.tooltip = std::move(tip);

    return td;
}

std::vector<FileGridModel::ReviewRow> FileTileProjector::buildReviewRows(const Context& ctx) {
    std::vector<FileGridModel::ReviewRow> out;
    out.reserve(ctx.visibleRows.size());

    const FileEditState emptyEdit;
    for (size_t row : ctx.visibleRows) {
        if (row >= ctx.files.size()) continue;
        const MediaFile& f = ctx.files[row];
        const FileEditState& edit = (row < ctx.edits.size()) ? ctx.edits[row] : emptyEdit;
        const bool hasMeta = !edit.metadata.isNoop();
        const bool hasPriv = !edit.privacy.isNoop();
        const bool hasWm = edit.watermark.enabled && !edit.watermark.text.empty();

        FileGridModel::ReviewRow rr;
        rr.id = static_cast<uint64_t>(row + 1);
        rr.fileName = f.fileName();
        rr.blocked = !f.preflightProblem.empty() || !f.isWritable();
        rr.willChange = rowWillChange(ctx, row);

        const std::string newName = (row < ctx.newNames.size()) ? ctx.newNames[row] : std::string{};
        rr.targetFileName = (!newName.empty() && newName != rr.fileName) ? newName : "—";

        if (row < ctx.plans.size() && ctx.plans[row].willChange) {
            const std::string before = f.captureTime.isValid() ? f.captureTime.toShortDisplayString() : "—";
            rr.dateSummary = before + " → " + ctx.plans[row].newTime.toShortDisplayString();
        } else {
            rr.dateSummary = f.captureTime.isValid() ? f.captureTime.toShortDisplayString() : "—";
        }

        if (row < ctx.geoResults.size() && ctx.geoResults[row].ok()) {
            const auto& pt = ctx.geoResults[row].position;
            const std::string place = placeNameFor(ctx.places, pt);
            rr.geoSummary = "→ " + (place.empty() ? pt.toDisplayString() : place);
        } else if (edit.privacy.stripAll || edit.privacy.stripGps) {
            rr.geoSummary = f.position.isValid() ? tr("ExportWorkspace", "Remove GPS") : "—";
        } else if (f.position.isValid()) {
            const std::string place = placeNameFor(ctx.places, f.position);
            rr.geoSummary = place.empty() ? f.position.toDisplayString() : place;
        } else {
            rr.geoSummary = "—";
        }

        std::vector<std::string> extras;
        if (hasPriv) {
            extras.push_back(edit.privacy.stripAll ? tr("ExportWorkspace", "Strip all")
                                                   : tr("ExportWorkspace", "Privacy"));
        }
        if (hasMeta) extras.push_back(tr("ExportWorkspace", "Metadata"));
        if (hasWm && WatermarkRenderer::isSupported(f.path)) {
            extras.push_back(tr("ExportWorkspace", "Watermark"));
        }
        rr.extraSummary = extras.empty() ? "—" : join(extras, " · ");

        if (!f.preflightProblem.empty()) {
            rr.statusText = tr("ExportWorkspace", "Blocked");
        } else if (!f.isWritable()) {
            rr.statusText = tr("ExportWorkspace", "Read-only");
        } else if (rr.willChange) {
            rr.statusText = tr("ExportWorkspace", "Will write");
        } else {
            rr.statusText = tr("ExportWorkspace", "Unchanged");
        }

        out.push_back(std::move(rr));
    }
    return out;
}

std::vector<MapMarkerCluster> FileTileProjector::positionMarkers(const Context& ctx, int limit) {
    std::unordered_map<std::string, MapMarkerCluster> byKey;
    std::vector<std::string> order;
    std::unordered_map<std::string, std::string> placeKeyForCluster;

    for (size_t row = 0; row < ctx.files.size(); ++row) {
        const GeoPoint point = placeAnchorFor(ctx, row);
        if (!point.isValid()) continue;
        // Cluster only genuinely coincident coordinates (~1m), not city-level place lookup buckets.
        const std::string key = coordClusterKey(point);
        auto it = byKey.find(key);
        if (it == byKey.end()) {
            if (static_cast<int>(order.size()) >= limit) continue;
            MapMarkerCluster fresh;
            fresh.latitude = point.latitude;
            fresh.longitude = point.longitude;
            it = byKey.emplace(key, fresh).first;
            order.push_back(key);
            placeKeyForCluster[key] = PlaceLookup::cacheKey(point);
        }
        it->second.files += 1;
        if (!ctx.files[row].position.isValid()) it->second.pending = true;
    }

    std::vector<MapMarkerCluster> markers;
    markers.reserve(order.size());
    for (const std::string& key : order) {
        MapMarkerCluster cluster = byKey[key];
        const auto pkeyIt = placeKeyForCluster.find(key);
        if (pkeyIt != placeKeyForCluster.end()) {
            if (const auto pit = ctx.places.find(pkeyIt->second); pit != ctx.places.end()) {
                cluster.place = pit->second.shortName();
            }
        }
        markers.push_back(std::move(cluster));
    }
    return markers;
}

std::vector<uint64_t> FileTileProjector::visibleIdsAtPosition(
    const Context& ctx,
    double lat,
    double lon) {
    GeoPoint target;
    target.latitude = lat;
    target.longitude = lon;
    if (!target.isValid()) return {};
    const std::string wantKey = coordClusterKey(target);
    std::vector<uint64_t> ids;
    for (size_t row : ctx.visibleRows) {
        if (row >= ctx.files.size()) continue;
        const GeoPoint pt = placeAnchorFor(ctx, row);
        if (pt.isValid() && coordClusterKey(pt) == wantKey) {
            ids.push_back(static_cast<uint64_t>(row + 1));
        }
    }
    return ids;
}

bool FileTileProjector::hasAnyRelativePlannedDateChange(const Context& ctx) {
    for (size_t row = 0; row < ctx.files.size() && row < ctx.edits.size(); ++row) {
        if (rowWillChange(ctx, row) && ctx.edits[row].date.isRelative()) return true;
    }
    return false;
}

int FileTileProjector::pendingGeoCount(const std::vector<GeoResolver::Result>& geoResults) {
    int count = 0;
    for (const GeoResolver::Result& result : geoResults) {
        if (result.ok()) ++count;
    }
    return count;
}

int FileTileProjector::writableCount(const std::vector<MediaFile>& files) {
    int count = 0;
    for (const MediaFile& file : files) {
        if (file.isWritable()) ++count;
    }
    return count;
}

int FileTileProjector::plannedChangeCount(const Context& ctx) {
    int count = 0;
    for (size_t row = 0; row < ctx.files.size(); ++row) {
        if (rowWillChange(ctx, row)) ++count;
    }
    return count;
}

int FileTileProjector::plannedChangeAlreadyWrittenCount(const Context& ctx) {
    int count = 0;
    for (size_t row = 0; row < ctx.files.size(); ++row) {
        if (rowWillChange(ctx, row) && ctx.writtenThisSession.contains(ctx.files[row].path)) {
            ++count;
        }
    }
    return count;
}

int64_t FileTileProjector::totalBytes(const std::vector<MediaFile>& files) {
    int64_t total = 0;
    for (const MediaFile& file : files) total += file.sizeBytes;
    return total;
}

int64_t FileTileProjector::plannedBytes(const Context& ctx) {
    int64_t total = 0;
    for (size_t row = 0; row < ctx.files.size(); ++row) {
        if (rowWillChange(ctx, row)) total += ctx.files[row].sizeBytes;
    }
    return total;
}

}  // namespace ege
