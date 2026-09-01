#pragma once
#include <QObject>
#include <QStringList>
#include <atomic>

#include "core/BatchRunner.h"
#include "ui/AppLibExport.h"

class QThread;

// Owns the worker thread that writes.
//
// The batch has to be off the GUI thread for the same reason reading is: one
// multi-gigabyte file takes tens of seconds, and a frozen window during a
// destructive operation is the worst possible moment to look crashed.
class APPLIB_EXPORT ExportController : public QObject {
    Q_OBJECT
public:
    explicit ExportController(QObject* parent = nullptr);
    ~ExportController() override;

    void start(const QString& exifToolPath, const QList<BatchRunner::Item>& items);
    void cancel();
    bool isBusy() const { return m_busy.load(); }

signals:
    void progress(int done, int total, const QString& currentFile);
    void fileFinished(const BatchRunner::Outcome& outcome);
    void finished(int succeeded, int failed, bool cancelled);
    void failedToStart(const QString& message);

private:
    QThread* m_thread = nullptr;
    BatchRunner* m_runner = nullptr;
    // Written on the worker thread, read on the GUI thread.
    std::atomic_bool m_busy{false};
    int m_total = 0;
};
