#include "core/AppSettings.h"

#include "common/PlatformPaths.h"
#include "common/Utf8.h"
#include "core/FileUtils.h"

#include <fstream>
#include <nlohmann/json.hpp>

namespace {

bool parseBoolStr(std::string_view v, bool fallback) {
    const std::string s = ege::toLowerAscii(ege::trim(v));
    if (s == "true" || s == "1" || s == "yes") return true;
    if (s == "false" || s == "0" || s == "no") return false;
    return fallback;
}

std::string unquoteIniValue(std::string s) {
    s = ege::trim(s);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        s = s.substr(1, s.size() - 2);
        s = ege::replaceAll(s, "\\\"", "\"");
        s = ege::replaceAll(s, "\\\\", "\\");
    }
    return s;
}

}  // namespace

AppSettings& AppSettings::instance() {
    static AppSettings singleton;
    return singleton;
}

AppSettings::AppSettings() {
    std::lock_guard lock(m_mutex);
    loadLocked();
}

void AppSettings::reload() {
    std::lock_guard lock(m_mutex);
    m_exifToolPath.clear();
    m_quickTimeUtc = true;
    m_showPlaceNames = true;
    m_createBackup = false;
    m_preserveFileModified = false;
    m_lastSourceFolder.clear();
    m_theme = "dark";
    m_language = "system";
    m_autoCheckUpdates = true;
    m_skippedUpdateVersion.clear();
    m_userRenamePresets.clear();
    m_userWorkflowPresets.clear();
    loadLocked();
}

bool AppSettings::migrateFromLegacyIniLocked(const std::string& iniPath) {
    std::ifstream in(ege::pathFromUtf8(iniPath));
    if (!in.is_open()) return false;

    std::string section;
    std::string line;
    bool loadedAny = false;
    while (std::getline(in, line)) {
        line = ege::trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = ege::toLowerAscii(line.substr(1, line.size() - 2));
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = ege::toLowerAscii(ege::trim(line.substr(0, eq)));
        const std::string fullKey = section.empty() ? key : (section + "/" + key);
        const std::string val = unquoteIniValue(line.substr(eq + 1));
        loadedAny = true;

        if (fullKey == "exiftool/path") m_exifToolPath = val;
        else if (fullKey == "dates/quicktimeutc") m_quickTimeUtc = parseBoolStr(val, true);
        else if (fullKey == "geo/showplacenames") m_showPlaceNames = parseBoolStr(val, true);
        else if (fullKey == "output/createbackup") m_createBackup = parseBoolStr(val, false);
        else if (fullKey == "output/preservefilemodified") m_preserveFileModified = parseBoolStr(val, false);
        else if (fullKey == "paths/lastsource") m_lastSourceFolder = val;
        else if (fullKey == "ui/theme") m_theme = val.empty() ? "dark" : val;
        else if (fullKey == "ui/language") m_language = val.empty() ? "system" : val;
        else if (fullKey == "rename/userpresets" && !val.empty()) {
            const auto arr = nlohmann::json::parse(val, nullptr, false);
            if (arr.is_array()) {
                m_userRenamePresets.clear();
                for (const auto& item : arr) {
                    if (item.is_object()) {
                        RenamePreset p;
                        p.name = item.value("name", "");
                        p.mask = item.value("mask", "");
                        if (!p.name.empty() && !p.mask.empty()) {
                            m_userRenamePresets.push_back(std::move(p));
                        }
                    }
                }
            }
        }
    }
    return loadedAny;
}

