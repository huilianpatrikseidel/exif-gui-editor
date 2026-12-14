#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "exiftool/ExifToolLibExport.h"

namespace ege {

/// Cross-platform child process with separate non-blocking stdout/stderr pipes
/// and automatic orphan-prevention (Win32 Job Object / Linux PR_SET_PDEATHSIG).
class EXIFTOOLLIB_EXPORT Subprocess {
public:
    Subprocess();
    ~Subprocess();

    Subprocess(const Subprocess&) = delete;
    Subprocess& operator=(const Subprocess&) = delete;

    /// Starts the executable with UTF-8 arguments. Returns false on spawn failure.
    bool start(const std::string& executable,
               const std::vector<std::string>& args,
               std::string* error = nullptr);

    [[nodiscard]] bool isRunning() const;

    /// Writes raw UTF-8 bytes to child stdin. Returns true if all bytes were written.
    bool writeStdin(std::string_view bytes);
    void closeStdin();

    /// Drains all currently available bytes from stdout and stderr without blocking.
    void readAvailable(std::string& outAppend, std::string& errAppend);

    /// Waits up to timeoutMs for output or process exit, draining available bytes.
    bool waitForActivity(int timeoutMs, std::string& outAppend, std::string& errAppend);

    /// Waits up to timeoutMs for the child process to exit cleanly.
    bool waitForFinished(int timeoutMs);

    /// Force-terminates the child process.
    void kill();

    /// Thread-safe abort signal: marks abort requested and immediately terminates
    /// the child process tree (e.g. from the UI thread while worker waits).
    void requestAbort();
    [[nodiscard]] bool isAbortRequested() const noexcept;

    [[nodiscard]] int exitCode() const;
    [[nodiscard]] bool exitedNormally() const;

private:
    struct Impl;
    Impl* m_impl = nullptr;
};

}  // namespace ege
