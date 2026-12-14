#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

#include <guik/core/signal.hpp>

#include "ui/AppLibExport.h"
#include "ui/ExportController.h"
#include "ui/FileGridModel.h"
#include "ui/UiDispatcher.h"

namespace ege {

/// Coordinates destination/backup/sidecar options, preflight space checks, ExifTool startup,
/// and live export progress polling, extracted from AppController.
class APPLIB_EXPORT ExportCoordinator {
public:
    ExportCoordinator(IUiDispatcher* dispatcher, FileGridModel& model);

    [[nodiscard]] bool exporting() const { return m_export->isBusy(); }
    [[nodiscard]] bool canExport() const {
        return m_model.plannedChangeCount() > 0 && !m_export->isBusy();
    }

    [[nodiscard]] std::string destinationFolder() const { return m_destinationFolder; }
    void setDestinationFolder(const std::string& folder);

    [[nodiscard]] bool removeOriginal() const {
        return m_removeOriginal && !m_destinationFolder.empty();
    }
    void setRemoveOriginal(bool remove);

    [[nodiscard]] bool createBackup() const { return m_createBackup; }
    void setCreateBackup(bool enabled);

    [[nodiscard]] bool preserveFileModified() const { return m_preserveFileModified; }
    void setPreserveFileModified(bool enabled);

    [[nodiscard]] bool writeToSidecar() const { return m_writeToSidecar; }
    void setWriteToSidecar(bool enabled);

    [[nodiscard]] int exportDone() const { return m_exportDone; }
    [[nodiscard]] int exportTotal() const { return m_exportTotal; }
    [[nodiscard]] std::string exportCurrentFile() const { return m_exportCurrentFile; }
    [[nodiscard]] double exportProgress() const {
        return m_exportTotal > 0 ? static_cast<double>(m_exportDone) / m_exportTotal : 0.0;
    }
    [[nodiscard]] double exportFileFraction() const { return m_exportFileFraction; }
    [[nodiscard]] std::string exportFilePhase() const { return m_exportSubPhase; }
    [[nodiscard]] std::string exportStatusText() const;
    [[nodiscard]] std::string exportConfirmation() const;

    void startExport();
    void pollCurrentFile();
    void cancelExport();

    guik::Signal<> onExportChanged;
    guik::Signal<const std::string&, bool> onExportFinished;
    guik::Signal<> onOutputChanged;
    guik::Signal<> onStateChanged;
    guik::Signal<const std::string&, const std::string&> onProblem;

private:
    void onExportComplete(int succeeded, int failed, bool cancelled);

    FileGridModel& m_model;
    std::unique_ptr<ExportController> m_export;

    std::string m_destinationFolder;
    bool m_removeOriginal = false;
    bool m_createBackup = false;
    bool m_preserveFileModified = false;
    bool m_writeToSidecar = false;

    int m_exportDone = 0;
    int m_exportTotal = 0;
    std::string m_exportCurrentFile;
    std::string m_exportCurrentPath;
    int64_t m_exportCurrentSize = 0;
    double m_exportFileFraction = -1.0;
    std::string m_exportSubPhase;
    std::chrono::steady_clock::time_point m_lastPollTime{};
};

}  // namespace ege