void AppSettings::loadLocked() {
    const std::string dir = ege::appLocalDataDir();
    const std::string jsonPath = ege::joinPath(dir, "config.json");
    const std::string iniPath = ege::joinPath(dir, "config.ini");

    if (!ege::fileExists(jsonPath)) {
        if (ege::fileExists(iniPath) && migrateFromLegacyIniLocked(iniPath)) {
            saveLocked();
        }
        return;
    }

    std::ifstream in(ege::pathFromUtf8(jsonPath), std::ios::binary);
    if (!in.is_open()) return;

    const auto doc = nlohmann::json::parse(in, nullptr, false);
    if (!doc.is_object()) return;

    m_exifToolPath = doc.value("exiftool_path", std::string{});
    m_quickTimeUtc = doc.value("quicktime_utc", true);
    m_showPlaceNames = doc.value("show_place_names", true);
    m_createBackup = doc.value("create_backup", false);
    m_preserveFileModified = doc.value("preserve_file_modified", false);
    m_lastSourceFolder = doc.value("last_source_folder", std::string{});
    m_theme = doc.value("theme", std::string{"dark"});
    m_language = doc.value("language", std::string{"system"});
    m_appearanceJson = doc.value("appearance_json", std::string{});
    m_autoCheckUpdates = doc.value("auto_check_updates", true);
    m_skippedUpdateVersion = doc.value("skipped_update_version", std::string{});

    m_userRenamePresets.clear();
    if (doc.contains("user_rename_presets") && doc["user_rename_presets"].is_array()) {
        for (const auto& item : doc["user_rename_presets"]) {
            if (!item.is_object()) continue;
            RenamePreset p;
            p.name = item.value("name", "");
            p.mask = item.value("mask", "");
            if (!p.name.empty() && !p.mask.empty()) {
                m_userRenamePresets.push_back(std::move(p));
            }
        }
    }

    m_userWorkflowPresets.clear();
    if (doc.contains("user_workflow_presets") && doc["user_workflow_presets"].is_array()) {
        for (const auto& item : doc["user_workflow_presets"]) {
            if (!item.is_object()) continue;
            WorkflowPreset wp;
            wp.name = item.value("name", "");
            if (wp.name.empty()) continue;
            wp.applyRename = item.value("apply_rename", false);
            wp.renameMask = item.value("rename_mask", "");
            wp.applyMetadata = item.value("apply_metadata", false);
            if (item.contains("metadata") && item["metadata"].is_object()) {
                const auto& m = item["metadata"];
                wp.metadata.copyright = m.value("copyright", "");
                wp.metadata.creator = m.value("creator", "");
                wp.metadata.credit = m.value("credit", "");
                wp.metadata.caption = m.value("caption", "");
                if (m.contains("keywords") && m["keywords"].is_array()) {
                    for (const auto& kw : m["keywords"]) {
                        if (kw.is_string()) wp.metadata.keywords.push_back(kw.get<std::string>());
                    }
                }
                wp.metadata.timeZoneOffset = m.value("timezone_offset", "");
                wp.metadata.exifOrientation = m.value("exif_orientation", 0);
            }
            wp.applyPrivacy = item.value("apply_privacy", false);
            if (item.contains("privacy") && item["privacy"].is_object()) {
                const auto& pr = item["privacy"];
                wp.privacy.stripAll = pr.value("strip_all", false);
                wp.privacy.stripCameraIdentity = pr.value("strip_camera_identity", false);
                wp.privacy.stripGps = pr.value("strip_gps", false);
                wp.privacy.keepDates = pr.value("keep_dates", true);
            }
            wp.applyWatermark = item.value("apply_watermark", false);
            wp.watermarkEnabled = item.value("watermark_enabled", false);
            wp.watermarkText = item.value("watermark_text", "");
            wp.watermarkPosition = item.value("watermark_position", 3);
            wp.watermarkSizePercent = item.value("watermark_size_percent", 4);
            wp.watermarkOpacity = item.value("watermark_opacity", 0.72);
            wp.watermarkColorHex = item.value("watermark_color_hex", std::string{"#FFFFFFFF"});
            wp.watermarkDropShadow = item.value("watermark_drop_shadow", true);
            m_userWorkflowPresets.push_back(std::move(wp));
        }
    }
}

void AppSettings::saveLocked() const {
    const std::string dir = ege::appLocalDataDir();
    ege::createDirectories(dir);
    const std::string jsonPath = ege::joinPath(dir, "config.json");
    const std::string tmpPath = jsonPath + ".tmp";

    nlohmann::json presets = nlohmann::json::array();
    for (const auto& p : m_userRenamePresets) {
        presets.push_back({{"name", p.name}, {"mask", p.mask}});
    }

    nlohmann::json wfPresets = nlohmann::json::array();
    for (const auto& wp : m_userWorkflowPresets) {
        wfPresets.push_back({
            {"name", wp.name},
            {"apply_rename", wp.applyRename},
            {"rename_mask", wp.renameMask},
            {"apply_metadata", wp.applyMetadata},
            {"metadata", {
                {"copyright", wp.metadata.copyright},
                {"creator", wp.metadata.creator},
                {"credit", wp.metadata.credit},
                {"caption", wp.metadata.caption},
                {"keywords", wp.metadata.keywords},
                {"timezone_offset", wp.metadata.timeZoneOffset},
                {"exif_orientation", wp.metadata.exifOrientation},
            }},
            {"apply_privacy", wp.applyPrivacy},
            {"privacy", {
                {"strip_all", wp.privacy.stripAll},
                {"strip_camera_identity", wp.privacy.stripCameraIdentity},
                {"strip_gps", wp.privacy.stripGps},
                {"keep_dates", wp.privacy.keepDates},
            }},
            {"apply_watermark", wp.applyWatermark},
            {"watermark_enabled", wp.watermarkEnabled},
            {"watermark_text", wp.watermarkText},
            {"watermark_position", wp.watermarkPosition},
            {"watermark_size_percent", wp.watermarkSizePercent},
            {"watermark_opacity", wp.watermarkOpacity},
            {"watermark_color_hex", wp.watermarkColorHex},
            {"watermark_drop_shadow", wp.watermarkDropShadow},
        });
    }

    const nlohmann::json doc = {
        {"exiftool_path", m_exifToolPath},
        {"quicktime_utc", m_quickTimeUtc},
        {"show_place_names", m_showPlaceNames},
        {"create_backup", m_createBackup},
        {"preserve_file_modified", m_preserveFileModified},
        {"last_source_folder", m_lastSourceFolder},
        {"theme", m_theme},
        {"language", m_language},
        {"appearance_json", m_appearanceJson},
        {"auto_check_updates", m_autoCheckUpdates},
        {"skipped_update_version", m_skippedUpdateVersion},
        {"user_rename_presets", presets},
        {"user_workflow_presets", wfPresets},
    };

    {
        std::ofstream out(ege::pathFromUtf8(tmpPath), std::ios::binary | std::ios::trunc);
        if (!out.is_open()) return;
        const std::string serialized = doc.dump(2);
        out.write(serialized.data(), static_cast<std::streamsize>(serialized.size()));
        out.flush();
        if (!out.good()) return;
    }

    FileUtils::atomicReplaceFile(tmpPath, jsonPath);
}

