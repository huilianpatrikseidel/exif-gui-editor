#include "AppController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QStyleHints>

#include "core/AppSettings.h"
#include "ui/FileFilterProxy.h"
#include "core/FilenameDateParser.h"
#include "core/PreflightCheck.h"
#include "core/RenameMask.h"
#include "geo/TrackLog.h"
#include "core/TagRecipe.h"
#include "exiftool/ExifToolLocator.h"
#include "ui/ExportController.h"
#include "ui/FileGridModel.h"

namespace {

// ExifTool rewrites through a sibling temporary; watching it grow is the only
// way to know how far into a single multi-gigabyte file the write has got.
// -progress reports whole files only, which for one 9.8 GB video is a bar that
// does not move for a minute.
constexpr const char* kExifToolTempSuffix = "_exiftool_tmp";
constexpr int kProgressPollMs = 250;

// Below this the fraction is noise: the file is written before the first poll.
constexpr qint64 kWorthWatchingBytes = 64LL * 1024 * 1024;

// Folders dropped or picked are walked recursively. The original tool made this
// a checkbox that defaulted to off, which quietly ignored most of a library.
constexpr bool kRecursiveScan = true;
}  // namespace

// ---------------------------------------------------------------------------

DateChangeController::DateChangeController(QObject* parent) : QObject(parent) {}

QStringList DateChangeController::knownFilenamePatterns() const {
    return FilenameDateParser::knownPatterns();
}

DateChange DateChangeController::value() const {
    DateChange change;
    switch (m_mode) {
        case Shift:        change.mode = DateChange::Mode::Shift; break;
        case Absolute:     change.mode = DateChange::Mode::Absolute; break;
        case FromFilename: change.mode = DateChange::Mode::FromFilename; break;
        default:           change.mode = DateChange::Mode::None; break;
    }
    change.days = m_days;
    change.hours = m_hours;
    change.minutes = m_minutes;
    change.seconds = m_seconds;
    change.date = m_date;
    change.time = m_time;
    change.applyDate = m_applyDate;
    change.applyTime = m_applyTime;
    change.incrementSeconds = m_incrementSeconds;
    change.setFileModified = m_setFileModified;
    change.setFileCreated = m_setFileCreated;
    return change;
}

// ---------------------------------------------------------------------------

AppController::AppController(QObject* parent) : QObject(parent) {
    m_model = new FileGridModel(this);
    m_visible = new FileFilterProxy(this);
    m_visible->setSourceModel(m_model);
    m_dateChange = new DateChangeController(this);
    m_export = new ExportController(this);

    connect(m_dateChange, &DateChangeController::changed, this, [this]() {
        m_model->setDateChange(m_dateChange->value());
    });

    connect(m_model, &FileGridModel::summaryChanged, this, &AppController::stateChanged);
    connect(m_model, &FileGridModel::loadingChanged, this, &AppController::stateChanged);
    connect(m_model, &FileGridModel::sessionProblem, this, [this](const QString& message) {
        // Not fatal: the grid still lists files and sizes. Only the dates are
        // missing, so say so once instead of per file.
        emit problem(tr("ExifTool unavailable"), message);
    });

    m_progressTimer = new QTimer(this);
    m_progressTimer->setInterval(kProgressPollMs);
    connect(m_progressTimer, &QTimer::timeout, this, &AppController::pollCurrentFile);

    connect(m_export, &ExportController::progress, this,
            [this](int done, int total, const QString& currentFile) {
                m_exportDone = done;
                m_exportTotal = total;
                m_exportCurrentPath = currentFile;
                m_exportCurrentFile =
                    currentFile.isEmpty() ? QString() : QFileInfo(currentFile).fileName();
                m_exportCurrentSize =
                    currentFile.isEmpty() ? 0 : QFileInfo(currentFile).size();
                m_exportFileFraction =
                    m_exportCurrentSize >= kWorthWatchingBytes ? 0.0 : -1.0;
                emit exportChanged();
            });
    connect(m_export, &ExportController::fileFinished, this,
            [this](const BatchRunner::Outcome& outcome) {
                m_model->applyOutcome(outcome);
                // Only after the write succeeded, and only when a copy exists
                // somewhere else to succeed into.
                if (outcome.ok && removeOriginal()) {
                    QFile::remove(outcome.path);
                }
            });
    connect(m_export, &ExportController::finished, this, &AppController::onExportComplete);
    connect(m_export, &ExportController::failedToStart, this,
            [this](const QString& message) {
                emit exportChanged();
                emit stateChanged();
                emit problem(tr("Cannot start ExifTool"), message);
            });

    const ExifToolLocator::Result located =
        ExifToolLocator::locate(AppSettings::instance().exifToolPath());
    m_exifToolStatus = located.ok() ? tr("ExifTool %1").arg(located.version)
                                    : tr("ExifTool not found");
    m_exifToolTooltip = located.ok() ? located.executable : located.error;
}

