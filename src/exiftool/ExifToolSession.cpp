#include "exiftool/ExifToolSession.h"

#include "common/I18n.h"
#include "common/Utf8.h"
#include "exiftool/Subprocess.h"

#include <chrono>

namespace {

constexpr int kProcessControlTimeoutMs = 10000;
constexpr int kPollIntervalMs = 50;

std::string readySentinel(int sequence) {
    return "{ready" + std::to_string(sequence) + "}";
}

std::string errorSentinel(int sequence) {
    return "{readyerr" + std::to_string(sequence) + "}";
}

}  // namespace

bool ExifToolResult::hasSevereWarnings() const {
    for (const std::string& warning : warnings) {
        if (warning.find("[minor]") == std::string::npos) return true;
    }
    return false;
}

std::string ExifToolResult::firstError() const {
    for (const std::string& line : ege::split(stdErr, '\n', true)) {
        const std::string trimmed = ege::trim(line);
        if (trimmed.empty()) continue;
        if (trimmed.starts_with("{readyerr")) continue;
        return trimmed;
    }
    return transportError;
}

int ExifToolSession::defaultTimeoutMs() {
    return 600000;
}

ExifToolSession::ExifToolSession() = default;

ExifToolSession::~ExifToolSession() {
    stop();
}

bool ExifToolSession::isRunning() const {
    return m_process && m_process->isRunning();
}

bool ExifToolSession::start(const std::string& executable, std::string* error) {
    if (isRunning()) return true;

    m_process = std::make_unique<ege::Subprocess>();
    std::string startErr;
    if (!m_process->start(executable, {"-stay_open", "True", "-@", "-"}, &startErr)) {
        if (error) {
            *error = ege::arg2(ege::tr("ExifToolSession", "Could not start '%1': %2"),
                               executable, startErr);
        }
        m_process.reset();
        return false;
    }

    m_executable = executable;
    m_sequence = 0;

    // Prove the pipe works before anyone depends on it.
    ExifToolCommand probe;
    probe.add("-ver");
    const ExifToolResult result = run(probe, kProcessControlTimeoutMs);
    if (!result.ok) {
        if (error) {
            *error = ege::arg2(
                ege::tr("ExifToolSession", "'%1' started but did not answer: %2"),
                executable,
                result.transportError.empty() ? result.firstError() : result.transportError);
        }
        stop();
        return false;
    }

    return true;
}

void ExifToolSession::stop() {
    if (!m_process) return;

    auto process = std::move(m_process);
    if (process->isRunning()) {
        process->writeStdin("-stay_open\nFalse\n");
        process->closeStdin();
        if (!process->waitForFinished(kProcessControlTimeoutMs)) {
            process->kill();
            process->waitForFinished(kProcessControlTimeoutMs);
        }
    }
    m_executable.clear();
}

ExifToolResult ExifToolSession::transportFailure(const std::string& reason) {
    ExifToolResult result;
    result.transportError = reason;
    return result;
}

ExifToolResult ExifToolSession::run(const ExifToolCommand& command, int timeoutMs) {
    if (!isRunning()) {
        return transportFailure(ege::tr("ExifToolSession", "The ExifTool session is not running."));
    }
    if (timeoutMs <= 0) timeoutMs = defaultTimeoutMs();

    const int sequence = ++m_sequence;
    const std::string ready = readySentinel(sequence);
    const std::string readyErr = errorSentinel(sequence);

    std::vector<std::string> lines = command.arguments();
    lines.push_back("-echo4");
    lines.push_back(readyErr + " ${status}");
    lines.push_back("-execute" + std::to_string(sequence));

    std::string payload;
    for (const std::string& line : lines) {
        payload += line;  // Strictly UTF-8 — never local8Bit
        payload += '\n';
    }

    if (!m_process->writeStdin(payload)) {
        return transportFailure(ege::tr("ExifToolSession", "Could not write to ExifTool's stdin."));
    }

    // Accumulate raw UTF-8 bytes from both channels before splitting/decoding
    std::string out;
    std::string err;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);

    for (;;) {
        m_process->readAvailable(out, err);

        const size_t outPos = out.find(ready);
        const size_t errPos = err.find(readyErr);
        // Ensure the status line after "{readyerrN}" has finished arriving (newline or EOF)
        if (outPos != std::string::npos && errPos != std::string::npos &&
            err.find('\n', errPos) != std::string::npos) {
            break;
        }

        if (!m_process->isRunning()) {
            m_process->readAvailable(out, err);
            const bool doneNow = (out.find(ready) != std::string::npos &&
                                  err.find(readyErr) != std::string::npos);
            if (doneNow) break;

            const std::string crashMsg = !m_process->exitedNormally()
                ? ege::tr("ExifToolSession", "ExifTool crashed.")
                : ege::arg1(ege::tr("ExifToolSession", "ExifTool exited unexpectedly with code %1."),
                            std::to_string(m_process->exitCode()));
            if (onCrashed) onCrashed(crashMsg);
            return transportFailure(
                ege::tr("ExifToolSession", "ExifTool exited while handling the command."));
        }

        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            return transportFailure(
                ege::arg1(ege::tr("ExifToolSession", "ExifTool did not answer within %1 s."),
                          std::to_string(timeoutMs / 1000)));
        }

        const int remMs = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count());
        m_process->waitForActivity(std::min(remMs, kPollIntervalMs), out, err);
    }

    ExifToolResult result;

    // "{readyerr7} 0\n" — everything before the sentinel is the real stderr.
    const size_t errIndex = err.find(readyErr);
    const std::string afterSentinel = ege::trim(std::string_view(err).substr(errIndex + readyErr.size()));
    const auto statusParts = ege::split(afterSentinel, ' ', true);
    bool parsed = false;
    const int status = statusParts.empty() ? -1 : ege::parseInt(statusParts[0], &parsed);
    result.status = parsed ? status : -1;
    result.stdErr = ege::trim(std::string_view(err).substr(0, errIndex));

    const size_t outIndex = out.find(ready);
    result.stdOut = ege::trim(std::string_view(out).substr(0, outIndex));

    for (const std::string& line : ege::split(result.stdErr, '\n', true)) {
        const std::string trimmed = ege::trim(line);
        if (ege::startsWithIgnoreCase(trimmed, "Warning:")) {
            result.warnings.push_back(trimmed);
        }
    }

    result.ok = (result.status == 0) && !result.hasSevereWarnings();

    if (command.wantsJson() && !result.stdOut.empty()) {
        auto parsedJson = nlohmann::json::parse(result.stdOut, nullptr, false);
        if (parsedJson.is_discarded()) {
            result.ok = false;
            result.transportError = ege::arg1(
                ege::tr("ExifToolSession", "ExifTool returned malformed JSON: %1"),
                "parse error");
        } else if (parsedJson.is_array()) {
            result.json = std::move(parsedJson);
        } else {
            result.json = nlohmann::json::array();
        }
    }

    return result;
}
