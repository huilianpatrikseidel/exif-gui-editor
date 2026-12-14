#include "ui/ExportController.h"

ExportController::ExportController(ege::IUiDispatcher* dispatcher)
    : m_dispatcher(dispatcher)
    , m_runner(std::make_unique<BatchRunner>()) {
    m_thread = std::thread([this]() { workerLoop(); });
}

ExportController::~ExportController() {
    cancel();
    {
        std::lock_guard lock(m_mutex);
        m_stopping = true;
    }
    m_cv.notify_all();
    if (m_thread.joinable()) m_thread.join();
}

void ExportController::postToUi(std::function<void()> fn) {
    if (m_dispatcher) {
        m_dispatcher->post(std::move(fn));
    } else if (fn) {
        fn();
    }
}

void ExportController::workerLoop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock lock(m_mutex);
            m_cv.wait(lock, [this]() { return m_stopping || !m_tasks.empty(); });
            if (m_stopping && m_tasks.empty()) break;
            task = std::move(m_tasks.front());
            m_tasks.pop_front();
        }
        if (task) task();
    }
    if (m_runner) m_runner->stop();
}

void ExportController::start(const std::string& exifToolPath,
                             std::vector<BatchRunner::Item> items) {
    if (m_busy.load() || items.empty()) return;

    m_busy.store(true);
    m_total = static_cast<int>(items.size());

    {
        std::lock_guard lock(m_mutex);
        m_tasks.push_back([this, exifToolPath, items = std::move(items)]() mutable {
            std::string error;
            if (!m_runner->start(exifToolPath, &error)) {
                m_busy.store(false);
                postToUi([this, error]() { onFailedToStart.emit(error); });
                return;
            }

            BatchRunner::Callbacks cbs;
            cbs.onFileStarted = [this](const std::string& path, int index, int total) {
                postToUi([this, path, index, total]() {
                    onProgress.emit(index, total, path);
                });
            };
            cbs.onSubProgress = [this](const std::string& phase, double fraction) {
                postToUi([this, phase, fraction]() {
                    onSubProgress.emit(phase, fraction);
                });
            };
            cbs.onFileFinished = [this](const BatchRunner::Outcome& outcome) {
                postToUi([this, outcome]() {
                    onFileFinished.emit(outcome);
                });
            };
            cbs.onBatchFinished = [this](int succeeded, int failed, bool cancelled) {
                m_busy.store(false);
                const int total = m_total;
                postToUi([this, total, succeeded, failed, cancelled]() {
                    onProgress.emit(total, total, std::string{});
                    onFinished.emit(succeeded, failed, cancelled);
                });
            };

            m_runner->run(items, cbs);
        });
    }
    m_cv.notify_one();
}

void ExportController::cancel() {
    if (m_runner) m_runner->requestCancel();
}