QAbstractListModel* AppController::fileModel() const { return m_model; }
QAbstractItemModel* AppController::visibleFiles() const { return m_visible; }
QObject* AppController::dateChangeObject() const { return m_dateChange; }

bool AppController::hasFiles() const { return m_model->fileCount() > 0; }
bool AppController::loading() const { return m_model->isLoading(); }
QString AppController::exifToolStatus() const { return m_exifToolStatus; }
QString AppController::exifToolTooltip() const { return m_exifToolTooltip; }
bool AppController::exporting() const { return m_export->isBusy(); }

bool AppController::canExport() const {
    return m_model->plannedChangeCount() > 0 && !m_export->isBusy();
}

QString AppController::summaryText() const {
    if (m_model->fileCount() == 0) return tr("No files loaded.");

    QString text = tr("%n file(s)", "", m_model->fileCount()) + " · " +
                   QLocale().formattedDataSize(m_model->totalBytes(), 1,
                                               QLocale::DataSizeIecFormat);
    if (m_model->unsupportedCount() > 0) {
        text += " · " + tr("%n cannot be written", "", m_model->unsupportedCount());
    }

    // The byte count is the honest measure of what Export costs: rewriting one
    // 9.8 GB video is a very different proposition from a hundred JPEGs.
    const int changeCount = m_model->plannedChangeCount();
    if (changeCount > 0) {
        text += "\n" + tr("%n file(s) will change", "", changeCount) + " · " +
                QLocale().formattedDataSize(m_model->plannedBytes(), 1,
                                            QLocale::DataSizeIecFormat) +
                tr(" to rewrite");
    }
    return text;
}

QString AppController::statusText() const {
    if (m_model->isLoading()) return tr("Reading metadata…");
    if (m_model->fileCount() > 0) {
        return tr("%n file(s) loaded", "", m_model->fileCount());
    }
    return {};
}

void AppController::setDestinationFolder(const QString& folder) {
    // Accepts a file:// URL as well, because that is what a QML FolderDialog
    // hands back.
    const QString path =
        folder.startsWith("file:") ? QUrl(folder).toLocalFile() : folder;
    if (m_destinationFolder == path) return;
    m_destinationFolder = path;
    emit outputChanged();
    emit stateChanged();
}

void AppController::setRemoveOriginal(bool remove) {
    if (m_removeOriginal == remove) return;
    m_removeOriginal = remove;
    emit outputChanged();
}

void AppController::setRenameMask(const QString& mask) {
    if (m_renameMask == mask) return;
    m_renameMask = mask;
    m_model->setRenameMask(mask);
    emit outputChanged();
    emit stateChanged();
}

QString AppController::renameMaskError() const { return m_model->renameMaskError(); }
QString AppController::defaultRenameMask() const { return RenameMask::defaultMask(); }
QStringList AppController::renameTokens() const { return RenameMask::describeTokens(); }

