#include "exiftool/ExifToolLocator.h"

#include "common/I18n.h"
#include "common/PlatformPaths.h"
#include "common/Subprocess.h"
#include "common/Utf8.h"

#include <algorithm>
#include <chrono>
#include <vector>

namespace {

#if defined(_WIN32)
constexpr const char* kExecutableName = "exiftool.exe";
#else
constexpr const char* kExecutableName = "exiftool";
#endif

constexpr int kVersionProbeTimeoutMs = 10000;

}  // namespace

double ExifToolLocator::minimumVersion() {
    return 13.0;
}

std::string ExifToolLocator::bundledPath() {
    return ege::toNativeSeparators(
        ege::joinPath(ege::joinPath(ege::executableDir(), "exiftool"), kExecutableName));
}

std::string ExifToolLocator::queryVersion(const std::string& executable, std::string* error) {
    ege::Subprocess proc;
    std::string startErr;
    if (!proc.start(executable, {"-ver"}, &startErr)) {
        if (error) {
            *error = ege::arg2(ege::tr("ExifToolLocator", "Could not start '%1': %2"),
                               executable, startErr);
        }
        return {};
    }
    proc.closeStdin();

    std::string out, err;
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(kVersionProbeTimeoutMs);
    while (proc.isRunning()) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) {
            proc.kill();
            proc.waitForFinished(2000);
            if (error) {
                *error = ege::arg1(ege::tr("ExifToolLocator", "'%1' did not answer -ver in time."),
                                   executable);
            }
            return {};
        }
        const int rem = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count());
        proc.waitForActivity(std::min(rem, 50), out, err);
    }
    proc.readAvailable(out, err);

    if (!proc.exitedNormally() || proc.exitCode() != 0) {
        if (error) {
            *error = ege::arg2(ege::tr("ExifToolLocator", "'%1 -ver' exited with code %2."),
                               executable, std::to_string(proc.exitCode()));
        }
        return {};
    }

    const std::string version = ege::trim(out);
    if (version.empty()) {
        if (error) {
            *error = ege::arg1(ege::tr("ExifToolLocator", "'%1 -ver' produced no output."),
                               executable);
        }
        return {};
    }
    return version;
}

ExifToolLocator::Result ExifToolLocator::locate(const std::string& configuredOverride) {
    struct Candidate {
        std::string path;
        std::string label;
    };

    std::vector<Candidate> candidates;
    if (!configuredOverride.empty()) {
        candidates.push_back({configuredOverride, ege::tr("ExifToolLocator", "configured path")});
    }
    candidates.push_back({bundledPath(), ege::tr("ExifToolLocator", "bundled copy")});

    const std::string onPath = ege::findExecutableInPath(kExecutableName);
    if (!onPath.empty()) {
        candidates.push_back({onPath, ege::tr("ExifToolLocator", "PATH")});
    }

    std::vector<std::string> failures;
    for (const Candidate& candidate : candidates) {
        if (!ege::fileExists(candidate.path)) {
            failures.push_back(ege::arg2(
                ege::tr("ExifToolLocator", "%1: '%2' does not exist"),
                candidate.label, candidate.path));
            continue;
        }

        std::string probeError;
        const std::string version = queryVersion(candidate.path, &probeError);
        if (version.empty()) {
            failures.push_back(ege::arg2(
                ege::tr("ExifToolLocator", "%1: %2"), candidate.label, probeError));
            continue;
        }

        bool numeric = false;
        double numericVersion = ege::parseDouble(version, &numeric);
        if (!numeric) {
            const auto parts = ege::split(version, '.', false);
            if (parts.size() >= 2) {
                numericVersion = ege::parseDouble(parts[0] + "." + parts[1], &numeric);
            }
        }
        if (numeric && numericVersion < minimumVersion()) {
            failures.push_back(ege::arg3(
                ege::tr("ExifToolLocator", "%1: version %2 is older than the required %3"),
                candidate.label, version, ege::formatDouble(minimumVersion(), 1)));
            continue;
        }

        return {candidate.path, version, {}};
    }

    Result result;
    result.error = failures.empty()
        ? ege::tr("ExifToolLocator", "No exiftool binary was found.")
        : ege::arg1(ege::tr("ExifToolLocator", "No usable exiftool binary was found:\n%1"),
                    ege::join(failures, "\n"));
    return result;
}
