#pragma once

#include <string>
#include <string_view>

namespace ege {

/// Absolute UTF-8 path to the running executable.
std::string executablePath();

/// Directory containing the running executable (UTF-8, forward slashes).
std::string executableDir();

/// Persistent application local data directory (created if missing).
std::string appLocalDataDir();

/// Optional override used by automated tests so they never pollute user settings.
void setAppLocalDataDirOverride(std::string dir);

/// OS temporary directory (UTF-8, forward slashes).
std::string tempDir();

/// Searches system PATH for an executable (returns empty if not found).
std::string findExecutableInPath(std::string_view executableName);

/// Detects OS UI language ("pt-BR" or "en-US").
std::string systemLanguageCode();

/// Detects whether OS prefers dark mode.
bool systemPrefersDark();

}  // namespace ege