QVariantList AppController::factoryRenamePresets() const {
    QVariantList list;

    QVariantMap p1;
    p1["name"] = tr("Date & Time - Original Name");
    p1["mask"] = "%Y-%m-%d %H-%M-%S - %%f%%-c.%%e";
    list.append(p1);

    QVariantMap p2;
    p2["name"] = tr("Date & Time (YYYY-MM-DD_HH-mm-ss)");
    p2["mask"] = "%Y-%m-%d_%H-%M-%S%%-c.%%e";
    list.append(p2);

    QVariantMap p3;
    p3["name"] = tr("Compact Date (YYYYMMDD_HHMMSS)");
    p3["mask"] = "%Y%m%d_%H%M%S_%%f%%-c.%%e";
    list.append(p3);

    QVariantMap p4;
    p4["name"] = tr("Date Only (YYYY-MM-DD)");
    p4["mask"] = "%Y-%m-%d_%%f%%-c.%%e";
    list.append(p4);

    QVariantMap p5;
    p5["name"] = tr("Original Name - Date & Time");
    p5["mask"] = "%%f_%Y-%m-%d_%H-%M-%S%%-c.%%e";
    list.append(p5);

    return list;
}

QVariantList AppController::userRenamePresets() const {
    return AppSettings::instance().userRenamePresets();
}

void AppController::addUserRenamePreset(const QString& name, const QString& mask) {
    if (name.trimmed().isEmpty() || mask.trimmed().isEmpty()) return;
    QVariantList list = AppSettings::instance().userRenamePresets();
    QVariantMap p;
    p["name"] = name.trimmed();
    p["mask"] = mask.trimmed();
    list.append(p);
    AppSettings::instance().setUserRenamePresets(list);
    emit userRenamePresetsChanged();
}

void AppController::updateUserRenamePreset(int index, const QString& name, const QString& mask) {
    QVariantList list = AppSettings::instance().userRenamePresets();
    if (index < 0 || index >= list.size()) return;
    if (name.trimmed().isEmpty() || mask.trimmed().isEmpty()) return;
    QVariantMap p;
    p["name"] = name.trimmed();
    p["mask"] = mask.trimmed();
    list[index] = p;
    AppSettings::instance().setUserRenamePresets(list);
    emit userRenamePresetsChanged();
}

void AppController::deleteUserRenamePreset(int index) {
    QVariantList list = AppSettings::instance().userRenamePresets();
    if (index < 0 || index >= list.size()) return;
    list.removeAt(index);
    AppSettings::instance().setUserRenamePresets(list);
    emit userRenamePresetsChanged();
}

void AppController::pushGeoChange() {
    switch (m_geoMode) {
        case GeoTrackLog:   m_geo.mode = GeoChange::Mode::TrackLog; break;
        case GeoNeighbours: m_geo.mode = GeoChange::Mode::Neighbours; break;
        case GeoManual:     m_geo.mode = GeoChange::Mode::Manual; break;
        default:            m_geo.mode = GeoChange::Mode::None; break;
    }
    m_model->setGeoChange(m_geo);
    emit outputChanged();
    emit stateChanged();
}

void AppController::setGeoMode(int mode) {
    if (m_geoMode == mode) return;
    m_geoMode = mode;
    pushGeoChange();
}

void AppController::setTrackFile(const QString& file) {
    // A QML FileDialog hands back a file:// URL.
    const QString path = file.startsWith("file:") ? QUrl(file).toLocalFile() : file;
    if (m_geo.trackFile == path) return;
    m_geo.trackFile = path;
    pushGeoChange();
}

void AppController::setGeoMaxInterpolationSecs(int seconds) {
    if (m_geo.maxInterpolationSecs == seconds) return;
    m_geo.maxInterpolationSecs = seconds;
    pushGeoChange();
}

