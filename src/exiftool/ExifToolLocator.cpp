#include "ExifToolLocator.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace {

#ifdef Q_OS_WIN
constexpr const char* kExecutableName = "exiftool.exe";
#else
constexpr const char* kExecutableName = "exiftool";
#endif

// -ver is the cheapest possible liveness check: no file is opened, and a
// mismatched or broken install fails here instead of mid-batch.
constexpr int kVersionProbeTimeoutMs = 10000;

}  // namespace

double ExifToolLocator::minimumVersion() {
    return 13.0;
}

QString ExifToolLocator::bundledPath() {
    const QDir appDir(QCoreApplication::applicationDirPath());
    return QDir::toNativeSeparators(appDir.filePath(QString("exiftool/") + kExecutableName));
}

QString ExifToolLocator::queryVersion(const QString& executable, QString* error) {
    QProcess process;
    process.start(executable, {"-ver"});

    if (!process.waitForStarted(kVersionProbeTimeoutMs)) {
        if (error) *error = QObject::tr("Could not start '%1': %2")
                                .arg(executable, process.errorString());
        return {};
    }
    if (!process.waitForFinished(kVersionProbeTimeoutMs)) {
        process.kill();
        process.waitForFinished();
        if (error) *error = QObject::tr("'%1' did not answer -ver in time.").arg(executable);
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) *error = QObject::tr("'%1 -ver' exited with code %2.")
                                .arg(executable).arg(process.exitCode());
        return {};
    }

    const QString version = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    if (version.isEmpty()) {
        if (error) *error = QObject::tr("'%1 -ver' produced no output.").arg(executable);
        return {};
    }
    return version;
}

ExifToolLocator::Result ExifToolLocator::locate(const QString& configuredOverride) {
    struct Candidate {
        QString path;
        QString label;
    };

    QList<Candidate> candidates;
    if (!configuredOverride.isEmpty()) {
        candidates.append({configuredOverride, QObject::tr("configured path")});
    }
    candidates.append({bundledPath(), QObject::tr("bundled copy")});

    const QString onPath = QStandardPaths::findExecutable(QString::fromLatin1(kExecutableName));
    if (!onPath.isEmpty()) {
        candidates.append({onPath, QObject::tr("PATH")});
    }

    QStringList failures;
    for (const Candidate& candidate : candidates) {
        if (!QFileInfo::exists(candidate.path)) {
            failures << QObject::tr("%1: '%2' does not exist")
                            .arg(candidate.label, candidate.path);
            continue;
        }

        QString probeError;
        const QString version = queryVersion(candidate.path, &probeError);
        if (version.isEmpty()) {
            failures << QObject::tr("%1: %2").arg(candidate.label, probeError);
            continue;
        }

        // "13.59" parses straight to a double; a suffixed build such as
        // "13.59.1" would not, so fall back to the major.minor prefix.
        bool numeric = false;
        double numericVersion = version.toDouble(&numeric);
        if (!numeric) {
            const QStringList parts = version.split('.');
            if (parts.size() >= 2) {
                numericVersion = QString("%1.%2").arg(parts[0], parts[1]).toDouble(&numeric);
            }
        }
        if (numeric && numericVersion < minimumVersion()) {
            failures << QObject::tr("%1: version %2 is older than the required %3")
                            .arg(candidate.label, version)
                            .arg(minimumVersion(), 0, 'f', 1);
            continue;
        }

        return {candidate.path, version, {}};
    }

    Result result;
    result.error = failures.isEmpty()
                       ? QObject::tr("No exiftool binary was found.")
                       : QObject::tr("No usable exiftool binary was found:\n%1")
                             .arg(failures.join('\n'));
    return result;
}
