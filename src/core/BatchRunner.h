#pragma once
#include <QObject>
#include <atomic>
#include <functional>
#include "CoreLibExport.h"
#include "exiftool/ExifToolCommand.h"

class ExifToolSession;

// Runs a prepared batch of writes through one ExifTool session.
//
// run() blocks, so it belongs on a worker thread. It reports progress as it
// goes rather than returning a verdict at the end, because a single file here
// can legitimately take minutes.
//
// Files are sent one command at a time, not batched. ExifTool would happily take
// hundreds of paths per command, but then one rejected file taints the whole
// group's exit status and there is no way to say which one failed.
class CORELIB_EXPORT BatchRunner : public QObject {
    Q_OBJECT
public:
    struct Item {
        QString path;
        qint64 sizeBytes = 0;
        ExifToolCommand command;
        std::function<bool(QString* error)> preAction;
        std::function<bool(QString* error)> postAction;
    };

    struct Outcome {
        QString path;
        bool ok = false;
        QString message;  // the first warning or error, when there is one
    };

    explicit BatchRunner(QObject* parent = nullptr);
    ~BatchRunner() override;

    bool start(const QString& exifToolPath, QString* error = nullptr);
    void stop();
    bool isRunning() const;

    void run(const QList<Item>& items);

    // Safe to call from another thread. Checked between files - a rewrite
    // already in progress is allowed to finish rather than leaving a truncated
    // temporary behind.
    void requestCancel();

    // Scaled to the file: a 9.8 GB rewrite measured 42 s, so the allowance is
    // generous but not unbounded.
    static int timeoutForSize(qint64 bytes);

signals:
    void fileStarted(const QString& path, int index, int total);
    void fileFinished(const BatchRunner::Outcome& outcome);
    void batchFinished(int succeeded, int failed, bool cancelled);

private:
    ExifToolSession* m_session = nullptr;
    std::atomic_bool m_cancelRequested{false};
};
