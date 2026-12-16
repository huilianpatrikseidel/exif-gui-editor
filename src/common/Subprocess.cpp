#include "common/Subprocess.h"
#include "common/Utf8.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <cerrno>
#  include <cstring>
#  include <fcntl.h>
#  include <poll.h>
#  include <signal.h>
#  include <sys/wait.h>
#  include <unistd.h>
#  if defined(__linux__)
#    include <sys/prctl.h>
#  endif
#endif

namespace ege {

#if defined(_WIN32)

namespace {

HANDLE getOrphanGuardJobObject() {
    static HANDLE s_job = []() {
        HANDLE job = CreateJobObjectW(nullptr, nullptr);
        if (job) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION info = {};
            info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &info, sizeof(info));
        }
        return job;
    }();
    return s_job;
}

std::wstring quoteWindowsArg(std::wstring_view arg) {
    if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring_view::npos) {
        return std::wstring(arg);
    }
    std::wstring out;
    out.push_back(L'"');
    for (auto it = arg.begin();; ++it) {
        size_t backslashes = 0;
        while (it != arg.end() && *it == L'\\') {
            ++it;
            ++backslashes;
        }
        if (it == arg.end()) {
            out.append(backslashes * 2, L'\\');
            break;
        } else if (*it == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
        } else {
            out.append(backslashes, L'\\');
            out.push_back(*it);
        }
    }
    out.push_back(L'"');
    return out;
}

std::string formatWin32Error(DWORD code) {
    wchar_t* msg = nullptr;
    const DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&msg), 0, nullptr);
    std::string result;
    if (len > 0 && msg) {
        result = trim(fromWide(std::wstring_view(msg, len)));
        LocalFree(msg);
    } else {
        result = "Win32 error " + std::to_string(code);
    }
    return result;
}

void drainWinPipe(HANDLE hPipe, std::string& dest) {
    if (!hPipe || hPipe == INVALID_HANDLE_VALUE) return;
    char buf[8192];
    for (;;) {
        DWORD avail = 0;
        if (!PeekNamedPipe(hPipe, nullptr, 0, nullptr, &avail, nullptr) || avail == 0) {
            break;
        }
        const DWORD toRead = (avail < sizeof(buf)) ? avail : static_cast<DWORD>(sizeof(buf));
        DWORD readBytes = 0;
        if (!ReadFile(hPipe, buf, toRead, &readBytes, nullptr) || readBytes == 0) {
            break;
        }
        dest.append(buf, readBytes);
    }
}

}  // namespace

struct Subprocess::Impl {
    std::mutex handleMutex;
    std::atomic_bool abortRequested{false};
    HANDLE hJob = nullptr;
    HANDLE hProcess = nullptr;
    HANDLE hStdinWrite = nullptr;
    HANDLE hStdoutRead = nullptr;
    HANDLE hStderrRead = nullptr;
    mutable bool exited = false;
    mutable int exitCode = -1;
    mutable bool normalExit = true;

    void closeAllHandles() {
        std::lock_guard lock(handleMutex);
        if (hStdinWrite) { CloseHandle(hStdinWrite); hStdinWrite = nullptr; }
        if (hStdoutRead) { CloseHandle(hStdoutRead); hStdoutRead = nullptr; }
        if (hStderrRead) { CloseHandle(hStderrRead); hStderrRead = nullptr; }
        if (hProcess) { CloseHandle(hProcess); hProcess = nullptr; }
        if (hJob) { CloseHandle(hJob); hJob = nullptr; }
    }

    void pollExitLocked() const {
        if (exited || !hProcess) return;
        DWORD code = 0;
        if (GetExitCodeProcess(hProcess, &code) && code != STILL_ACTIVE) {
            exited = true;
            exitCode = static_cast<int>(code);
            // Unhandled NTSTATUS crash codes on Windows have top bits 0xC0000000
            normalExit = (code < 0xC0000000u);
        }
    }
};

Subprocess::Subprocess() : m_impl(new Impl) {}

Subprocess::~Subprocess() {
    if (isRunning()) {
        kill();
        waitForFinished(2000);
    }
    m_impl->closeAllHandles();
    delete m_impl;
}

