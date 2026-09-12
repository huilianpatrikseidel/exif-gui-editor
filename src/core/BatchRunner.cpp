#include "BatchRunner.h"

#include "exiftool/ExifToolSession.h"

BatchRunner::BatchRunner(QObject* parent) : QObject(parent) {}

BatchRunner::~BatchRunner() {
    stop();
}

int BatchRunner::timeoutForSize(qint64 bytes) {
    // One minute of headroom plus an allowance of 10 MB/s, which is several
    // times slower than the 9.8 GB file actually rewrote at. Slow enough to
    // cover a network drive, bounded enough that a hung ExifTool is noticed.
    constexpr qint64 kBytesPerSecond = 10 * 1024 * 1024;
    const qint64 allowance = (bytes / kBytesPerSecond) * 1000;
    return static_cast<int>(
        qBound<qint64>(qint64(60000), qint64(60000) + allowance, qint64(3600000)));
}

bool BatchRunner::start(const QString& exifToolPath, QString* error) {
    if (!m_session) m_session = new ExifToolSession(this);
    return m_session->start(exifToolPath, error);
}

void BatchRunner::stop() {
    if (m_session) m_session->stop();
}

bool BatchRunner::isRunning() const {
    return m_session && m_session->isRunning();
}

void BatchRunner::requestCancel() {
    m_cancelRequested.store(true);
}

void BatchRunner::run(const QList<Item>& items) {
    m_cancelRequested.store(false);

    int succeeded = 0;
    int failed = 0;
    bool cancelled = false;

    for (int index = 0; index < items.size(); ++index) {
        if (m_cancelRequested.load()) {
            cancelled = true;
            break;
        }

        const Item& item = items.at(index);
        emit fileStarted(item.path, index, items.size());

        Outcome outcome;
        outcome.path = item.path;

        if (item.preAction) {
            QString preError;
            if (!item.preAction(&preError)) {
                outcome.ok = false;
                outcome.message = preError.isEmpty() ? tr("Pre-processing action failed.") : preError;
                ++failed;
                emit fileFinished(outcome);
                continue;
            }
        }

        if (item.command.isEmpty()) {
            if (item.postAction) {
                QString postError;
                if (!item.postAction(&postError)) {
                    outcome.ok = false;
                    outcome.message = postError.isEmpty() ? tr("Post-processing action failed.") : postError;
                    ++failed;
                    emit fileFinished(outcome);
                    continue;
                }
            }
            outcome.ok = true;
            ++succeeded;
            emit fileFinished(outcome);
            continue;
        }

        if (!isRunning()) {
            outcome.message = tr("The ExifTool session is not running.");
            ++failed;
            emit fileFinished(outcome);
            continue;
        }

        const ExifToolResult result =
            m_session->run(item.command, timeoutForSize(item.sizeBytes));

        outcome.ok = result.ok;
        if (!result.ok) {
            // firstError() already prefers a real message over the transport
            // one, which is what the grid should show next to the file.
            outcome.message = result.firstError();
            ++failed;
        } else {
            if (item.postAction) {
                QString postError;
                if (!item.postAction(&postError)) {
                    outcome.ok = false;
                    outcome.message = postError.isEmpty() ? tr("Post-processing action failed.") : postError;
                    ++failed;
                    emit fileFinished(outcome);
                    continue;
                }
            }
            ++succeeded;
        }
        emit fileFinished(outcome);
    }

    emit batchFinished(succeeded, failed, cancelled);
}