void AppController::setGeoMaxExtrapolationSecs(int seconds) {
    if (m_geo.maxExtrapolationSecs == seconds) return;
    m_geo.maxExtrapolationSecs = seconds;
    pushGeoChange();
}

bool AppController::showPlaceNames() const {
    return AppSettings::instance().showPlaceNames();
}

void AppController::setShowPlaceNames(bool enabled) {
    if (AppSettings::instance().showPlaceNames() == enabled) return;
    AppSettings::instance().setShowPlaceNames(enabled);
    // Turning it on fetches what was never asked for; turning it off drops
    // what is already held. Neither re-reads a file - the positions are in the
    // model already, and only the names come from ExifTool.
    m_model->refreshPlaces();
    emit outputChanged();
}

QString AppController::geoStatus() const {
    if (m_geoMode == GeoNone) return QString();

    const QString problem = m_model->trackError();
    if (!problem.isEmpty()) return problem;

    if (m_geoMode == GeoManual && !hasPin()) {
        return tr("Click the map to choose a position.");
    }

    const int pending = m_model->pendingGeoCount();
    if (pending == 0) {
        // Distance in time is the reason for a track; for a pin there is no
        // such thing, so saying so would be nonsense.
        return m_geoMode == GeoManual
                   ? tr("Every file here already carries a position.")
                   : tr("No file is close enough in time to be given a position.");
    }
    return tr("%n file(s) will get a position.", "", pending);
}

QString AppController::pinPlaceName() const {
    if (!hasPin()) return QString();
    return m_model->placeNameFor(m_geo.manualPosition);
}

QVariantList AppController::mapMarkers() const {
    return m_model->positionMarkers();
}

QVariantList AppController::mapStartCenter() const {
    if (hasPin()) return {m_geo.manualPosition.latitude, m_geo.manualPosition.longitude};
    const QVariantList markers = m_model->positionMarkers(1);
    if (markers.isEmpty()) return {};
    const QVariantMap first = markers.first().toMap();
    return {first.value("latitude"), first.value("longitude")};
}

void AppController::setPin(double latitude, double longitude) {
    GeoPoint point;
    point.latitude = latitude;
    point.longitude = longitude;
    if (!point.isValid()) return;

    m_geo.manualPosition = point;
    // Dropping a pin while another source is selected would change nothing and
    // look broken, so the click selects the mode as well.
    m_geoMode = GeoManual;
    pushGeoChange();
}

void AppController::clearPin() {
    if (!hasPin()) return;
    m_geo.manualPosition = GeoPoint();
    pushGeoChange();
}

void AppController::reportMapUnavailable() {
    m_mapVisible = false;
    emit outputChanged();
    emit problem(tr("Map unavailable"),
                 tr("The map needs Qt Location, which is not present in this "
                    "installation. Everything else, including the track log and "
                    "interpolation, works without it."));
}

void AppController::setMapVisible(bool visible) {
    if (m_mapVisible == visible) return;
    m_mapVisible = visible;
    emit outputChanged();
}

void AppController::openUrls(const QList<QUrl>& urls) {
    QStringList paths;
    for (const QUrl& url : urls) {
        if (url.isLocalFile()) paths << url.toLocalFile();
    }
    openPaths(paths);
}

void AppController::openPaths(const QStringList& paths) {
    if (paths.isEmpty()) return;
    m_model->load(paths, kRecursiveScan);
}

void AppController::cancelScan() {
    if (m_model) m_model->cancelScan();
}