bool Subprocess::start(const std::string& executable,
                       const std::vector<std::string>& args,
                       std::string* error) {
    m_impl->abortRequested.store(false, std::memory_order_release);
    m_impl->closeAllHandles();
    m_impl->exited = false;
    m_impl->exitCode = -1;
    m_impl->normalExit = true;

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE stdinRead = nullptr, stdinWrite = nullptr;
    HANDLE stdoutRead = nullptr, stdoutWrite = nullptr;
    HANDLE stderrRead = nullptr, stderrWrite = nullptr;

    auto cleanupPipes = [&]() {
        if (stdinRead) CloseHandle(stdinRead);
        if (stdinWrite) CloseHandle(stdinWrite);
        if (stdoutRead) CloseHandle(stdoutRead);
        if (stdoutWrite) CloseHandle(stdoutWrite);
        if (stderrRead) CloseHandle(stderrRead);
        if (stderrWrite) CloseHandle(stderrWrite);
    };

    if (!CreatePipe(&stdinRead, &stdinWrite, &sa, 0) ||
        !CreatePipe(&stdoutRead, &stdoutWrite, &sa, 0) ||
        !CreatePipe(&stderrRead, &stderrWrite, &sa, 0)) {
        if (error) *error = formatWin32Error(GetLastError());
        cleanupPipes();
        return false;
    }

    // Parent ends must not be inherited by the child so EOF behaves properly
    SetHandleInformation(stdinWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(stdoutRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(stderrRead, HANDLE_FLAG_INHERIT, 0);

    const std::wstring wExe = toWide(toNativeSeparators(executable));
    std::wstring cmdLine = quoteWindowsArg(wExe);
    for (const std::string& arg : args) {
        cmdLine.push_back(L' ');
        cmdLine.append(quoteWindowsArg(toWide(arg)));
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = stdinRead;
    si.hStdOutput = stdoutWrite;
    si.hStdError = stderrWrite;

    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(
        wExe.c_str(),
        cmdLine.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
        nullptr,
        nullptr,
        &si,
        &pi);

    // Close child-side pipe ends in parent immediately
    CloseHandle(stdinRead);
    CloseHandle(stdoutWrite);
    CloseHandle(stderrWrite);

    if (!ok) {
        const DWORD err = GetLastError();
        CloseHandle(stdinWrite);
        CloseHandle(stdoutRead);
        CloseHandle(stderrRead);
        if (error) *error = formatWin32Error(err);
        return false;
    }

    CloseHandle(pi.hThread);

    HANDLE perProcJob = CreateJobObjectW(nullptr, nullptr);
    if (perProcJob) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jinfo = {};
        jinfo.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(perProcJob, JobObjectExtendedLimitInformation, &jinfo, sizeof(jinfo));
        AssignProcessToJobObject(perProcJob, pi.hProcess);
    } else if (HANDLE globalJob = getOrphanGuardJobObject()) {
        AssignProcessToJobObject(globalJob, pi.hProcess);
    }

    {
        std::lock_guard lock(m_impl->handleMutex);
        m_impl->hJob = perProcJob;
        m_impl->hProcess = pi.hProcess;
        m_impl->hStdinWrite = stdinWrite;
        m_impl->hStdoutRead = stdoutRead;
        m_impl->hStderrRead = stderrRead;
    }

    return true;
}

bool Subprocess::isRunning() const {
    if (!m_impl->hProcess) return false;
    m_impl->pollExitLocked();
    return !m_impl->exited;
}

bool Subprocess::writeStdin(std::string_view bytes) {
    if (!m_impl->hStdinWrite) return false;
    size_t offset = 0;
    while (offset < bytes.size()) {
        DWORD written = 0;
        const DWORD chunk = static_cast<DWORD>(
            std::min<size_t>(bytes.size() - offset, 65536));
        if (!WriteFile(m_impl->hStdinWrite, bytes.data() + offset, chunk, &written, nullptr)) {
            return false;
        }
        offset += written;
    }
    return true;
}

void Subprocess::closeStdin() {
    if (m_impl->hStdinWrite) {
        CloseHandle(m_impl->hStdinWrite);
        m_impl->hStdinWrite = nullptr;
    }
}

void Subprocess::readAvailable(std::string& outAppend, std::string& errAppend) {
    drainWinPipe(m_impl->hStdoutRead, outAppend);
    drainWinPipe(m_impl->hStderrRead, errAppend);
}

bool Subprocess::waitForActivity(int timeoutMs, std::string& outAppend, std::string& errAppend) {
    const auto startSizeOut = outAppend.size();
    const auto startSizeErr = errAppend.size();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);

    for (;;) {
        readAvailable(outAppend, errAppend);
        if (outAppend.size() > startSizeOut || errAppend.size() > startSizeErr) {
            return true;
        }
        if (!isRunning()) {
            readAvailable(outAppend, errAppend);
            return false;
        }
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) return false;
        const auto remMs = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
        const DWORD waitStep = static_cast<DWORD>(std::min<int64_t>(remMs, 5));
        WaitForSingleObject(m_impl->hProcess, waitStep > 0 ? waitStep : 1);
    }
}

