#include "ExifToolSession.h"

#include <QDeadlineTimer>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QProcess>

#ifdef Q_OS_WIN
#include <windows.h>

namespace {
HANDLE getSessionJobObject() {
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
}  // namespace
#endif

namespace {

// How long to wait for the process itself to appear or go away.
constexpr int kProcessControlTimeoutMs = 10000;

// Poll interval while waiting for a reply. Short enough to stay responsive,
// long enough not to spin.
constexpr int kPollIntervalMs = 50;

QString readySentinel(int sequence) {
    return QString("{ready%1}").arg(sequence);
}

QString errorSentinel(int sequence) {
    return QString("{readyerr%1}").arg(sequence);
}

}  // namespace

bool ExifToolResult::hasSevereWarnings() const {
    for (const QString& warning : warnings) {
        if (!warning.contains("[minor]")) return true;
    }
    return false;
}

QString ExifToolResult::firstError() const {
    const QStringList lines = stdErr.split('\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) continue;
        if (trimmed.startsWith("{readyerr")) continue;
        return trimmed;
    }
    return transportError;
}

int ExifToolSession::defaultTimeoutMs() {
    return 600000;
}

ExifToolSession::ExifToolSession(QObject* parent) : QObject(parent) {}

ExifToolSession::~ExifToolSession() {
    stop();
}

bool ExifToolSession::isRunning() const {
    return m_process && m_process->state() == QProcess::Running;
}

bool ExifToolSession::start(const QString& executable, QString* error) {
    if (isRunning()) return true;

    delete m_process;
    m_process = new QProcess(this);
    m_process->setProgram(executable);
    m_process->setArguments({"-stay_open", "True", "-@", "-"});
    m_process->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_process, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                // stop() clears m_process before waiting, so reaching here means
                // ExifTool went away on its own.
                if (!m_process) return;
                emit crashed(exitStatus == QProcess::CrashExit
                                 ? tr("ExifTool crashed.")
                                 : tr("ExifTool exited unexpectedly with code %1.")
                                       .arg(exitCode));
            });

    m_process->start();
    if (!m_process->waitForStarted(kProcessControlTimeoutMs)) {
        if (error) {
            *error = tr("Could not start '%1': %2")
                         .arg(executable, m_process->errorString());
        }
        delete m_process;
        m_process = nullptr;
        return false;
    }

#ifdef Q_OS_WIN
    // Bind to the Job Object so the OS guarantees child termination even on hard crash/kill.
    HANDLE job = getSessionJobObject();
    if (job && m_process->processId() > 0) {
        HANDLE hProcess = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE,
                                      static_cast<DWORD>(m_process->processId()));
        if (hProcess) {
            AssignProcessToJobObject(job, hProcess);
            CloseHandle(hProcess);
        }
    }
#endif

    m_executable = executable;
    m_sequence = 0;

    // Prove the pipe works before anyone depends on it. A process that starts
    // but never answers is worse than one that fails to start.
    ExifToolCommand probe;
    probe.add("-ver");
    const ExifToolResult result = run(probe, kProcessControlTimeoutMs);
    if (!result.ok) {
        if (error) {
            *error = tr("'%1' started but did not answer: %2")
                         .arg(executable, result.transportError.isEmpty()
                                              ? result.firstError()
                                              : result.transportError);
        }
        stop();
        return false;
    }

    return true;
}

void ExifToolSession::stop() {
    if (!m_process) return;

    QProcess* process = m_process;
    m_process = nullptr;  // stops the finished handler reporting a crash

    if (process->state() == QProcess::Running) {
        // The documented shutdown: ExifTool finishes what it has and exits.
        process->write("-stay_open\nFalse\n");
        process->closeWriteChannel();
        if (!process->waitForFinished(kProcessControlTimeoutMs)) {
            process->kill();
            process->waitForFinished(kProcessControlTimeoutMs);
        }
    }

    delete process;
    m_executable.clear();
}

ExifToolResult ExifToolSession::transportFailure(const QString& reason) {
    ExifToolResult result;
    result.transportError = reason;
    return result;
}

ExifToolResult ExifToolSession::run(const ExifToolCommand& command, int timeoutMs) {
    if (!isRunning()) {
        return transportFailure(tr("The ExifTool session is not running."));
    }
    if (timeoutMs <= 0) timeoutMs = defaultTimeoutMs();

    const int sequence = ++m_sequence;
    const QString ready = readySentinel(sequence);
    const QString readyErr = errorSentinel(sequence);

    QStringList lines = command.arguments();
    // -echo4 prints to stderr *after* processing, and ${status} carries the exit
    // status of this command. Without it there is no way to tell an empty stderr
    // from a stderr that has not arrived yet.
    lines << "-echo4" << QString("%1 ${status}").arg(readyErr);
    lines << QString("-execute%1").arg(sequence);

    QByteArray payload;
    for (const QString& line : lines) {
        payload += line.toUtf8();  // never toLocal8Bit - see CLAUDE.md
        payload += '\n';
    }

    if (m_process->write(payload) != payload.size()) {
        return transportFailure(tr("Could not write to ExifTool's stdin."));
    }

    // Accumulate bytes, not QStrings. A read can split a multi-byte UTF-8
    // sequence, and decoding each chunk separately turns every accented path in
    // the output into replacement characters. Decode once, at the end.
    QByteArray out;
    QByteArray err;
    const QByteArray readyBytes = ready.toUtf8();
    const QByteArray readyErrBytes = readyErr.toUtf8();
    QDeadlineTimer deadline(timeoutMs);

    // Both channels have to be drained every pass: waitForReadyRead only reports
    // the current read channel, and a reply can complete on either one first.
    forever {
        out += m_process->readAllStandardOutput();
        err += m_process->readAllStandardError();

        if (out.contains(readyBytes) && err.contains(readyErrBytes)) break;

        if (m_process->state() != QProcess::Running) {
            return transportFailure(tr("ExifTool exited while handling the command."));
        }
        if (deadline.hasExpired()) {
            return transportFailure(
                tr("ExifTool did not answer within %1 s.").arg(timeoutMs / 1000));
        }

        m_process->waitForReadyRead(kPollIntervalMs);
    }

    ExifToolResult result;

    // "{readyerr7} 0" - everything before the sentinel is the real stderr.
    const qsizetype errIndex = err.indexOf(readyErrBytes);
    const QString statusText =
        QString::fromUtf8(err.mid(errIndex + readyErrBytes.size())).trimmed();
    bool parsed = false;
    const int status = statusText.section(' ', 0, 0).toInt(&parsed);
    result.status = parsed ? status : -1;
    result.stdErr = QString::fromUtf8(err.left(errIndex)).trimmed();

    result.stdOut = QString::fromUtf8(out.left(out.indexOf(readyBytes))).trimmed();

    const QStringList errLines = result.stdErr.split('\n', Qt::SkipEmptyParts);
    for (const QString& line : errLines) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith("Warning:", Qt::CaseInsensitive)) result.warnings << trimmed;
    }

    result.ok = (result.status == 0) && !result.hasSevereWarnings();

    if (command.wantsJson() && !result.stdOut.isEmpty()) {
        QJsonParseError parseError;
        const QJsonDocument document =
            QJsonDocument::fromJson(result.stdOut.toUtf8(), &parseError);
        if (parseError.error != QJsonParseError::NoError) {
            result.ok = false;
            result.transportError =
                tr("ExifTool returned malformed JSON: %1").arg(parseError.errorString());
        } else {
            result.json = document.array();
        }
    }

    return result;
}
