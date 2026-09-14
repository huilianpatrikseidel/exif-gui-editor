#pragma once
#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QStringList>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

#include "core/DateChange.h"
#include "core/FileFilter.h"
#include "core/GeoChange.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"

class FileFilterProxy;

class ExportController;
class FileGridModel;

// The Date and time controls, as bindable properties.
//
// MEMBER-backed on purpose: eleven hand-written getter/setter pairs would be
// pure noise, and QML binds to these directly. Every write emits changed(),
// which AppController turns into a re-plan, so the grid preview follows the
// controls with no wiring in the QML.
class APPLIB_EXPORT DateChangeController : public QObject {
    Q_OBJECT
    Q_PROPERTY(int mode MEMBER m_mode NOTIFY changed)
    Q_PROPERTY(int days MEMBER m_days NOTIFY changed)
    Q_PROPERTY(int hours MEMBER m_hours NOTIFY changed)
    Q_PROPERTY(int minutes MEMBER m_minutes NOTIFY changed)
    Q_PROPERTY(int seconds MEMBER m_seconds NOTIFY changed)
    Q_PROPERTY(QDate date MEMBER m_date NOTIFY changed)
    Q_PROPERTY(QTime time MEMBER m_time NOTIFY changed)
    Q_PROPERTY(bool applyDate MEMBER m_applyDate NOTIFY changed)
    Q_PROPERTY(bool applyTime MEMBER m_applyTime NOTIFY changed)
    Q_PROPERTY(int incrementSeconds MEMBER m_incrementSeconds NOTIFY changed)
    Q_PROPERTY(bool setFileModified MEMBER m_setFileModified NOTIFY changed)
    Q_PROPERTY(bool setFileCreated MEMBER m_setFileCreated NOTIFY changed)
    Q_PROPERTY(QStringList knownFilenamePatterns READ knownFilenamePatterns CONSTANT)
public:
    // Mirrors DateChange::Mode so QML can use plain integers without the enum
    // needing to be registered.
    enum Mode { None = 0, Shift = 1, Absolute = 2, FromFilename = 3 };
    Q_ENUM(Mode)

    explicit DateChangeController(QObject* parent = nullptr);

    DateChange value() const;
    QStringList knownFilenamePatterns() const;

signals:
    void changed();

private:
    int m_mode = None;
    int m_days = 0;
    int m_hours = 0;
    int m_minutes = 0;
    int m_seconds = 0;
    QDate m_date = QDate::currentDate();
    QTime m_time = QTime(12, 0, 0);
    bool m_applyDate = true;
    bool m_applyTime = true;
    int m_incrementSeconds = 0;
    bool m_setFileModified = false;
    bool m_setFileCreated = false;
};

