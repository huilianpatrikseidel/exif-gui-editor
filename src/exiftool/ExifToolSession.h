#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "exiftool/ExifToolCommand.h"
#include "exiftool/ExifToolLibExport.h"

namespace ege {
class Subprocess;
}

// The outcome of one command sent through an ExifToolSession.
//
// ExifTool's exit status alone is not trustworthy: a write that warns
// "Error converting value" or fails to rewrite an atom can still report
// status 0. `ok` is true only when status is 0 AND there are no severe warnings.
struct EXIFTOOLLIB_EXPORT ExifToolResult {
    bool ok = false;
    int status = -1;
    std::string stdOut;
    std::string stdErr;
    std::vector<std::string> warnings;
    nlohmann::json json = nlohmann::json::array();
    std::string transportError;

    // Warnings without "[minor]" indicate a problem ExifTool could not quietly
    // work around and should fail the file rather than be ignored.
    [[nodiscard]] bool hasSevereWarnings() const;

    // Best single line to show the user when !ok.
    [[nodiscard]] std::string firstError() const;
};

// A long-lived ExifTool process driven through `-stay_open True -@ -`.
//
// Starting exiftool.exe once per file costs ~200 ms of Perl startup each time;
// keeping one session open brings per-command overhead into the milliseconds.
//
// Thread affinity: call start(), run(), and stop() from the same worker thread.
class EXIFTOOLLIB_EXPORT ExifToolSession {
public:
    ExifToolSession();
    ~ExifToolSession();

    ExifToolSession(const ExifToolSession&) = delete;
    ExifToolSession& operator=(const ExifToolSession&) = delete;

    bool start(const std::string& executable, std::string* error = nullptr);
    void stop();
    void requestAbort();
    [[nodiscard]] bool isAborted() const noexcept { return m_abortRequested.load(std::memory_order_acquire); }

    [[nodiscard]] bool isRunning() const;
    [[nodiscard]] std::string executable() const { return m_executable; }

    using ByteProgressProbe = std::function<int64_t()>;

    // Synchronous: blocks until ExifTool prints the matching sentinel, is aborted,
    // or exceeds inactivity timeoutMs (reset whenever stdout/stderr or byteProgressProbe advances).
    ExifToolResult run(const ExifToolCommand& command,
                       int timeoutMs = 0,
                       const ByteProgressProbe& byteProgressProbe = {});

    static int defaultTimeoutMs();

    // Optional callback invoked when ExifTool exits unexpectedly mid-command.
    std::function<void(const std::string& reason)> onCrashed;

private:
    ExifToolResult transportFailure(const std::string& reason);

    mutable std::mutex m_processMutex;
    std::unique_ptr<ege::Subprocess> m_process;
    std::string m_executable;
    std::atomic_bool m_abortRequested{false};
    int m_sequence = 0;
};
