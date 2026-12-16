#pragma once

#include <string>
#include <string_view>

#include "common/CommonExport.h"

namespace ege {

/// Absolute UTF-8 path to the running executable.
EGECOMMON_EXPORT std::string executablePath();

/// Directory containing the running executable (UTF-8, forward slashes).
EGECOMMON_EXPORT std::string executableDir();

/// Persistent application local data directory (created if missing).
EGECOMMON_EXPORT std::string appLocalDataDir();

/// Optional override used by automated tests so they never pollute user settings.
EGECOMMON_EXPORT void setAppLocalDataDirOverride(std::string dir);

/// OS temporary directory (UTF-8, forward slashes).
EGECOMMON_EXPORT std::string tempDir();

/// Searches system PATH for an executable (returns empty if not found).
EGECOMMON_EXPORT std::string findExecutableInPath(std::string_view executableName);

/// Detects OS UI language ("pt-BR" or "en-US").
EGECOMMON_EXPORT std::string systemLanguageCode();

/// Detects whether OS prefers dark mode.
EGECOMMON_EXPORT bool systemPrefersDark();

}  // namespace ege
