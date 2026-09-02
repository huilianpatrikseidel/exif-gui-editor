#include "AppSettings.h"

#include <QSettings>

namespace {

constexpr const char* kExifToolPath    = "exiftool/path";
constexpr const char* kQuickTimeUtc    = "dates/quickTimeUtc";
constexpr const char* kShowPlaceNames   = "geo/showPlaceNames";
constexpr const char* kLastSourceFolder = "paths/lastSource";
constexpr const char* kTheme           = "ui/theme";

QSettings settings() {
    return QSettings(QSettings::IniFormat, QSettings::UserScope,
                     "HuilianPatrik", "ExifGuiEditor");
}

}  // namespace

AppSettings& AppSettings::instance() {
    static AppSettings singleton;
    return singleton;
}

QString AppSettings::exifToolPath() const {
    return settings().value(kExifToolPath, QString()).toString();
}

void AppSettings::setExifToolPath(const QString& path) {
    settings().setValue(kExifToolPath, path);
}

bool AppSettings::quickTimeUtc() const {
    return settings().value(kQuickTimeUtc, true).toBool();
}

void AppSettings::setQuickTimeUtc(bool enabled) {
    settings().setValue(kQuickTimeUtc, enabled);
}

bool AppSettings::showPlaceNames() const {
    return settings().value(kShowPlaceNames, true).toBool();
}

void AppSettings::setShowPlaceNames(bool enabled) {
    settings().setValue(kShowPlaceNames, enabled);
}

QString AppSettings::lastSourceFolder() const {
    return settings().value(kLastSourceFolder, QString()).toString();
}

void AppSettings::setLastSourceFolder(const QString& path) {
    settings().setValue(kLastSourceFolder, path);
}

QString AppSettings::theme() const {
    return settings().value(kTheme, "dark").toString();
}

void AppSettings::setTheme(const QString& themeName) {
    settings().setValue(kTheme, themeName);
}
