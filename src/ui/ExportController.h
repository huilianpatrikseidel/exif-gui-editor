#pragma once

#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <guik/core/signal.hpp>

#include "core/BatchRunner.h"
#include "ui/AppLibExport.h"
#include "ui/UiDispatcher.h"

class APPLIB_EXPORT ExportController {
public:
    explicit ExportController(ege::IUiDispatcher* dispatcher);
    ~ExportController();

    ExportController(const ExportController&) = delete;
    ExportController& operator=(const ExportController&) = delete;

    [[nodiscard]] bool isBusy() const { return m_busy.load(); }

    void start(const std::string& exifToolPath, std::vector<BatchRunner::Item> items);
    void cancel();

    guik::Signal<int, int, const std::string&> onProgress;
    guik::Signal<const std::string&, double> onSubProgress;
    guik::Signal<const BatchRunner::Outcome&> onFileFinished;
    guik::Signal<int, int, bool> onFinished;
    guik::Signal<const std::string&> onFailedToStart;

private:
    void workerLoop();
    void postToUi(std::function<void()> fn);

    ege::IUiDispatcher* m_dispatcher = nullptr;
    std::unique_ptr<BatchRunner> m_runner;
    std::thread m_thread;
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<std::function<void()>> m_tasks;
    bool m_stopping = false;

    std::atomic_bool m_busy{false};
    int m_total = 0;
};
