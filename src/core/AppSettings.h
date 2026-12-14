#pragma once

#include <mutex>
#include <string>
#include <vector>

#include "core/CoreLibExport.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"

struct CORELIB_EXPORT RenamePreset {
    std::string name;
    std::string mask;
};

struct CORELIB_EXPORT WorkflowPreset {
    std::string name;
    bool applyRename = false;
    std::string renameMask;
    bool applyMetadata = false;
    MetadataChange metadata;
    bool applyPrivacy = false;
    PrivacyChange privacy;
    bool applyWatermark = false;
    bool watermarkEnabled = false;
    std::string watermarkText;
    int watermarkPosition = 3;
    int watermarkSizePercent = 4;
    double watermarkOpacity = 0.72;
    std::string watermarkColorHex = "#FFFFFFFF";
    bool watermarkDropShadow = true;
};

// Persistent user preferences backed by config.json in appLocalDataDir(),
// with automatic one-time migration from legacy Qt config.ini.
class CORELIB_EXPORT AppSettings {
public:
    static AppSettings& instance();

    // Reloads from disk (useful in tests after changing appLocalDataDirOverride).
    void reload();

    [[nodiscard]] std::string exifToolPath() const;
    void setExifToolPath(const std::string& path);

    [[nodiscard]] bool quickTimeUtc() const;
    void setQuickTimeUtc(bool enabled);

    [[nodiscard]] bool showPlaceNames() const;
    void setShowPlaceNames(bool enabled);

    [[nodiscard]] bool createBackup() const;
    void setCreateBackup(bool enabled);

    [[nodiscard]] bool preserveFileModified() const;
    void setPreserveFileModified(bool enabled);

    [[nodiscard]] std::string lastSourceFolder() const;
    void setLastSourceFolder(const std::string& path);

    [[nodiscard]] std::string theme() const;
    void setTheme(const std::string& themeName);

    [[nodiscard]] std::string language() const;
    void setLanguage(const std::string& lang);

    [[nodiscard]] std::string appearanceJson() const;
    void setAppearanceJson(const std::string& jsonStr);

    [[nodiscard]] bool autoCheckUpdates() const;
    void setAutoCheckUpdates(bool enabled);

    [[nodiscard]] std::string skippedUpdateVersion() const;
    void setSkippedUpdateVersion(const std::string& version);

    [[nodiscard]] std::vector<RenamePreset> userRenamePresets() const;
    void setUserRenamePresets(const std::vector<RenamePreset>& presets);

    [[nodiscard]] std::vector<WorkflowPreset> userWorkflowPresets() const;
    void setUserWorkflowPresets(const std::vector<WorkflowPreset>& presets);

private:
    AppSettings();
    void loadLocked();
    void saveLocked() const;
    bool migrateFromLegacyIniLocked(const std::string& iniPath);

    mutable std::mutex m_mutex;
    std::string m_exifToolPath;
    bool m_quickTimeUtc = true;
    bool m_showPlaceNames = true;
    bool m_createBackup = false;
    bool m_preserveFileModified = false;
    std::string m_lastSourceFolder;
    std::string m_theme = "dark";
    std::string m_language = "system";
    std::string m_appearanceJson;
    bool m_autoCheckUpdates = true;
    std::string m_skippedUpdateVersion;
    std::vector<RenamePreset> m_userRenamePresets;
    std::vector<WorkflowPreset> m_userWorkflowPresets;
};
