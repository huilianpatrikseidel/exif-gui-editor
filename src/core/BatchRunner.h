#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/CoreLibExport.h"
#include "exiftool/ExifToolCommand.h"

class ExifToolSession;

// Executes a batch of ExifToolCommands sequentially through one ExifToolSession
// with RAII temporary-file cleanup, cancellation, and size-scaled timeouts.
class CORELIB_EXPORT BatchRunner {
public:
    struct Item {
        std::string path;
        int64_t sizeBytes = 0;
        ExifToolCommand command;
        std::string backupSourcePath;
        std::string activeTempPath;
        std::function<bool(std::string* error)> preAction;
        std::function<bool(std::string* error)> postAction;
        std::function<void()> cleanupAction;
    };

    struct Outcome {
        std::string path;
        bool ok = false;
        std::string message;
    };

    struct Callbacks {
        std::function<void(const std::string& path, int index, int total)> onFileStarted;
        std::function<void(const std::string& phase, double fraction)> onSubProgress;
        std::function<void(const Outcome& outcome)> onFileFinished;
        std::function<void(int succeeded, int failed, bool cancelled)> onBatchFinished;
    };

    BatchRunner();
    ~BatchRunner();

    BatchRunner(const BatchRunner&) = delete;
    BatchRunner& operator=(const BatchRunner&) = delete;

    bool start(const std::string& exifToolPath, std::string* error = nullptr);
    void stop();
    [[nodiscard]] bool isRunning() const;

    void requestCancel();
    void run(const std::vector<Item>& items, const Callbacks& callbacks = {});

    static int timeoutForSize(int64_t bytes);

private:
    std::unique_ptr<ExifToolSession> m_session;
    std::atomic_bool m_cancelRequested{false};
};
