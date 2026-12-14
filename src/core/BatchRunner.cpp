#include "core/BatchRunner.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "core/FileUtils.h"
#include "exiftool/ExifToolSession.h"

#include <algorithm>
#include <chrono>
#include <limits>

BatchRunner::BatchRunner() = default;

BatchRunner::~BatchRunner() {
    stop();
}

int BatchRunner::timeoutForSize(int64_t bytes) {
    constexpr int64_t kBytesPerSecond = 10LL * 1024 * 1024;
    const int64_t allowance = (std::max<int64_t>(0, bytes) / kBytesPerSecond) * 1000LL;
    return static_cast<int>(
        std::clamp<int64_t>(60000LL + allowance, 60000LL,
                            static_cast<int64_t>(std::numeric_limits<int>::max())));
}

bool BatchRunner::start(const std::string& exifToolPath, std::string* error) {
    if (!m_session) m_session = std::make_unique<ExifToolSession>();
    return m_session->start(exifToolPath, error);
}

void BatchRunner::stop() {
    if (m_session) m_session->stop();
}

bool BatchRunner::isRunning() const {
    return m_session && m_session->isRunning();
}

void BatchRunner::requestCancel() {
    m_cancelRequested.store(true);
    if (m_session) {
        m_session->requestAbort();
    }
}

void BatchRunner::run(const std::vector<Item>& items, const Callbacks& callbacks) {
    m_cancelRequested.store(false);

    int succeeded = 0;
    int failed = 0;
    bool cancelled = false;
    const int total = static_cast<int>(items.size());

    for (int index = 0; index < total; ++index) {
        if (m_cancelRequested.load()) {
            cancelled = true;
            break;
        }

        const Item& item = items[static_cast<size_t>(index)];
        if (callbacks.onFileStarted) callbacks.onFileStarted(item.path, index, total);

        struct ScopedCleanup {
            const std::function<void()>& fn;
            ~ScopedCleanup() {
                if (fn) fn();
            }
        } scopedCleanup{item.cleanupAction};

        Outcome outcome;
        outcome.path = item.path;

        if (!item.backupSourcePath.empty()) {
            std::string bakError;
            auto lastReport = std::chrono::steady_clock::now();
            double lastFrac = -1.0;
            const auto progressCb = [&](int64_t copied, int64_t totalBytes) {
                if (!callbacks.onSubProgress) return;
                const double frac = (totalBytes > 0)
                    ? std::clamp(static_cast<double>(copied) / static_cast<double>(totalBytes), 0.0, 1.0)
                    : 0.0;
                const auto now = std::chrono::steady_clock::now();
                const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - lastReport).count();
                if (copied == 0 || frac >= 1.0 || elapsedMs >= 100 || (frac - lastFrac) >= 0.01) {
                    lastReport = now;
                    lastFrac = frac;
                    callbacks.onSubProgress("backup", frac);
                }
            };
            const bool bakOk = FileUtils::createBackupFile(
                item.backupSourcePath, &bakError, progressCb, &m_cancelRequested);
            if (m_cancelRequested.load()) {
                outcome.ok = false;
                outcome.message = ege::tr("BatchRunner", "Operation cancelled.");
                ++failed;
                if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
                cancelled = true;
                break;
            }
            if (!bakOk) {
                outcome.ok = false;
                outcome.message = bakError.empty()
                    ? ege::tr("BatchRunner", "Pre-processing action failed.")
                    : bakError;
                ++failed;
                if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
                continue;
            }
        }

        if (item.preAction) {
            std::string preError;
            if (!item.preAction(&preError)) {
                outcome.ok = false;
                outcome.message = preError.empty()
                    ? ege::tr("BatchRunner", "Pre-processing action failed.")
                    : preError;
                ++failed;
                if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
                continue;
            }
        }

        if (m_cancelRequested.load()) {
            outcome.ok = false;
            outcome.message = ege::tr("BatchRunner", "Operation cancelled.");
            ++failed;
            if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
            cancelled = true;
            break;
        }

        if (item.command.isEmpty()) {
            if (item.postAction) {
                std::string postError;
                if (!item.postAction(&postError)) {
                    outcome.ok = false;
                    outcome.message = postError.empty()
                        ? ege::tr("BatchRunner", "Post-processing action failed.")
                        : postError;
                    ++failed;
                    if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
                    continue;
                }
            }
            outcome.ok = true;
            ++succeeded;
            if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
            continue;
        }

        if (!isRunning()) {
            outcome.message = ege::tr("BatchRunner", "The ExifTool session is not running.");
            ++failed;
            if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
            continue;
        }

        if (callbacks.onSubProgress) {
            callbacks.onSubProgress("rewrite", item.sizeBytes >= (10LL * 1024 * 1024) ? 0.0 : -1.0);
        }

        ExifToolSession::ByteProgressProbe diskProbe;
        int cmdTimeoutMs = timeoutForSize(item.sizeBytes);
        if (!item.activeTempPath.empty()) {
            const std::string probePath = item.activeTempPath;
            diskProbe = [probePath]() { return ege::activeFileWrittenBytes(probePath); };
            // When actively tracking output bytes, timeout bounds stall inactivity (min 2 min, up to 30 min idle).
            cmdTimeoutMs = static_cast<int>(std::clamp<int64_t>(cmdTimeoutMs, 120000LL, 1800000LL));
        }

        const ExifToolResult result =
            m_session->run(item.command, cmdTimeoutMs, diskProbe);

        if (m_cancelRequested.load()) {
            if (!item.activeTempPath.empty() && ege::fileExists(item.activeTempPath)) {
                ege::removeFile(item.activeTempPath);
            }
            outcome.ok = false;
            outcome.message = ege::tr("BatchRunner", "Operation cancelled.");
            ++failed;
            if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
            cancelled = true;
            break;
        }

        outcome.ok = result.ok;
        if (!result.ok) {
            outcome.message = result.firstError();
            ++failed;
        } else {
            if (item.postAction) {
                std::string postError;
                if (!item.postAction(&postError)) {
                    outcome.ok = false;
                    outcome.message = postError.empty()
                        ? ege::tr("BatchRunner", "Post-processing action failed.")
                        : postError;
                    ++failed;
                    if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
                    continue;
                }
            }
            ++succeeded;
        }
        if (callbacks.onFileFinished) callbacks.onFileFinished(outcome);
    }

    if (callbacks.onBatchFinished) callbacks.onBatchFinished(succeeded, failed, cancelled);
}