std::string AppSettings::exifToolPath() const {
    std::lock_guard lock(m_mutex);
    return m_exifToolPath;
}
void AppSettings::setExifToolPath(const std::string& path) {
    std::lock_guard lock(m_mutex);
    if (m_exifToolPath == path) return;
    m_exifToolPath = path;
    saveLocked();
}

bool AppSettings::quickTimeUtc() const {
    std::lock_guard lock(m_mutex);
    return m_quickTimeUtc;
}
void AppSettings::setQuickTimeUtc(bool enabled) {
    std::lock_guard lock(m_mutex);
    if (m_quickTimeUtc == enabled) return;
    m_quickTimeUtc = enabled;
    saveLocked();
}

bool AppSettings::showPlaceNames() const {
    std::lock_guard lock(m_mutex);
    return m_showPlaceNames;
}
void AppSettings::setShowPlaceNames(bool enabled) {
    std::lock_guard lock(m_mutex);
    if (m_showPlaceNames == enabled) return;
    m_showPlaceNames = enabled;
    saveLocked();
}

bool AppSettings::createBackup() const {
    std::lock_guard lock(m_mutex);
    return m_createBackup;
}
void AppSettings::setCreateBackup(bool enabled) {
    std::lock_guard lock(m_mutex);
    if (m_createBackup == enabled) return;
    m_createBackup = enabled;
    saveLocked();
}

bool AppSettings::preserveFileModified() const {
    std::lock_guard lock(m_mutex);
    return m_preserveFileModified;
}
void AppSettings::setPreserveFileModified(bool enabled) {
    std::lock_guard lock(m_mutex);
    if (m_preserveFileModified == enabled) return;
    m_preserveFileModified = enabled;
    saveLocked();
}

std::string AppSettings::lastSourceFolder() const {
    std::lock_guard lock(m_mutex);
    return m_lastSourceFolder;
}
void AppSettings::setLastSourceFolder(const std::string& path) {
    std::lock_guard lock(m_mutex);
    if (m_lastSourceFolder == path) return;
    m_lastSourceFolder = path;
    saveLocked();
}

std::string AppSettings::theme() const {
    std::lock_guard lock(m_mutex);
    return m_theme;
}
void AppSettings::setTheme(const std::string& themeName) {
    std::lock_guard lock(m_mutex);
    if (m_theme == themeName) return;
    m_theme = themeName;
    saveLocked();
}

std::string AppSettings::language() const {
    std::lock_guard lock(m_mutex);
    return m_language;
}
void AppSettings::setLanguage(const std::string& lang) {
    std::lock_guard lock(m_mutex);
    if (m_language == lang) return;
    m_language = lang;
    saveLocked();
}

std::string AppSettings::appearanceJson() const {
    std::lock_guard lock(m_mutex);
    return m_appearanceJson;
}
void AppSettings::setAppearanceJson(const std::string& jsonStr) {
    std::lock_guard lock(m_mutex);
    if (m_appearanceJson == jsonStr) return;
    m_appearanceJson = jsonStr;
    saveLocked();
}

bool AppSettings::autoCheckUpdates() const {
    std::lock_guard lock(m_mutex);
    return m_autoCheckUpdates;
}
void AppSettings::setAutoCheckUpdates(bool enabled) {
    std::lock_guard lock(m_mutex);
    if (m_autoCheckUpdates == enabled) return;
    m_autoCheckUpdates = enabled;
    saveLocked();
}

std::string AppSettings::skippedUpdateVersion() const {
    std::lock_guard lock(m_mutex);
    return m_skippedUpdateVersion;
}
void AppSettings::setSkippedUpdateVersion(const std::string& version) {
    std::lock_guard lock(m_mutex);
    if (m_skippedUpdateVersion == version) return;
    m_skippedUpdateVersion = version;
    saveLocked();
}

std::vector<RenamePreset> AppSettings::userRenamePresets() const {
    std::lock_guard lock(m_mutex);
    return m_userRenamePresets;
}
void AppSettings::setUserRenamePresets(const std::vector<RenamePreset>& presets) {
    std::lock_guard lock(m_mutex);
    m_userRenamePresets = presets;
    saveLocked();
}

std::vector<WorkflowPreset> AppSettings::userWorkflowPresets() const {
    std::lock_guard lock(m_mutex);
    return m_userWorkflowPresets;
}
void AppSettings::setUserWorkflowPresets(const std::vector<WorkflowPreset>& presets) {
    std::lock_guard lock(m_mutex);
    m_userWorkflowPresets = presets;
    saveLocked();
}
