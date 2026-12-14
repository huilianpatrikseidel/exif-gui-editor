#include "ui/ExportCoordinator.h"

#include <algorithm>

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/AppSettings.h"
#include "core/FileUtils.h"
#include "core/PreflightCheck.h"
#include "exiftool/ExifToolLocator.h"

namespace ege {

namespace {
constexpr const char* kExifToolTempSuffix = "_exiftool_tmp";
constexpr int64_t kWorthWatchingBytes = 10LL * 1024 * 1024;
constexpr int kProgressPollMs = 200;
}  // namespace

ExportCoordinator::ExportCoordinator(IUiDispatcher* dispatcher, FileGridModel& model)
    : m_model(model)
    , m_export(std::make_unique<ExportController>(dispatcher))
    , m_createBackup(AppSettings::instance().createBackup())
    , m_preserveFileModified(AppSettings::instance().preserveFileModified()) {
    m_export->onProgress.connect([this](int done, int total, const std::string& currentFile) {
        m_exportDone = done;
        m_exportTotal = total;
        m_exportCurrentPath = currentFile;
        m_exportCurrentFile = currentFile.empty() ? std::string{} : ege::fileNameOf(currentFile);
        m_exportCurrentSize = currentFile.empty() ? 0 : ege::fileSize(currentFile);
        m_exportSubPhase.clear();
        m_exportFileFraction = (m_exportCurrentSize >= kWorthWatchingBytes) ? 0.0 : -1.0;
        onExportChanged.emit();
    });

    m_export->onSubProgress.connect([this](const std::string& phase, double fraction) {
        m_exportSubPhase = phase;
        m_exportFileFraction = fraction;
        onExportChanged.emit();
    });

    m_export->onFileFinished.connect([this](const BatchRunner::Outcome& outcome) {
        m_model.applyOutcome(outcome);
        if (outcome.ok && removeOriginal()) {
            ege::removeFile(outcome.path);
        }
    });

    m_export->onFinished.connect([this](int succeeded, int failed, bool cancelled) {
        onExportComplete(succeeded, failed, cancelled);
    });

    m_export->onFailedToStart.connect([this](const std::string& message) {
        onExportChanged.emit();
        onStateChanged.emit();
        onProblem.emit(ege::tr("AppController", "Cannot start ExifTool"), message);
    });
}

void ExportCoordinator::setDestinationFolder(const std::string& folder) {
    const std::string path = ege::localPathFromUrlOrPath(folder);
    if (m_destinationFolder == path) return;
    m_destinationFolder = path;
    onOutputChanged.emit();
    onStateChanged.emit();
}

void ExportCoordinator::setRemoveOriginal(bool remove) {
    if (m_removeOriginal == remove) return;
    m_removeOriginal = remove;
    onOutputChanged.emit();
}

void ExportCoordinator::setCreateBackup(bool enabled) {
    if (m_createBackup == enabled) return;
    m_createBackup = enabled;
    AppSettings::instance().setCreateBackup(enabled);
    onOutputChanged.emit();
}

void ExportCoordinator::setPreserveFileModified(bool enabled) {
    if (m_preserveFileModified == enabled) return;
    m_preserveFileModified = enabled;
    AppSettings::instance().setPreserveFileModified(enabled);
    onOutputChanged.emit();
}

void ExportCoordinator::setWriteToSidecar(bool enabled) {
    if (m_writeToSidecar == enabled) return;
    m_writeToSidecar = enabled;
    onOutputChanged.emit();
    onStateChanged.emit();
}

std::string ExportCoordinator::exportStatusText() const {
    if (m_exportCurrentFile.empty()) {
        return ege::tr("AppController", "Starting…");
    }
    return ege::arg3(ege::tr("AppController", "Writing %1 of %2 — %3"),
                     std::to_string(std::min(m_exportDone + 1, m_exportTotal)),
                     std::to_string(m_exportTotal),
                     m_exportCurrentFile);
}

std::string ExportCoordinator::exportConfirmation() const {
    const int count = m_model.plannedChangeCount();
    const int64_t bytes = m_model.plannedBytes();

    std::string message;
    if (m_writeToSidecar) {
        message = ege::trn(
            "AppController",
            "%n file(s) will have their metadata saved to sidecar (.xmp) files.\n\n"
            "The original media files will not be modified. Continue?",
            count);
    } else if (m_destinationFolder.empty()) {
        message = ege::arg1(
            ege::trn("AppController",
                     "%n file(s) will be rewritten in place, %1 in total.\n\n"
                     "The originals are replaced. Continue?",
                     count),
            ege::formatDataSize(bytes, 1));
    } else {
        message = ege::arg1(
            ege::trn("AppController", "%n file(s) will be written to %1.\n\nContinue?", count),
            ege::toNativeSeparators(m_destinationFolder));
    }

    const int repeats = m_model.plannedChangeAlreadyWrittenCount();
    if (m_model.hasAnyRelativePlannedDateChange() && repeats > 0) {
        message = ege::trn(
                      "AppController",
                      "%n of these file(s) were already written once in this session.\n\n"
                      "This is a relative adjustment, so it applies on top of the change "
                      "already made rather than replacing it.\n\n",
                      repeats) +
                  message;
    }

    if (m_createBackup && !m_writeToSidecar && m_destinationFolder.empty()) {
        int64_t largeBackupBytes = 0;
        constexpr int64_t kLargeFileThreshold = 1LL << 30;  // 1 GiB
        for (const MediaFile& mf : m_model.filesToWrite()) {
            if (mf.sizeBytes >= kLargeFileThreshold && !ege::fileExists(mf.path + ".bak")) {
                largeBackupBytes += mf.sizeBytes;
            }
        }
        if (largeBackupBytes > 0) {
            message += "\n\n" + ege::arg1(
                ege::tr("Main",
                        "Large files total %1 with \"Create pristine .bak backup\" enabled.\n"
                        "Creating full backups of very large videos can take considerable time and free disk space.\n\n"
                        "Proceed with full backup + export?"),
                ege::formatDataSize(largeBackupBytes, 1));
        }
    }

    return message;
}

void ExportCoordinator::startExport() {
    if (m_export->isBusy()) return;

    TagRecipe::Options options;
    options.quickTimeUtc = AppSettings::instance().quickTimeUtc();
    options.destinationDirectory = m_destinationFolder;
    options.preserveFileModified = m_preserveFileModified;
    options.createBackup = m_createBackup;
    options.writeToSidecar = m_writeToSidecar;

    auto items = m_model.buildBatch(options);
    if (items.empty()) return;

    if (!m_writeToSidecar) {
        const PreflightCheck::SpaceCheck space =
            PreflightCheck::checkSpace(m_model.filesToWrite(), m_destinationFolder, m_createBackup);
        if (!space.ok) {
            onProblem.emit(ege::tr("AppController", "Not enough space"), space.explanation);
            return;
        }
    }

    const ExifToolLocator::Result located =
        ExifToolLocator::locate(AppSettings::instance().exifToolPath());
    if (!located.ok()) {
        onProblem.emit(ege::tr("AppController", "Cannot start ExifTool"), located.error);
        return;
    }

    m_exportDone = 0;
    m_exportTotal = static_cast<int>(items.size());
    m_exportCurrentFile.clear();
    m_lastPollTime = std::chrono::steady_clock::now();
    onExportChanged.emit();
    onStateChanged.emit();

    m_export->start(located.executable, std::move(items));
}

void ExportCoordinator::pollCurrentFile() {
    if (!exporting() || m_exportCurrentPath.empty() || m_exportCurrentSize < kWorthWatchingBytes) {
        return;
    }
    // Chunked backup drives m_exportFileFraction directly from BatchRunner::Callbacks::onSubProgress.
    if (m_exportSubPhase == "backup") {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastPollTime).count() < kProgressPollMs) {
        return;
    }
    m_lastPollTime = now;

