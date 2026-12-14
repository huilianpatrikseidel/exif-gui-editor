#include "ui/SessionController.h"

#include <algorithm>

#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "exiftool/ExifToolLocator.h"
#include "ui/FileGridModel.h"

namespace ege {

SessionController::ExifToolInfo SessionController::probeExifTool(const std::string& configuredPath) {
    const ExifToolLocator::Result located = ExifToolLocator::locate(configuredPath);
    ExifToolInfo info;
    info.status = located.ok()
        ? arg1(tr("AppController", "ExifTool %1"), located.version)
        : tr("AppController", "ExifTool not found");
    info.tooltip = located.ok() ? located.executable : located.error;
    return info;
}

std::vector<std::string> SessionController::normalizeInputPaths(
    const std::vector<std::string>& rawPaths) {
    std::vector<std::string> cleaned;
    cleaned.reserve(rawPaths.size());
    for (const std::string& raw : rawPaths) {
        std::string p = trim(raw);
        if (p.size() >= 2 && p.front() == '"' && p.back() == '"') {
            p = p.substr(1, p.size() - 2);
        }
        const std::string local = localPathFromUrlOrPath(p);
        if (!local.empty()) cleaned.push_back(local);
    }
    return cleaned;
}

std::string SessionController::summaryText(const FileGridModel& model) {
    if (model.fileCount() == 0) {
        return tr("AppController", "No files loaded.");
    }

    std::string text = trn("AppController", "%n file(s)", model.fileCount()) +
                       " · " + formatDataSize(model.totalBytes(), 1);
    if (model.unsupportedCount() > 0) {
        text += " · " + trn("AppController", "%n cannot be written", model.unsupportedCount());
    }

    const int changeCount = model.plannedChangeCount();
    if (changeCount > 0) {
        text += "\n" + trn("AppController", "%n file(s) will change", changeCount) +
                " · " + formatDataSize(model.plannedBytes(), 1) +
                tr("AppController", " to rewrite");
    }
    return text;
}

std::string SessionController::statusText(const FileGridModel& model, size_t selectedCount) {
    if (model.isLoading()) return tr("AppController", "Reading metadata…");
    if (model.fileCount() > 0) {
        std::string text = trn("AppController", "%n file(s) loaded", model.fileCount());
        if (selectedCount >= 1) {
            text += "  •  " + trn("AppController", "%n selected", static_cast<int>(selectedCount));
        }
        return text;
    }
    return {};
}

std::string SessionController::filterStatus(const FileGridModel& model, const FileFilter& filter) {
    if (filter.isNoop()) return {};
    const int hidden = model.filteredOutCount();
    if (hidden == 0) return tr("AppController", "Every file matches.");
    const int shown = model.fileCount() - hidden;
    if (shown == 0) return tr("AppController", "No file matches. Nothing will be written.");
    return trn("AppController", "%n file(s) hidden.", hidden);
}

bool SessionController::buildCopyAttributeTargets(const FileGridModel& model,
                                                  uint64_t sourceId,
                                                  const std::vector<uint64_t>& activeTargets,
                                                  std::vector<uint64_t>& outTargets) {
    outTargets = activeTargets;
    if (outTargets.empty()) {
        const size_t n = model.visibleRowCount();
        outTargets.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            const uint64_t id = model.tileAtVisibleRow(i).id;
            if (id != sourceId && id != 0) outTargets.push_back(id);
        }
    } else {
        outTargets.erase(std::remove(outTargets.begin(), outTargets.end(), sourceId), outTargets.end());
    }
    return !outTargets.empty();
}

void SessionController::applyCopyAttributes(
    FileGridModel& model,
    uint64_t sourceId,
    const std::vector<uint64_t>& targets,
    const std::function<uint64_t(const std::vector<uint64_t>&, bool)>& allocateDateGroup,
    bool copyDate,
    bool copyGps,
    bool copyMetadata) {
    const MediaFile* srcFile = model.fileById(sourceId);
    if (!srcFile) return;

    const auto* srcEdit = model.editStateForId(sourceId);
    const std::optional<GeoPoint> effPos = model.effectivePositionForId(sourceId);
    const DateTime effTime = [&]() {
        if (srcEdit && srcEdit->date.mode == DateChange::Mode::Absolute && srcEdit->date.date.isValid()) {
            return DateTime(srcEdit->date.date,
                            srcEdit->date.time.isValid() ? srcEdit->date.time : Time(12, 0, 0),
                            TimeSpec::Local);
        }
        return srcFile->captureTime;
    }();

    if (copyDate && effTime.isValid()) {
        const auto local = effTime.toLocalTime();
        DateChange dc;
        dc.mode = DateChange::Mode::Absolute;
        dc.date = local.date;
        dc.time = local.time;
        dc.applyDate = true;
        dc.applyTime = true;
        const uint64_t gid = allocateDateGroup(targets, true);
        model.setDateChangeForTargets(dc, gid, targets);
    }
    if (copyGps && effPos && effPos->isValid()) {
        GeoChange gc;
        gc.mode = GeoChange::Mode::Manual;
        gc.manualPosition = *effPos;
        model.setGeoChangeForTargets(gc, targets);
    }
    if (copyMetadata) {
        MetadataChange md;
        if (srcEdit && !srcEdit->metadata.isNoop()) {
            md = srcEdit->metadata;
        } else {
            md.copyright = srcFile->copyright;
            md.creator = srcFile->creator;
            md.credit = srcFile->credit;
            md.caption = srcFile->caption;
            md.keywords = srcFile->keywords;
        }
        model.setMetadataChangeForTargets(md, targets);
    }
}

}  // namespace ege