QString AppController::exportConfirmation() const {
    const int count = m_model->plannedChangeCount();
    const qint64 bytes = m_model->plannedBytes();

    QString message =
        tr("%n file(s) will be rewritten in place, %1 in total.\n\n"
           "The originals are replaced. Continue?", "", count)
            .arg(QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeIecFormat));

    // A shift reads each file's current time and moves it, so exporting twice
    // moves it twice. "Set to" and "Read from the filename" recompute the same
    // target instead, which makes them no-ops the second time round - the
    // planner reports nothing to change and Export disables itself. So this
    // warning belongs to the relative mode alone; adding it everywhere would
    // train people to click through it.
    const int repeats = m_model->plannedChangeAlreadyWrittenCount();
    if (m_dateChange->value().isRelative() && repeats > 0) {
        message = tr("%n of these file(s) were already written once in this session.\n\n"
                     "This is a relative adjustment, so it applies on top of the change "
                     "already made rather than replacing it.\n\n", "", repeats) +
                  message;
    }
    return message;
}


// --- Metadata ----------------------------------------------------------------

void AppController::setCopyright(const QString& text) {
    if (m_metadata.copyright == text) return;
    m_metadata.copyright = text;
    pushMetadataChange();
}

void AppController::setCreator(const QString& text) {
    if (m_metadata.creator == text) return;
    m_metadata.creator = text;
    pushMetadataChange();
}

void AppController::setCredit(const QString& text) {
    if (m_metadata.credit == text) return;
    m_metadata.credit = text;
    pushMetadataChange();
}

void AppController::setCaption(const QString& text) {
    if (m_metadata.caption == text) return;
    m_metadata.caption = text;
    pushMetadataChange();
}

QString AppController::keywords() const {
    return m_metadata.keywords.join(", ");
}

void AppController::setKeywords(const QString& text) {
    // Split on commas, trimmed, blanks dropped - so "a, b," and "a,b" mean the
    // same thing and a trailing comma while typing does not create an empty
    // keyword.
    QStringList parsed;
    for (const QString& part : text.split(',', Qt::SkipEmptyParts)) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty()) parsed << trimmed;
    }
    if (m_metadata.keywords == parsed) return;
    m_metadata.keywords = parsed;
    pushMetadataChange();
}

void AppController::pushMetadataChange() {
    m_model->setMetadataChange(m_metadata);
    emit outputChanged();
    emit stateChanged();
}

// --- Privacy -----------------------------------------------------------------

void AppController::setStripAll(bool enabled) {
    if (m_privacy.stripAll == enabled) return;
    m_privacy.stripAll = enabled;
    pushPrivacyChange();
}

void AppController::setStripCameraIdentity(bool enabled) {
    if (m_privacy.stripCameraIdentity == enabled) return;
    m_privacy.stripCameraIdentity = enabled;
    pushPrivacyChange();
}

void AppController::setStripGps(bool enabled) {
    if (m_privacy.stripGps == enabled) return;
    m_privacy.stripGps = enabled;
    pushPrivacyChange();
}

void AppController::setKeepDatesWhenStripping(bool enabled) {
    if (m_privacy.keepDates == enabled) return;
    m_privacy.keepDates = enabled;
    pushPrivacyChange();
}

QString AppController::privacyWarning() const {
    if (!m_privacy.stripAll) return QString();
    if (!m_privacy.keepDates) {
        return tr("Every date will be removed as well. Photos will no longer know "
                  "when they were taken.");
    }
    // Honest about the limit rather than implying the strip is total: mvhd is
    // structure, not metadata, and survives -all= (measured).
    return tr("A video keeps its QuickTime creation date either way - it is part "
              "of the file's structure, not metadata.");
}

void AppController::pushPrivacyChange() {
    m_model->setPrivacyChange(m_privacy);
    emit outputChanged();
    emit stateChanged();
}

// --- Filters -----------------------------------------------------------------

void AppController::setFilterKinds(int kinds) {
    const auto value = static_cast<FileFilter::Kinds>(kinds);
    if (m_filter.kinds == value) return;
    m_filter.kinds = value;
    pushFilter();
}

void AppController::setFilterCamera(const QString& camera) {
    if (m_filter.camera == camera) return;
    m_filter.camera = camera;
    pushFilter();
}

void AppController::setFilterName(const QString& text) {
    if (m_filter.nameContains == text) return;
    m_filter.nameContains = text;
    pushFilter();
}