    int64_t written = ege::activeFileWrittenBytes(m_exportCurrentPath + kExifToolTempSuffix);
    if (written <= 0 && !m_destinationFolder.empty()) {
        const std::string destPath = ege::joinPath(m_destinationFolder, m_exportCurrentFile);
        written = std::max(ege::activeFileWrittenBytes(destPath + kExifToolTempSuffix),
                           ege::activeFileWrittenBytes(destPath));
    }
    const double fraction = std::clamp(
        static_cast<double>(written) / static_cast<double>(m_exportCurrentSize), 0.0, 1.0);
    if (fraction > m_exportFileFraction) {
        m_exportFileFraction = fraction;
        onExportChanged.emit();
    }
}

void ExportCoordinator::cancelExport() {
    m_export->cancel();
}

void ExportCoordinator::onExportComplete(int succeeded, int failed, bool cancelled) {
    m_exportFileFraction = -1.0;
    m_exportSubPhase.clear();
    m_exportCurrentPath.clear();
    m_model.refreshWritten();

    std::string summary;
    if (cancelled) {
        summary = ege::trn("AppController", "Cancelled after %n file(s).", succeeded + failed) + "\n";
    }
    summary += ege::trn("AppController", "%n written", succeeded);
    if (failed > 0) {
        summary += "\n" + ege::trn("AppController", "%n failed — see the tiles marked in red", failed);
    }

    onExportChanged.emit();
    onStateChanged.emit();
    onExportFinished.emit(summary, failed > 0);
}

}  // namespace ege
