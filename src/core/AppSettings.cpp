#include "AppSettings.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>

namespace {

constexpr const char* kExifToolPath    = "exiftool/path";
constexpr const char* kQuickTimeUtc    = "dates/quickTimeUtc";
constexpr const char* kShowPlaceNames   = "geo/showPlaceNames";
constexpr const char* kLastSourceFolder = "paths/lastSource";
constexpr const char* kTheme           = "ui/theme";
constexpr const char* kLanguage        = "ui/language";
constexpr const char* kBackdrop        = "ui/backdrop";
constexpr const char* kRenamePresets   = "rename/userPresets";

QSettings& settings() {
    const QString localAppDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(localAppDir);
    static QSettings s_settings(localAppDir + "/config.ini", QSettings::IniFormat);
    return s_settings;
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

QString AppSettings::language() const {
    return settings().value(kLanguage, "system").toString();
}

void AppSettings::setLanguage(const QString& lang) {
    settings().setValue(kLanguage, lang);
}

QString AppSettings::backdrop() const {
    return settings().value(kBackdrop, "mica-alt").toString();
}

void AppSettings::setBackdrop(const QString& backdrop) {
    settings().setValue(kBackdrop, backdrop);
}

QVariantList AppSettings::userRenamePresets() const {
    const QString json = settings().value(kRenamePresets, QString()).toString();
    if (json.trimmed().isEmpty()) return {};
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray()) return {};
    return doc.array().toVariantList();
}

void AppSettings::setUserRenamePresets(const QVariantList& presets) {
    const QJsonArray arr = QJsonArray::fromVariantList(presets);
    const QJsonDocument doc(arr);
    settings().setValue(kRenamePresets, QString::fromUtf8(doc.toJson(QJsonDocument::Compact)));
}