void AppController::setFilterFrom(const QDate& date) {
    if (m_filter.from == date) return;
    m_filter.from = date;
    pushFilter();
}

void AppController::setFilterTo(const QDate& date) {
    if (m_filter.to == date) return;
    m_filter.to = date;
    pushFilter();
}

void AppController::clearFilters() {
    if (m_filter.isNoop()) return;
    m_filter = FileFilter();
    pushFilter();
}

QStringList AppController::camerasPresent() const {
    return m_model->camerasPresent();
}

QString AppController::filterStatus() const {
    if (m_filter.isNoop()) return QString();
    const int hidden = m_model->filteredOutCount();
    if (hidden == 0) return tr("Every file matches.");
    const int shown = m_model->fileCount() - hidden;
    if (shown == 0) return tr("No file matches. Nothing will be written.");
    return tr("%n file(s) hidden.", "", hidden);
}

void AppController::pushFilter() {
    m_model->setFilter(m_filter);
    emit outputChanged();
    emit stateChanged();
}

void AppController::startExport() {
    if (m_export->isBusy()) return;

    TagRecipe::Options options;
    options.quickTimeUtc = AppSettings::instance().quickTimeUtc();
    options.destinationDirectory = m_destinationFolder;
    // The track goes to every file; the per-file position is set by the model,
    // which is the only place that knows what GeoResolver decided for each one.
    if (m_geo.mode == GeoChange::Mode::TrackLog) {
        options.geoTrackFile = m_geo.trackFile;
    }
    options.geoMaxInterpolationSecs = m_geo.maxInterpolationSecs;
    options.geoMaxExtrapolationSecs = m_geo.maxExtrapolationSecs;
    const DateChange change = m_dateChange->value();
    options.setFileModified = change.setFileModified;
    options.setFileCreated = change.setFileCreated;

    const QList<BatchRunner::Item> items = m_model->buildBatch(options);
    if (items.isEmpty()) return;

    // Running out of room halfway through leaves a partial temporary beside a
    // file that has not been replaced. Cheaper to refuse up front.
    const PreflightCheck::SpaceCheck space =
        PreflightCheck::checkSpace(m_model->filesToWrite(), m_destinationFolder);
    if (!space.ok) {
        emit problem(tr("Not enough space"), space.explanation);
        return;
    }

    const ExifToolLocator::Result located =
        ExifToolLocator::locate(AppSettings::instance().exifToolPath());
    if (!located.ok()) {
        emit problem(tr("Cannot start ExifTool"), located.error);
        return;
    }

    m_exportDone = 0;
    m_exportTotal = items.size();
    m_exportCurrentFile.clear();
    emit exportChanged();
    emit stateChanged();

    m_export->start(located.executable, items);
    m_progressTimer->start();
}

void AppController::pollCurrentFile() {
    if (m_exportCurrentPath.isEmpty() || m_exportCurrentSize < kWorthWatchingBytes) return;

    const qint64 written =
        QFileInfo(m_exportCurrentPath + QString::fromLatin1(kExifToolTempSuffix)).size();
    const double fraction =
        qBound(0.0, double(written) / double(m_exportCurrentSize), 1.0);

    // Only report forward motion: the temporary vanishes when the file is done,
    // and a fraction snapping back to zero reads as a failure.
    if (fraction > m_exportFileFraction) {
        m_exportFileFraction = fraction;
        emit exportChanged();
    }
}

void AppController::cancelExport() {
    m_export->cancel();
}

void AppController::onExportComplete(int succeeded, int failed, bool cancelled) {
    m_progressTimer->stop();
    m_exportFileFraction = -1.0;
    m_exportCurrentPath.clear();

    // Re-read what is now on disk rather than trusting the intent.
    m_model->refreshWritten();

    QString summary;
    if (cancelled) {
        summary = tr("Cancelled after %n file(s).", "", succeeded + failed) + "\n";
    }
    summary += tr("%n written", "", succeeded);
    if (failed > 0) {
        summary += "\n" + tr("%n failed — see the tiles marked in red", "", failed);
    }

    emit exportChanged();
    emit stateChanged();
    emit exportFinished(summary, failed > 0);
}

