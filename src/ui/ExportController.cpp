#include "ExportController.h"

#include <QThread>

ExportController::ExportController(QObject* parent) : QObject(parent) {
    qRegisterMetaType<BatchRunner::Item>("BatchRunner::Item");
    qRegisterMetaType<BatchRunner::Outcome>("BatchRunner::Outcome");
    qRegisterMetaType<QList<BatchRunner::Item>>("QList<BatchRunner::Item>");

    m_thread = new QThread(this);
    m_runner = new BatchRunner;
    m_runner->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, m_runner, &QObject::deleteLater);

    connect(m_runner, &BatchRunner::fileStarted, this,
            [this](const QString& path, int index, int total) {
                emit progress(index, total, path);
            });
    connect(m_runner, &BatchRunner::fileFinished, this,
            &ExportController::fileFinished);
    connect(m_runner, &BatchRunner::batchFinished, this,
            [this](int succeeded, int failed, bool cancelled) {
                m_busy.store(false);
                emit progress(m_total, m_total, QString());
                emit finished(succeeded, failed, cancelled);
            });

    m_thread->start();
}

ExportController::~ExportController() {
    if (!m_thread) return;
    cancel();
    // Functor form, not the string form: BatchRunner::stop() is a plain method
    // and the name lookup failed silently, leaving exiftool running until the
    // thread died with it.
    QMetaObject::invokeMethod(
        m_runner, [this]() { m_runner->stop(); }, Qt::BlockingQueuedConnection);
    m_thread->quit();
    m_thread->wait();
}

void ExportController::start(const QString& exifToolPath,
                             const QList<BatchRunner::Item>& items) {
    if (m_busy.load() || items.isEmpty()) return;

    m_busy.store(true);
    m_total = items.size();

    // Starting the session is itself blocking, so it happens on the worker too.
    QMetaObject::invokeMethod(m_runner, [this, exifToolPath, items]() {
        QString error;
        if (!m_runner->start(exifToolPath, &error)) {
            m_busy.store(false);
            emit failedToStart(error);
            return;
        }
        m_runner->run(items);
    });
}

void ExportController::cancel() {
    if (m_runner) m_runner->requestCancel();
}
