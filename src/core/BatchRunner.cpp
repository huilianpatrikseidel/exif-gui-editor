#include "core/BatchRunner.h"

#include "common/I18n.h"
#include "exiftool/ExifToolSession.h"

#include <algorithm>

BatchRunner::BatchRunner() = default;

BatchRunner::~BatchRunner() {
    stop();
}

int BatchRunner::timeoutForSize(int64_t bytes) {
    constexpr int64_t kBytesPerSecond = 10LL * 1024 * 1024;
    const int64_t allowance = (bytes / kBytesPerSecond) * 1000LL;
    return static_cast<int>(
        std::clamp<int64_t>(60000LL + allowance, 60000LL, 3600000LL));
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

        const ExifToolResult result =
            m_session->run(item.command, timeoutForSize(item.sizeBytes));

        if (m_cancelRequested.load()) {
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