// What the QML root binds to.
//
// Everything below this - the four libraries - is untouched by the move to QML.
// This is the only new layer: it turns model state into properties QML can bind
// and turns QML calls into the same operations the widget shell performed.
class APPLIB_EXPORT AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QAbstractListModel* fileModel READ fileModel CONSTANT)
    // What the grid actually shows: the same model with filtered rows hidden.
    Q_PROPERTY(QAbstractItemModel* visibleFiles READ visibleFiles CONSTANT)
    Q_PROPERTY(QObject* dateChange READ dateChangeObject CONSTANT)

    Q_PROPERTY(bool hasFiles READ hasFiles NOTIFY stateChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY stateChanged)
    Q_PROPERTY(QString summaryText READ summaryText NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged)
    Q_PROPERTY(QString exifToolStatus READ exifToolStatus CONSTANT)
    Q_PROPERTY(QString exifToolTooltip READ exifToolTooltip CONSTANT)
    Q_PROPERTY(bool canExport READ canExport NOTIFY stateChanged)

    // Empty means rewrite in place. Otherwise ExifTool copies and edits in one
    // pass via -o, which for a multi-gigabyte video is half the I/O of copying
    // first and rewriting after.
    Q_PROPERTY(QString destinationFolder READ destinationFolder
                   WRITE setDestinationFolder NOTIFY outputChanged)
    // Only meaningful with a destination: in place there is no separate
    // original left to remove.
    Q_PROPERTY(bool removeOriginal READ removeOriginal WRITE setRemoveOriginal
                   NOTIFY outputChanged)

    Q_PROPERTY(QString renameMask READ renameMask WRITE setRenameMask NOTIFY outputChanged)
    Q_PROPERTY(QString renameMaskError READ renameMaskError NOTIFY outputChanged)
    Q_PROPERTY(QString defaultRenameMask READ defaultRenameMask CONSTANT)
    Q_PROPERTY(QStringList renameTokens READ renameTokens CONSTANT)
    Q_PROPERTY(QVariantList factoryRenamePresets READ factoryRenamePresets CONSTANT)
    Q_PROPERTY(QVariantList userRenamePresets READ userRenamePresets NOTIFY userRenamePresetsChanged)

    // Location. Mirrors GeoChange::Mode as plain integers, the same way the
    // date section does, so QML needs no registered enum.
    Q_PROPERTY(int geoMode READ geoMode WRITE setGeoMode NOTIFY outputChanged)
    Q_PROPERTY(QString trackFile READ trackFile WRITE setTrackFile NOTIFY outputChanged)
    Q_PROPERTY(int geoMaxInterpolationSecs READ geoMaxInterpolationSecs
                   WRITE setGeoMaxInterpolationSecs NOTIFY outputChanged)
    Q_PROPERTY(int geoMaxExtrapolationSecs READ geoMaxExtrapolationSecs
                   WRITE setGeoMaxExtrapolationSecs NOTIFY outputChanged)
    Q_PROPERTY(QString geoStatus READ geoStatus NOTIFY stateChanged)
    Q_PROPERTY(double pinLatitude READ pinLatitude NOTIFY outputChanged)
    Q_PROPERTY(double pinLongitude READ pinLongitude NOTIFY outputChanged)
    Q_PROPERTY(bool hasPin READ hasPin NOTIFY outputChanged)
    Q_PROPERTY(QString pinPlaceName READ pinPlaceName NOTIFY stateChanged)
    Q_PROPERTY(QVariantList mapMarkers READ mapMarkers NOTIFY stateChanged)
    Q_PROPERTY(bool mapVisible READ mapVisible WRITE setMapVisible NOTIFY outputChanged)

    // --- Metadata ------------------------------------------------------------
    Q_PROPERTY(QString copyright READ copyright WRITE setCopyright NOTIFY outputChanged)
    Q_PROPERTY(QString creator READ creator WRITE setCreator NOTIFY outputChanged)
    Q_PROPERTY(QString credit READ credit WRITE setCredit NOTIFY outputChanged)
    Q_PROPERTY(QString caption READ caption WRITE setCaption NOTIFY outputChanged)
    Q_PROPERTY(QString keywords READ keywords WRITE setKeywords NOTIFY outputChanged)

    // --- Privacy -------------------------------------------------------------
    Q_PROPERTY(bool stripAll READ stripAll WRITE setStripAll NOTIFY outputChanged)
    Q_PROPERTY(bool stripCameraIdentity READ stripCameraIdentity
                   WRITE setStripCameraIdentity NOTIFY outputChanged)
    Q_PROPERTY(bool stripGps READ stripGps WRITE setStripGps NOTIFY outputChanged)
    Q_PROPERTY(bool keepDatesWhenStripping READ keepDatesWhenStripping
                   WRITE setKeepDatesWhenStripping NOTIFY outputChanged)
    Q_PROPERTY(QString privacyWarning READ privacyWarning NOTIFY outputChanged)

    // --- Filters -------------------------------------------------------------
    Q_PROPERTY(int filterKinds READ filterKinds WRITE setFilterKinds NOTIFY outputChanged)
    Q_PROPERTY(QString filterCamera READ filterCamera WRITE setFilterCamera
                   NOTIFY outputChanged)
    Q_PROPERTY(QString filterName READ filterName WRITE setFilterName NOTIFY outputChanged)
    Q_PROPERTY(QDate filterFrom READ filterFrom WRITE setFilterFrom NOTIFY outputChanged)
    Q_PROPERTY(QDate filterTo READ filterTo WRITE setFilterTo NOTIFY outputChanged)
    Q_PROPERTY(QStringList camerasPresent READ camerasPresent NOTIFY stateChanged)
    Q_PROPERTY(QString filterStatus READ filterStatus NOTIFY stateChanged)
    Q_PROPERTY(bool showPlaceNames READ showPlaceNames WRITE setShowPlaceNames
                   NOTIFY outputChanged)

    // --- Settings ------------------------------------------------------------
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString backdrop READ backdrop WRITE setBackdrop NOTIFY backdropChanged)
    Q_PROPERTY(bool quickTimeUtc READ quickTimeUtc WRITE setQuickTimeUtc NOTIFY settingsChanged)
    Q_PROPERTY(QString exifToolPath READ exifToolPath WRITE setExifToolPath NOTIFY settingsChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
    Q_PROPERTY(QString buildNumber READ buildNumber CONSTANT)
    Q_PROPERTY(QString mapCacheDirectory READ mapCacheDirectory CONSTANT)

    // --- Watermark -----------------------------------------------------------
    Q_PROPERTY(bool watermarkEnabled READ watermarkEnabled WRITE setWatermarkEnabled NOTIFY outputChanged)
    Q_PROPERTY(QString watermarkText READ watermarkText WRITE setWatermarkText NOTIFY outputChanged)
    Q_PROPERTY(int watermarkPosition READ watermarkPosition WRITE setWatermarkPosition NOTIFY outputChanged)
    Q_PROPERTY(int watermarkSizePercent READ watermarkSizePercent WRITE setWatermarkSizePercent NOTIFY outputChanged)
    Q_PROPERTY(qreal watermarkOpacity READ watermarkOpacity WRITE setWatermarkOpacity NOTIFY outputChanged)
    Q_PROPERTY(bool watermarkDropShadow READ watermarkDropShadow WRITE setWatermarkDropShadow NOTIFY outputChanged)

    Q_PROPERTY(bool exporting READ exporting NOTIFY exportChanged)
    Q_PROPERTY(int exportDone READ exportDone NOTIFY exportChanged)
    Q_PROPERTY(int exportTotal READ exportTotal NOTIFY exportChanged)
    Q_PROPERTY(QString exportCurrentFile READ exportCurrentFile NOTIFY exportChanged)
    // How far through the current file, 0..1, or -1 when it is too small for
    // the question to mean anything.
    Q_PROPERTY(double exportFileFraction READ exportFileFraction NOTIFY exportChanged)

public:
    explicit AppController(QObject* parent = nullptr);

    QAbstractListModel* fileModel() const;
    QObject* dateChangeObject() const;

    bool hasFiles() const;
    bool loading() const;
    QString summaryText() const;
    QString statusText() const;
    QString exifToolStatus() const;
    QString exifToolTooltip() const;
    bool canExport() const;

    QString destinationFolder() const { return m_destinationFolder; }
    void setDestinationFolder(const QString& folder);
    bool removeOriginal() const { return m_removeOriginal && !m_destinationFolder.isEmpty(); }
    void setRemoveOriginal(bool remove);

    QString renameMask() const { return m_renameMask; }
    void setRenameMask(const QString& mask);
    QString renameMaskError() const;
    QString defaultRenameMask() const;
    QStringList renameTokens() const;
    QVariantList factoryRenamePresets() const;
    QVariantList userRenamePresets() const;
    Q_INVOKABLE void addUserRenamePreset(const QString& name, const QString& mask);
    Q_INVOKABLE void updateUserRenamePreset(int index, const QString& name, const QString& mask);
    Q_INVOKABLE void deleteUserRenamePreset(int index);

    enum GeoMode { GeoNone = 0, GeoTrackLog = 1, GeoNeighbours = 2, GeoManual = 3 };
    Q_ENUM(GeoMode)

    int geoMode() const { return m_geoMode; }
    void setGeoMode(int mode);
    QString trackFile() const { return m_geo.trackFile; }
    void setTrackFile(const QString& file);
    int geoMaxInterpolationSecs() const { return m_geo.maxInterpolationSecs; }
    void setGeoMaxInterpolationSecs(int seconds);
    int geoMaxExtrapolationSecs() const { return m_geo.maxExtrapolationSecs; }
    void setGeoMaxExtrapolationSecs(int seconds);
    QString geoStatus() const;
    bool showPlaceNames() const;
    void setShowPlaceNames(bool enabled);

    double pinLatitude() const { return m_geo.manualPosition.latitude; }
    double pinLongitude() const { return m_geo.manualPosition.longitude; }
    bool hasPin() const { return m_geo.manualPosition.isValid(); }
    QString pinPlaceName() const;
    QVariantList mapMarkers() const;

    // Drops the pin. Switches the mode too: dropping a pin and then wondering
    // why nothing changed is not a state worth allowing.
    Q_INVOKABLE void setPin(double latitude, double longitude);
    Q_INVOKABLE void clearPin();

    // Called by the QML Loader when MapPanel fails to load, which on a normal
    // build means the QtLocation module did not ship. The map is the only part
    // of the app that needs it, so this is a message rather than a fatal error.
    Q_INVOKABLE void reportMapUnavailable();

    // Where the map should open. The first marker, the pin, or nothing - QML
    // decides what to do with an empty list.
    Q_INVOKABLE QVariantList mapStartCenter() const;

    bool mapVisible() const { return m_mapVisible; }
    void setMapVisible(bool visible);

    QAbstractItemModel* visibleFiles() const;

    QString copyright() const { return m_metadata.copyright; }
    void setCopyright(const QString& text);
    QString creator() const { return m_metadata.creator; }
    void setCreator(const QString& text);
    QString credit() const { return m_metadata.credit; }
    void setCredit(const QString& text);
    QString caption() const { return m_metadata.caption; }
    void setCaption(const QString& text);
    // Comma-separated in the UI, a list underneath.
    QString keywords() const;
    void setKeywords(const QString& text);

    bool stripAll() const { return m_privacy.stripAll; }
    void setStripAll(bool enabled);
    bool stripCameraIdentity() const { return m_privacy.stripCameraIdentity; }
    void setStripCameraIdentity(bool enabled);
    bool stripGps() const { return m_privacy.stripGps; }
    void setStripGps(bool enabled);
    bool keepDatesWhenStripping() const { return m_privacy.keepDates; }
    void setKeepDatesWhenStripping(bool enabled);
    QString privacyWarning() const;

    int filterKinds() const { return int(m_filter.kinds); }
    void setFilterKinds(int kinds);
    QString filterCamera() const { return m_filter.camera; }
    void setFilterCamera(const QString& camera);
    QString filterName() const { return m_filter.nameContains; }
    void setFilterName(const QString& text);
    QDate filterFrom() const { return m_filter.from; }
    void setFilterFrom(const QDate& date);
    QDate filterTo() const { return m_filter.to; }
    void setFilterTo(const QDate& date);
    QStringList camerasPresent() const;
    QString filterStatus() const;
    Q_INVOKABLE void clearFilters();

    // --- Watermark -----------------------------------------------------------
    bool watermarkEnabled() const { return m_watermark.enabled; }
    void setWatermarkEnabled(bool enabled);
    QString watermarkText() const { return m_watermark.text; }
    void setWatermarkText(const QString& text);
    int watermarkPosition() const { return static_cast<int>(m_watermark.position); }
    void setWatermarkPosition(int pos);
    int watermarkSizePercent() const { return m_watermark.sizePercent; }
    void setWatermarkSizePercent(int size);
    qreal watermarkOpacity() const { return m_watermark.opacity; }
    void setWatermarkOpacity(qreal opacity);
    bool watermarkDropShadow() const { return m_watermark.dropShadow; }
    void setWatermarkDropShadow(bool shadow);

    bool exporting() const;
    int exportDone() const { return m_exportDone; }
    int exportTotal() const { return m_exportTotal; }
    QString exportCurrentFile() const { return m_exportCurrentFile; }
    double exportFileFraction() const { return m_exportFileFraction; }

    Q_INVOKABLE void openUrls(const QList<QUrl>& urls);
    Q_INVOKABLE void openPaths(const QStringList& paths);
    Q_INVOKABLE void cancelScan();

    // The text of the confirmation, including the extra paragraph that appears
    // only for a repeated relative change. Built here rather than in QML so the
    // reasoning stays next to the state it depends on.
    Q_INVOKABLE QString exportConfirmation() const;

    Q_INVOKABLE void startExport();
    Q_INVOKABLE void cancelExport();

    // --- Settings ------------------------------------------------------------
    QString theme() const;
    void setTheme(const QString& theme);
    QString language() const;
    void setLanguage(const QString& lang);
    QString backdrop() const;
    void setBackdrop(const QString& backdrop);
    bool quickTimeUtc() const;
    void setQuickTimeUtc(bool enabled);
    QString exifToolPath() const;
    void setExifToolPath(const QString& path);
    QString appVersion() const;
    QString buildNumber() const;
    QString mapCacheDirectory() const;

signals:
    void stateChanged();
    void outputChanged();
    void exportChanged();
    void exportFinished(const QString& summary, bool hadFailures);
    void problem(const QString& title, const QString& message);
    void themeChanged();
    void languageChanged();
    void backdropChanged();
    void settingsChanged();
    void userRenamePresetsChanged();

private:
    void onExportComplete(int succeeded, int failed, bool cancelled);
    void pushGeoChange();
    void pollCurrentFile();

    FileGridModel* m_model = nullptr;
    DateChangeController* m_dateChange = nullptr;
    ExportController* m_export = nullptr;

    int m_exportDone = 0;
    int m_exportTotal = 0;
    QString m_exportCurrentFile;
    QString m_exportCurrentPath;   // full path, for finding the temporary
    qint64 m_exportCurrentSize = 0;
    double m_exportFileFraction = -1.0;
    QTimer* m_progressTimer = nullptr;
    QString m_destinationFolder;
    QString m_renameMask;
    GeoChange m_geo;
    void pushMetadataChange();
    void pushPrivacyChange();
    void pushWatermark();
    void pushFilter();

    int m_geoMode = GeoNone;
    bool m_mapVisible = false;
    MetadataChange m_metadata;
    PrivacyChange m_privacy;
    WatermarkRenderer::Options m_watermark;
    FileFilter m_filter;
    FileFilterProxy* m_visible = nullptr;
    bool m_removeOriginal = false;
    QString m_exifToolStatus;
    QString m_exifToolTooltip;
};