bool Subprocess::waitForFinished(int timeoutMs) {
    if (!m_impl->hProcess) return true;
    const DWORD waitMs = (timeoutMs < 0) ? INFINITE : static_cast<DWORD>(timeoutMs);
    const DWORD res = WaitForSingleObject(m_impl->hProcess, waitMs);
    m_impl->pollExitLocked();
    return res == WAIT_OBJECT_0 || m_impl->exited;
}

void Subprocess::kill() {
    std::lock_guard lock(m_impl->handleMutex);
    if (m_impl->hJob) {
        TerminateJobObject(m_impl->hJob, 1);
    }
    if (m_impl->hProcess) {
        TerminateProcess(m_impl->hProcess, 1);
    }
}

void Subprocess::requestAbort() {
    m_impl->abortRequested.store(true, std::memory_order_release);
    kill();
}

bool Subprocess::isAbortRequested() const noexcept {
    return m_impl->abortRequested.load(std::memory_order_acquire);
}

int Subprocess::exitCode() const {
    m_impl->pollExitLocked();
    return m_impl->exitCode;
}

bool Subprocess::exitedNormally() const {
    m_impl->pollExitLocked();
    return m_impl->normalExit;
}

#else  // POSIX (macOS / Linux)

namespace {
void setNonBlocking(int fd) {
    const int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void drainPosixFd(int fd, std::string& dest) {
    if (fd < 0) return;
    char buf[8192];
    for (;;) {
        const ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n > 0) {
            dest.append(buf, static_cast<size_t>(n));
        } else {
            break;
        }
    }
}
}  // namespace

struct Subprocess::Impl {
    std::mutex handleMutex;
    std::atomic_bool abortRequested{false};
    pid_t pid = -1;
    int stdinFd = -1;
    int stdoutFd = -1;
    int stderrFd = -1;
    mutable bool exited = false;
    mutable int exitCode = -1;
    mutable bool normalExit = true;

    void closeAll() {
        std::lock_guard lock(handleMutex);
        if (stdinFd >= 0) { ::close(stdinFd); stdinFd = -1; }
        if (stdoutFd >= 0) { ::close(stdoutFd); stdoutFd = -1; }
        if (stderrFd >= 0) { ::close(stderrFd); stderrFd = -1; }
    }

    void pollExitLocked() const {
        if (exited || pid <= 0) return;
        int status = 0;
        const pid_t r = ::waitpid(pid, &status, WNOHANG);
        if (r == pid) {
            exited = true;
            if (WIFEXITED(status)) {
                normalExit = true;
                exitCode = WEXITSTATUS(status);
            } else if (WIFSIGNALED(status)) {
                normalExit = false;
                exitCode = 128 + WTERMSIG(status);
            }
        }
    }
};

Subprocess::Subprocess() : m_impl(new Impl) {}

Subprocess::~Subprocess() {
    if (isRunning()) {
        kill();
        waitForFinished(2000);
    }
    m_impl->closeAll();
    delete m_impl;
}

