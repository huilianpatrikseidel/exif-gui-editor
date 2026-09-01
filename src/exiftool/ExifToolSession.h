#pragma once
#include <QJsonArray>
#include <QObject>
#include <QString>
#include "ExifToolCommand.h"
#include "ExifToolLibExport.h"

class QProcess;

struct EXIFTOOLLIB_EXPORT ExifToolResult {
    // The command did what it was asked to do.
    //
    // Not simply `status == 0`. ExifTool exits 0 and reports "1 image files
    // updated" even when it rejected individual tags with warnings - a command
    // that writes ten date tags and has seven refused still looks like success
    // by exit status alone. In a batch that is silent partial corruption, so a
    // severe warning counts as failure here. Callers that want the raw code
    // have `status`.
    bool ok = false;

    // ExifTool's exit status for this command, as reported by -echo4 ${status}.
    // 0 success, 1 an error occurred, 2 nothing to do.
    int status = -1;

    // "Warning: ..." lines lifted out of stderr, in order.
    QStringList warnings;

    // True when any warning is not marked [minor]. ExifTool uses that prefix for
    // the ones it considers safe to ignore.
    bool hasSevereWarnings() const;

    QString stdOut;
    QString stdErr;

    // Parsed when the command asked for JSON. One object per file.
    QJsonArray json;

    // Set when the session could not complete the exchange at all: the process
    // died, or the deadline passed. Distinct from an ExifTool-level error
    // because it means the session is no longer trustworthy.
    QString transportError;

    // stdErr minus the noise, for showing next to a file in the grid.
    QString firstError() const;
};

// A persistent ExifTool process driven over stdin/stdout.
//
// ExifTool is Perl: starting it costs roughly 300 ms, which is ruinous across a
// few thousand files. `-stay_open True -@ -` keeps one process alive and brings
// that down to a few milliseconds per command. Piping the arguments also
// sidesteps Windows command-line length limits and quoting entirely - every
// argument is its own line, so a path with spaces, quotes or accents needs no
// escaping.
//
// run() blocks. That is deliberate: it is called from BatchRunner's worker
// thread, where blocking is simpler and safer than an async state machine, and
// a multi-gigabyte rewrite takes minutes anyway. Do not call it on the GUI
// thread.
class EXIFTOOLLIB_EXPORT ExifToolSession : public QObject {
    Q_OBJECT
public:
    explicit ExifToolSession(QObject* parent = nullptr);
    ~ExifToolSession() override;

    // Starts the process and verifies it answers. Safe to call when already
    // running: it is a no-op that returns true.
    bool start(const QString& executable, QString* error = nullptr);

    // Writes "-stay_open\nFalse\n" so ExifTool exits normally, then waits.
    void stop();

    bool isRunning() const;
    QString executable() const { return m_executable; }

    ExifToolResult run(const ExifToolCommand& command, int timeoutMs = 0);

    // 10 minutes. A 9.8 GB rewrite is disk-bound and can legitimately take
    // several; callers processing large files should raise it further.
    static int defaultTimeoutMs();

signals:
    // The process went away outside of stop(). The session is dead until
    // start() is called again.
    void crashed(const QString& reason);

private:
    ExifToolResult transportFailure(const QString& reason);

    QProcess* m_process = nullptr;
    QString m_executable;
    int m_sequence = 0;
};
