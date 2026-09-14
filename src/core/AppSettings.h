#pragma once
#include <QString>
#include <QVariantList>
#include "CoreLibExport.h"

// Persistent user settings, backed by QSettings.
//
// Deliberately a thin typed facade rather than raw QSettings calls scattered
// through the UI: the key strings live in exactly one place, and defaults are
// stated once.
class CORELIB_EXPORT AppSettings {
public:
    static AppSettings& instance();

    // Overrides ExifToolLocator's bundled copy. Empty means "use the bundle".
    QString exifToolPath() const;
    void setExifToolPath(const QString& path);

    // Treat QuickTime date/time tags as UTC (-api QuickTimeUTC=1).
    //
    // On by default because that is what the format specifies and what EXIF
    // Date Changer effectively does: mvhd/tkhd/mdhd hold UTC while XMP and
    // UserData hold local time. See docs/02-architecture/dates-and-timezones.md.
    bool quickTimeUtc() const;
    void setQuickTimeUtc(bool enabled);

    // Reverse-geocode positions into place names for the grid (display only -
    // nothing is ever written into a file).
    //
    // On by default: the lookup is offline, cached by rounded coordinate, and
    // a grid that says "Santa Maria" is the quickest way to catch a track log
    // matched against the wrong day.
    bool showPlaceNames() const;
    void setShowPlaceNames(bool enabled);

    QString lastSourceFolder() const;
    void setLastSourceFolder(const QString& path);

    QString theme() const;
    void setTheme(const QString& themeName);

    // Language code: "system", "pt_BR", or "en".
    QString language() const;
    void setLanguage(const QString& lang);

    // Backdrop effect: "acrylic", "mica", "mica-alt", or "none".
    QString backdrop() const;
    void setBackdrop(const QString& backdrop);

    QVariantList userRenamePresets() const;
    void setUserRenamePresets(const QVariantList& presets);

private:
    AppSettings() = default;
    AppSettings(const AppSettings&) = delete;
    AppSettings& operator=(const AppSettings&) = delete;
};