// --- Watermark ---------------------------------------------------------------

void AppController::setWatermarkEnabled(bool enabled) {
    if (m_watermark.enabled == enabled) return;
    m_watermark.enabled = enabled;
    pushWatermark();
}

void AppController::setWatermarkText(const QString& text) {
    if (m_watermark.text == text) return;
    m_watermark.text = text;
    pushWatermark();
}

void AppController::setWatermarkPosition(int pos) {
    auto p = static_cast<WatermarkRenderer::Position>(pos);
    if (m_watermark.position == p) return;
    m_watermark.position = p;
    pushWatermark();
}

void AppController::setWatermarkSizePercent(int size) {
    if (m_watermark.sizePercent == size) return;
    m_watermark.sizePercent = size;
    pushWatermark();
}

void AppController::setWatermarkOpacity(qreal opacity) {
    if (qFuzzyCompare(m_watermark.opacity, opacity)) return;
    m_watermark.opacity = opacity;
    pushWatermark();
}

void AppController::setWatermarkDropShadow(bool shadow) {
    if (m_watermark.dropShadow == shadow) return;
    m_watermark.dropShadow = shadow;
    pushWatermark();
}

void AppController::pushWatermark() {
    m_model->setWatermarkOptions(m_watermark);
    emit outputChanged();
    emit stateChanged();
}

// --- Settings ----------------------------------------------------------------

QString AppController::theme() const {
    return AppSettings::instance().theme();
}

void AppController::setTheme(const QString& theme) {
    if (AppSettings::instance().theme() == theme) return;
    AppSettings::instance().setTheme(theme);
    if (QStyleHints* hints = QGuiApplication::styleHints()) {
        if (theme == "dark") hints->setColorScheme(Qt::ColorScheme::Dark);
        else if (theme == "light") hints->setColorScheme(Qt::ColorScheme::Light);
        else hints->setColorScheme(Qt::ColorScheme::Unknown);
    }
    emit themeChanged();
}

QString AppController::language() const {
    return AppSettings::instance().language();
}

void AppController::setLanguage(const QString& lang) {
    if (AppSettings::instance().language() == lang) return;
    AppSettings::instance().setLanguage(lang);
    emit languageChanged();
}

QString AppController::backdrop() const {
    return AppSettings::instance().backdrop();
}

void AppController::setBackdrop(const QString& backdrop) {
    if (AppSettings::instance().backdrop() == backdrop) return;
    AppSettings::instance().setBackdrop(backdrop);
    emit backdropChanged();
}

bool AppController::quickTimeUtc() const {
    return AppSettings::instance().quickTimeUtc();
}

void AppController::setQuickTimeUtc(bool enabled) {
    if (AppSettings::instance().quickTimeUtc() == enabled) return;
    AppSettings::instance().setQuickTimeUtc(enabled);
    emit settingsChanged();
}

QString AppController::exifToolPath() const {
    return AppSettings::instance().exifToolPath();
}

void AppController::setExifToolPath(const QString& path) {
    if (AppSettings::instance().exifToolPath() == path) return;
    AppSettings::instance().setExifToolPath(path);
    emit settingsChanged();
}

QString AppController::appVersion() const {
    return QCoreApplication::applicationVersion();
}

QString AppController::buildNumber() const {
    const QString v = QCoreApplication::applicationVersion();
    const int idx = v.lastIndexOf('.');
    return idx >= 0 ? v.mid(idx + 1) : v;
}

QString AppController::mapCacheDirectory() const {
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/cache/osm";
    QDir().mkpath(dir);
    return dir;
}