bool Subprocess::start(const std::string& executable,
                       const std::vector<std::string>& args,
                       std::string* error) {
    m_impl->abortRequested.store(false, std::memory_order_release);
    m_impl->closeAll();
    m_impl->pid = -1;
    m_impl->exited = false;
    m_impl->exitCode = -1;
    m_impl->normalExit = true;

    int inPipe[2] = {-1, -1};
    int outPipe[2] = {-1, -1};
    int errPipe[2] = {-1, -1};
    if (::pipe(inPipe) != 0 || ::pipe(outPipe) != 0 || ::pipe(errPipe) != 0) {
        if (error) *error = std::strerror(errno);
        for (int fd : {inPipe[0], inPipe[1], outPipe[0], outPipe[1], errPipe[0], errPipe[1]}) {
            if (fd >= 0) ::close(fd);
        }
        return false;
    }

    const pid_t pid = ::fork();
    if (pid < 0) {
        if (error) *error = std::strerror(errno);
        for (int fd : {inPipe[0], inPipe[1], outPipe[0], outPipe[1], errPipe[0], errPipe[1]}) {
            ::close(fd);
        }
        return false;
    }

    if (pid == 0) {
        ::setpgid(0, 0);
#if defined(__linux__)
        prctl(PR_SET_PDEATHSIG, SIGTERM);
#endif
        ::dup2(inPipe[0], STDIN_FILENO);
        ::dup2(outPipe[1], STDOUT_FILENO);
        ::dup2(errPipe[1], STDERR_FILENO);
        for (int fd : {inPipe[0], inPipe[1], outPipe[0], outPipe[1], errPipe[0], errPipe[1]}) {
            ::close(fd);
        }
        std::vector<char*> argv;
        argv.reserve(args.size() + 2);
        argv.push_back(const_cast<char*>(executable.c_str()));
        for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        ::execvp(executable.c_str(), argv.data());
        ::_exit(127);
    }

    ::close(inPipe[0]);
    ::close(outPipe[1]);
    ::close(errPipe[1]);
    setNonBlocking(outPipe[0]);
    setNonBlocking(errPipe[0]);

    m_impl->pid = pid;
    m_impl->stdinFd = inPipe[1];
    m_impl->stdoutFd = outPipe[0];
    m_impl->stderrFd = errPipe[0];
    return true;
}

bool Subprocess::isRunning() const {
    if (m_impl->pid <= 0) return false;
    m_impl->pollExitLocked();
    return !m_impl->exited;
}

bool Subprocess::writeStdin(std::string_view bytes) {
    if (m_impl->stdinFd < 0) return false;
    size_t offset = 0;
    while (offset < bytes.size()) {
        const ssize_t n = ::write(m_impl->stdinFd, bytes.data() + offset, bytes.size() - offset);
        if (n <= 0) {
            if (errno == EINTR) continue;
            return false;
        }
        offset += static_cast<size_t>(n);
    }
    return true;
}

void Subprocess::closeStdin() {
    if (m_impl->stdinFd >= 0) {
        ::close(m_impl->stdinFd);
        m_impl->stdinFd = -1;
    }
}

void Subprocess::readAvailable(std::string& outAppend, std::string& errAppend) {
    drainPosixFd(m_impl->stdoutFd, outAppend);
    drainPosixFd(m_impl->stderrFd, errAppend);
}

bool Subprocess::waitForActivity(int timeoutMs, std::string& outAppend, std::string& errAppend) {
    struct pollfd fds[2];
    fds[0].fd = m_impl->stdoutFd;
    fds[0].events = POLLIN;
    fds[1].fd = m_impl->stderrFd;
    fds[1].events = POLLIN;
    ::poll(fds, 2, timeoutMs);
    const size_t before = outAppend.size() + errAppend.size();
    readAvailable(outAppend, errAppend);
    return (outAppend.size() + errAppend.size()) > before;
}

bool Subprocess::waitForFinished(int timeoutMs) {
    if (m_impl->pid <= 0) return true;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (isRunning()) {
        if (timeoutMs >= 0 && std::chrono::steady_clock::now() >= deadline) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return true;
}

void Subprocess::kill() {
    std::lock_guard lock(m_impl->handleMutex);
    if (m_impl->pid > 0 && !m_impl->exited) {
        ::kill(-m_impl->pid, SIGKILL);
        ::kill(m_impl->pid, SIGKILL);
    }
}

void Subprocess::requestAbort() {
    m_impl->abortRequested.store(true, std::memory_order_release);
    kill();
}

bool Subprocess::isAbortRequested() const noexcept {
    return m_impl->abortRequested.load(std::memory_order_acquire);
}

int Subprocess::exitCode() const {
    m_impl->pollExitLocked();
    return m_impl->exitCode;
}

bool Subprocess::exitedNormally() const {
    m_impl->pollExitLocked();
    return m_impl->normalExit;
}

#endif

}  // namespace ege
