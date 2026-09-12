#include "FileGridModel.h"

#include <QDir>
#include <QFile>
#include <QFutureWatcher>
#include <QLocale>
#include <QThread>
#include <QUrl>
#include <QtConcurrent>
#include <utility>

#include "core/AppSettings.h"
#include "core/FileScanner.h"
#include "core/PreflightCheck.h"
#include "geo/PlaceLookup.h"
#include "geo/TrackLog.h"
#include "exiftool/ExifToolLocator.h"

// ---------------------------------------------------------------------------
// Owns the ExifTool session and runs on its own thread. read() blocks for as
// long as ExifTool takes, which is exactly why it must not be on the GUI one.
// Lives here rather than in a header of its own; AUTOMOC picks it up through
// the .moc include at the end.
// ---------------------------------------------------------------------------
class MetadataWorker : public QObject {
    Q_OBJECT
public:
    MetadataWorker() = default;

public slots:
    void begin() {
        // Constructed here, not as a member: a member is not a child, so it
        // would stay affiliated with the thread that built the worker while its
        // QProcess is driven from this one. Qt warns about it, and a GUI-
        // subsystem binary swallows the warning.
        m_reader = new MetadataReader(this);

        QString error;
        const ExifToolLocator::Result located =
            ExifToolLocator::locate(AppSettings::instance().exifToolPath());
        if (!located.ok()) {
            emit failed(located.error);
            return;
        }
        if (!m_reader->start(located.executable, &error)) {
            emit failed(error);
            return;
        }
        emit ready();
    }

    void readBatch(const QStringList& paths) {
        if (!m_reader) return;
        emit batchReady(m_reader->read(paths));
    }

    void resolvePlaces(const QList<GeoPoint>& points) {
        if (!m_reader) return;
        emit placesReady(m_reader->resolvePlaces(points));
    }

    void inspectBatch(const QList<MediaFile>& files) {
        QHash<QString, QString> problems;
        for (const MediaFile& file : files) {
            problems.insert(file.path, PreflightCheck::inspect(file).explanation);
        }
        emit preflightReady(problems);
    }

    void finish() { if (m_reader) m_reader->stop(); }

signals:
    void ready();
    void failed(const QString& message);
    void batchReady(const QHash<QString, MediaMetadata>& metadata);
    void placesReady(const QHash<QString, GeoPlace>& places);
    void preflightReady(const QHash<QString, QString>& problems);

private:
    MetadataReader* m_reader = nullptr;
};

namespace {

QString humanSize(qint64 bytes) {
    return QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeIecFormat);
}

int badgeKindFor(const MediaFile& file) {
    if (!file.error.isEmpty()) return FileGridModel::ErrorBadge;
    if (!file.preflightProblem.isEmpty()) return FileGridModel::BlockedBadge;
    switch (file.kind) {
        case MediaFile::Kind::Video:    return FileGridModel::VideoBadge;
        case MediaFile::Kind::ReadOnly: return FileGridModel::ReadOnlyBadge;
        default:                        return FileGridModel::NoBadge;
    }
}

QString badgeFor(const MediaFile& file) {
    switch (badgeKindFor(file)) {
        case FileGridModel::ErrorBadge:    return QObject::tr("!");
        case FileGridModel::BlockedBadge:  return QObject::tr("BLOCKED");
        case FileGridModel::VideoBadge:    return QObject::tr("VIDEO");
        case FileGridModel::ReadOnlyBadge: return QObject::tr("READ-ONLY");
        default:                           return {};
    }
}

QString describeCurrent(const MediaFile& file) {
    if (!file.captureTime.isValid()) {
        return QObject::tr("no date — %1").arg(humanSize(file.sizeBytes));
    }
    const QString when = QLocale().toString(file.captureTime, QLocale::ShortFormat);

    // Saying where the date came from matters: a value taken from
    // FileModifyDate is the filesystem's guess, not the camera's answer, and the
    // user is about to overwrite things based on it.
    if (file.captureTimeSource == "System:FileModifyDate") {
        return QObject::tr("%1 (file date)").arg(when);
    }
    return when;
}

QString secondaryTextFor(const MediaFile& file, const DatePlanner::Plan& plan,
                         bool changeActive, const QString& newName) {
    if (!file.error.isEmpty()) return file.error;
    if (!file.metadataLoaded) return QObject::tr("reading…");

    // A rename is the more visible change of the two, so it wins the one line
    // the tile has.
    if (!newName.isEmpty() && newName != file.fileName()) {
        return QObject::tr("→ %1").arg(newName);
    }
    if (changeActive && plan.willChange) {
        // Only the destination. Two timestamps do not fit in a tile, and eliding
        // them leaves the new value - the one being committed - cut in half. The
        // arrow marks it as pending; the tooltip carries both.
        return QObject::tr("→ %1").arg(
            QLocale().toString(plan.newTime, QLocale::ShortFormat));
    }
    if (changeActive && !plan.skipReason.isEmpty()) {
        return QObject::tr("unchanged — %1").arg(plan.skipReason);
    }
    return describeCurrent(file);
}

}  // namespace

FileGridModel::FileGridModel(QObject* parent) : QAbstractListModel(parent) {
    qRegisterMetaType<MediaMetadata>("MediaMetadata");
    qRegisterMetaType<QHash<QString, MediaMetadata>>("QHash<QString,MediaMetadata>");
    qRegisterMetaType<QHash<QString, QString>>("QHash<QString,QString>");
    qRegisterMetaType<QList<MediaFile>>("QList<MediaFile>");
    qRegisterMetaType<QList<GeoPoint>>("QList<GeoPoint>");
    qRegisterMetaType<QHash<QString, GeoPlace>>("QHash<QString,GeoPlace>");

    m_metadataThread = new QThread(this);
    m_metadataWorker = new MetadataWorker;
    m_metadataWorker->moveToThread(m_metadataThread);

    connect(m_metadataThread, &QThread::started, m_metadataWorker, &MetadataWorker::begin);
    connect(m_metadataThread, &QThread::finished, m_metadataWorker, &QObject::deleteLater);
    connect(m_metadataWorker, &MetadataWorker::ready, this,
            [this]() { requestNextMetadataBatch(); });
    connect(m_metadataWorker, &MetadataWorker::failed, this,
            [this](const QString& message) {
                setLoading(false);
                emit sessionProblem(message);
            });
    connect(m_metadataWorker, &MetadataWorker::batchReady, this,
            [this](const QHash<QString, MediaMetadata>& metadata) {
                m_metadataBusy = false;
                applyMetadata(metadata);
                requestNextMetadataBatch();
            });
    connect(m_metadataWorker, &MetadataWorker::placesReady, this,
            [this](const QHash<QString, GeoPlace>& places) { applyPlaces(places); });
    connect(m_metadataWorker, &MetadataWorker::preflightReady, this,
            [this](const QHash<QString, QString>& problems) {
                applyPreflight(problems);
            });

    m_metadataThread->start();
}

FileGridModel::~FileGridModel() {
    if (m_metadataThread) {
        QMetaObject::invokeMethod(m_metadataWorker, "finish", Qt::BlockingQueuedConnection);
        m_metadataThread->quit();
        m_metadataThread->wait();
    }
}

QHash<int, QByteArray> FileGridModel::roleNames() const {
    return {
        {PathRole, "filePath"},
        {FileNameRole, "fileName"},
        {KindRole, "kind"},
        {SizeRole, "sizeBytes"},
        {CaptureTimeRole, "captureTime"},
        {SecondaryTextRole, "secondaryText"},
        {BadgeRole, "badge"},
        {BadgeKindRole, "badgeKind"},
        {ThumbnailUrlRole, "thumbnailUrl"},
        {ErrorRole, "errorText"},
        {HasPositionRole, "hasPosition"},
        {MetadataLoadedRole, "metadataLoaded"},
        {WillChangeRole, "willChange"},
        {TooltipRole, "tooltip"},
        {NewFileNameRole, "newFileName"},
        {GeoTextRole, "geoText"},
        {PendingGeoRole, "pendingGeo"},
        {PlaceRole, "place"},
        {FilteredOutRole, "filteredOut"},
    };
}

int FileGridModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : m_files.size();
}

QVariant FileGridModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_files.size()) return {};
    const MediaFile& file = m_files.at(index.row());
    const DatePlanner::Plan& plan = m_plans.at(index.row());
    const bool changeActive = !m_dateChange.isNoop();

    switch (role) {
        case Qt::DisplayRole:
        case FileNameRole:       return file.fileName();
        case PathRole:           return file.path;
        case KindRole:           return static_cast<int>(file.kind);
        case SizeRole:           return file.sizeBytes;
        case CaptureTimeRole:    return file.captureTime;
        case SecondaryTextRole:
            return secondaryTextFor(file, plan, changeActive,
                                    m_newNames.at(index.row()));
        case BadgeRole:          return badgeFor(file);
        case BadgeKindRole:      return badgeKindFor(file);
        case ErrorRole:          return file.error;
        case HasPositionRole:    return file.position.isValid();
        case MetadataLoadedRole: return file.metadataLoaded;
        case WillChangeRole:     return rowWillChange(index.row());
        case NewFileNameRole:    return m_newNames.at(index.row());
        case PendingGeoRole:
            return index.row() < m_geoResults.size() &&
                   m_geoResults.at(index.row()).ok();
        case FilteredOutRole:    return !m_filter.accepts(file);
        case PlaceRole: {
            // The file's own place when it has one, otherwise the place of the
            // position it is about to be given. One cache serves both, so a
            // file about to join its neighbours reads the same as they do.
            const GeoPoint point = placeAnchorFor(index.row());
            if (!point.isValid()) return QString();
            return m_places.value(PlaceLookup::cacheKey(point)).shortName();
        }
        case GeoTextRole: {
            if (file.position.isValid()) {
                const QString coordinates = file.position.toDisplayString();
                const QString name =
                    m_places.value(PlaceLookup::cacheKey(file.position)).displayName();
                return name.isEmpty() ? coordinates
                                      : tr("%1 — %2").arg(name, coordinates);
            }
            if (index.row() >= m_geoResults.size()) return QString();
            const GeoResolver::Result& geo = m_geoResults.at(index.row());
            if (geo.ok()) {
                // Extrapolated from one side is a guess; interpolated between
                // two fixes is not. The tile says which.
                return geo.interpolated
                           ? tr("to %1").arg(geo.position.toDisplayString())
                           : tr("to %1 (nearest fix)").arg(geo.position.toDisplayString());
            }
            return geo.reason;
        }
        case ThumbnailUrlRole:
            // The provider takes the path verbatim; percent-encoding keeps
            // spaces and accents intact through the URL.
            return QString("image://thumbnails/%1")
                .arg(QString::fromUtf8(QUrl::toPercentEncoding(file.path)));
        case TooltipRole: {
            QString tip = file.path;
            const QString& newName = m_newNames.at(index.row());
            if (!newName.isEmpty() && newName != file.fileName()) {
                tip += "\n\n" + tr("renamed to %1").arg(newName);
            }
            if (changeActive && plan.willChange) {
                tip += "\n\n" + tr("%1  →  %2")
                                    .arg(file.captureTime.isValid()
                                             ? QLocale().toString(file.captureTime,
                                                                  QLocale::LongFormat)
                                             : tr("no date"),
                                         QLocale().toString(plan.newTime,
                                                            QLocale::LongFormat));
            } else if (changeActive && !plan.skipReason.isEmpty()) {
                tip += "\n\n" + tr("unchanged — %1").arg(plan.skipReason);
            }
            return tip;
        }
        default: return {};
    }
}

void FileGridModel::cancelScan() {
    m_scanCancelled.store(true);
}

void FileGridModel::clear() {
    m_scanCancelled.store(true);
    beginResetModel();
    m_files.clear();
    m_plans.clear();
    m_geoResults.clear();
    m_anchors.clear();
    m_places.clear();
    m_rowByPath.clear();
    m_writtenThisSession.clear();
    m_nextMetadataRow = 0;
    endResetModel();
    emit summaryChanged();
}

void FileGridModel::load(const QStringList& paths, bool recursive) {
    clear();
    setLoading(true);
    m_scanCancelled.store(false);

    FileScanner::Options options;
    options.recursive = recursive;

    auto* watcher = new QFutureWatcher<QList<MediaFile>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher]() {
        applyScanResults(watcher->result());
        watcher->deleteLater();
    });
    watcher->setFuture(QtConcurrent::run(
        [this, paths, options]() {
            return FileScanner::scan(paths, options, &m_scanCancelled);
        }));
}

void FileGridModel::applyScanResults(const QList<MediaFile>& files) {
    if (!files.isEmpty()) {
        beginInsertRows(QModelIndex(), 0, files.size() - 1);
        m_files = files;
        for (int row = 0; row < m_files.size(); ++row) {
            m_rowByPath.insert(m_files.at(row).path, row);
        }
        endInsertRows();
    }

    recomputePlans();

    if (m_files.isEmpty()) {
        setLoading(false);
        return;
    }
    requestNextMetadataBatch();
}

void FileGridModel::requestNextMetadataBatch() {
    if (m_metadataBusy) return;
    if (m_nextMetadataRow >= m_files.size()) {
        setLoading(false);
        return;
    }

    QStringList batch;
    const int start = m_nextMetadataRow;
    const int end = qMin(m_nextMetadataRow + MetadataReader::batchSize(), m_files.size());
    for (int row = start; row < end; ++row) {
        batch << m_files.at(row).path;
    }
    m_nextMetadataRow = end;
    m_metadataBusy = true;

    QMetaObject::invokeMethod(m_metadataWorker, "readBatch", Qt::QueuedConnection,
                              Q_ARG(QStringList, batch));

    QList<MediaFile> toInspect;
    for (int row = start; row < end; ++row) toInspect << m_files.at(row);
    QMetaObject::invokeMethod(m_metadataWorker, "inspectBatch", Qt::QueuedConnection,
                              Q_ARG(QList<MediaFile>, toInspect));
}

void FileGridModel::applyPreflight(const QHash<QString, QString>& problems) {
    int firstRow = -1;
    int lastRow = -1;

    for (auto it = problems.constBegin(); it != problems.constEnd(); ++it) {
        const auto row = m_rowByPath.constFind(it.key());
        if (row == m_rowByPath.constEnd()) continue;
        m_files[*row].preflightProblem = it.value();
        m_files[*row].preflightChecked = true;
        firstRow = (firstRow < 0) ? *row : qMin(firstRow, *row);
        lastRow = qMax(lastRow, *row);
    }

    if (firstRow >= 0) {
        // A blocked file has nothing to plan, so the plan has to be redone.
        recomputePlans();
        emit dataChanged(index(firstRow), index(lastRow));
    }
}

void FileGridModel::applyMetadata(const QHash<QString, MediaMetadata>& metadata) {
    int firstRow = -1;
    int lastRow = -1;

    for (auto it = metadata.constBegin(); it != metadata.constEnd(); ++it) {
        const auto row = m_rowByPath.constFind(it.key());
        if (row == m_rowByPath.constEnd()) continue;
        it.value().applyTo(m_files[*row]);
        firstRow = (firstRow < 0) ? *row : qMin(firstRow, *row);
        lastRow = qMax(lastRow, *row);
    }

    if (firstRow >= 0) {
        // The plan is a function of the capture times, so it is stale the moment
        // new ones arrive - and in Neighbours mode so are the anchors, which are
        // the positions of these very files.
        recomputeAnchors();
        recomputePlans();
        emit dataChanged(index(firstRow), index(lastRow));
    }
}

void FileGridModel::setDateChange(const DateChange& change) {
    m_dateChange = change;
    recomputePlans();
}

void FileGridModel::setRenameMask(const QString& mask) {
    if (m_renameMaskText == mask) return;
    m_renameMaskText = mask;
    m_renameMask = RenameMask(mask);
    recomputePlans();
}

QString FileGridModel::renameMaskError() const {
    if (m_renameMaskText.isEmpty()) return {};
    return m_renameMask.error();
}

bool FileGridModel::rowWillChange(int row) const {
    const MediaFile& file = m_files.at(row);
    // A filtered-out file is not part of the batch at all, so nothing about it
    // "will change" - the grid and buildBatch both start here.
    if (!m_filter.accepts(file)) return false;
    if (!file.isWritable() || !file.preflightProblem.isEmpty()) return false;

    if (m_plans.at(row).willChange) return true;
    if (row < m_geoResults.size() && m_geoResults.at(row).ok()) return true;
    // Descriptive fields and strips apply to every writable file in the batch;
    // unlike a date shift there is no per-file reason for them not to.
    if (!m_metadata.isNoop() || !m_privacy.isNoop()) return true;
    if (m_watermark.enabled && WatermarkRenderer::isSupported(file.path)) return true;
    const QString& newName = m_newNames.at(row);
    return !newName.isEmpty() && newName != file.fileName();
}

int FileGridModel::filteredOutCount() const {
    if (m_filter.isNoop()) return 0;
    int count = 0;
    for (const MediaFile& file : m_files) {
        if (!m_filter.accepts(file)) ++count;
    }
    return count;
}

QStringList FileGridModel::camerasPresent() const {
    QSet<QString> seen;
    for (const MediaFile& file : m_files) {
        const QString camera = FileFilter::cameraOf(file);
        if (!camera.isEmpty()) seen.insert(camera);
    }
    QStringList cameras(seen.constBegin(), seen.constEnd());
    cameras.sort(Qt::CaseInsensitive);
    return cameras;
}

void FileGridModel::setMetadataChange(const MetadataChange& change) {
    m_metadata = change;
    recomputePlans();
}

void FileGridModel::setPrivacyChange(const PrivacyChange& change) {
    m_privacy = change;
    recomputePlans();
}

void FileGridModel::setWatermarkOptions(const WatermarkRenderer::Options& options) {
    m_watermark = options;
    recomputePlans();
}

void FileGridModel::setFilter(const FileFilter& filter) {
    m_filter = filter;
    // The filter changes which rows are in the batch, so every derived number
    // and every tile has to be recomputed, not just the hidden ones.
    recomputePlans();
    if (!m_files.isEmpty()) {
        emit dataChanged(index(0), index(m_files.size() - 1));
    }
}

int FileGridModel::pendingGeoCount() const {
    int count = 0;
    for (const GeoResolver::Result& result : m_geoResults) {
        if (result.ok()) ++count;
    }
    return count;
}

void FileGridModel::setGeoChange(const GeoChange& change) {
    m_geoChange = change;
    recomputeAnchors();
    recomputePlans();
}

void FileGridModel::recomputeAnchors() {
    m_anchors.clear();
    m_trackError.clear();

    if (m_geoChange.mode == GeoChange::Mode::TrackLog) {
        if (m_geoChange.trackFile.isEmpty()) return;
        if (!TrackLog::canPreview(m_geoChange.trackFile)) {
            // ExifTool reads ten formats this class does not. The write still
            // works; only the preview is unavailable, and saying so beats
            // showing an empty grid as though nothing would happen.
            m_trackError = tr("This format cannot be previewed here, but ExifTool "
                              "will still read it when writing.");
            return;
        }
        QString error;
        m_anchors = TrackLog::load(m_geoChange.trackFile, &error);
        m_trackError = error;
        return;
    }

    if (m_geoChange.mode == GeoChange::Mode::Neighbours) {
        // Every file that already carries a position becomes an anchor for the
        // ones that do not.
        for (const MediaFile& file : m_files) {
            if (file.position.isValid() && file.captureTime.isValid()) {
                GeoPoint anchor = file.position;
                anchor.timestamp = file.captureTime;
                m_anchors.append(anchor);
            }
        }
        std::sort(m_anchors.begin(), m_anchors.end(),
                  [](const GeoPoint& a, const GeoPoint& b) {
                      return a.timestamp < b.timestamp;
                  });
        if (m_anchors.isEmpty()) {
            m_trackError = tr("No file in this batch has a position to work from.");
        }
    }
}

void FileGridModel::recomputeGeo() {
    m_geoResults.clear();
    m_geoResults.reserve(m_files.size());

    GeoResolver::Options options;
    options.maxInterpolationSecs = m_geoChange.maxInterpolationSecs;
    options.maxExtrapolationSecs = m_geoChange.maxExtrapolationSecs;

    // A pin needs no anchors and no capture time - it is one position for every
    // file, so GeoResolver has nothing to resolve. Built here rather than given
    // to the resolver, which only ever answers "where was this at this time".
    const bool manual = m_geoChange.mode == GeoChange::Mode::Manual;
    GeoResolver::Result pinned;
    if (manual) {
        pinned.position = m_geoChange.manualPosition;
        pinned.interpolated = true;  // exact, not extrapolated past a track end
    }

    const bool active =
        !m_geoChange.isNoop() && (manual ? true : !m_anchors.isEmpty());
    for (const MediaFile& file : m_files) {
        if (!active || !file.isWritable() || !file.preflightProblem.isEmpty()) {
            m_geoResults.append(GeoResolver::Result());
            continue;
        }
        // A file that already has a position is left alone: the point is to
        // fill gaps, not to overwrite what the camera recorded. The pin follows
        // the same rule, so dropping one cannot silently move a photo the
        // camera had already placed.
        if (file.position.isValid()) {
            m_geoResults.append(GeoResolver::Result());
            continue;
        }
        if (manual) {
            m_geoResults.append(pinned);
            continue;
        }
        m_geoResults.append(GeoResolver::resolve(m_anchors, file.captureTime, options));
    }

    requestPlaces();
}

QString FileGridModel::placeNameFor(const GeoPoint& point) const {
    if (!point.isValid()) return {};
    return m_places.value(PlaceLookup::cacheKey(point)).displayName();
}

QVariantList FileGridModel::positionMarkers(int limit) const {
    struct Cluster {
        double latitude = 0.0;
        double longitude = 0.0;
        int files = 0;
        bool pending = false;   // at least one file here is about to be written
    };
    QHash<QString, Cluster> byKey;
    QStringList order;

    for (int row = 0; row < m_files.size(); ++row) {
        const GeoPoint point = placeAnchorFor(row);
        if (!point.isValid()) continue;
        const QString key = PlaceLookup::cacheKey(point);
        auto it = byKey.find(key);
        if (it == byKey.end()) {
            if (order.size() >= limit) continue;
            Cluster fresh;
            // The first position in a cluster names it, rather than the rounded
            // key: a marker should sit on a real file, not on a grid corner.
            fresh.latitude = point.latitude;
            fresh.longitude = point.longitude;
            it = byKey.insert(key, fresh);
            order.append(key);
        }
        it->files += 1;
        if (!m_files.at(row).position.isValid()) it->pending = true;
    }

    QVariantList markers;
    markers.reserve(order.size());
    for (const QString& key : order) {
        const Cluster& cluster = byKey.value(key);
        QVariantMap marker;
        marker.insert("latitude", cluster.latitude);
        marker.insert("longitude", cluster.longitude);
        marker.insert("files", cluster.files);
        marker.insert("pending", cluster.pending);
        marker.insert("place", m_places.value(key).shortName());
        markers.append(marker);
    }
    return markers;
}

GeoPoint FileGridModel::placeAnchorFor(int row) const {
    if (row < 0 || row >= m_files.size()) return {};
    const GeoPoint& own = m_files.at(row).position;
    if (own.isValid()) return own;
    if (row >= m_geoResults.size()) return {};
    const GeoResolver::Result& geo = m_geoResults.at(row);
    return geo.ok() ? geo.position : GeoPoint();
}

void FileGridModel::requestPlaces() {
    if (!m_metadataWorker || !AppSettings::instance().showPlaceNames()) return;

    // Only coordinates nothing has named yet. The worker's own cache would
    // answer the rest for free, but not crossing the thread at all is cheaper
    // still - and this runs on every keystroke in the tolerance spin boxes.
    QList<GeoPoint> wanted;
    QSet<QString> seen;
    const auto want = [&](const GeoPoint& point) {
        if (!point.isValid()) return;
        const QString key = PlaceLookup::cacheKey(point);
        if (m_places.contains(key) || seen.contains(key)) return;
        seen.insert(key);
        wanted.append(point);
    };

    for (const MediaFile& file : std::as_const(m_files)) want(file.position);
    for (const GeoResolver::Result& geo : std::as_const(m_geoResults)) {
        if (geo.ok()) want(geo.position);
    }
    // The pin, even when it will be given to no file at all - the map names it
    // so the user can tell they dropped it where they meant to.
    want(m_geoChange.manualPosition);
    if (wanted.isEmpty()) return;

    // The functor overload, not the string-based one: resolvePlaces is a slot
    // here, but a name typo in the string form fails silently at run time - the
    // way BatchRunner::stop() once did. See CLAUDE.md.
    QMetaObject::invokeMethod(m_metadataWorker, [worker = m_metadataWorker, wanted]() {
        worker->resolvePlaces(wanted);
    });
}

void FileGridModel::refreshPlaces() {
    if (!AppSettings::instance().showPlaceNames()) {
        if (m_places.isEmpty()) return;
        m_places.clear();
    }
    requestPlaces();
    if (m_files.isEmpty()) return;
    emit dataChanged(index(0), index(m_files.size() - 1), {PlaceRole, GeoTextRole});
}

void FileGridModel::applyPlaces(const QHash<QString, GeoPlace>& places) {
    if (places.isEmpty()) return;
    m_places.insert(places);
    // Not only the grid: the map's pin label and its marker tooltips read the
    // same cache, and they are driven by summaryChanged rather than by rows.
    emit summaryChanged();
    if (m_files.isEmpty()) return;
    emit dataChanged(index(0), index(m_files.size() - 1), {PlaceRole, GeoTextRole});
}

void FileGridModel::recomputePlans() {
    m_plans = DatePlanner::plan(m_files, m_dateChange);
    recomputeGeo();

    // The name is built from the date the file will end up with, not the one it
    // has now - otherwise renaming and re-dating in one pass disagree.
    m_newNames.clear();
    m_newNames.reserve(m_files.size());
    const bool renaming = !m_renameMaskText.isEmpty() && m_renameMask.isValid();
    for (int row = 0; row < m_files.size(); ++row) {
        const MediaFile& file = m_files.at(row);
        const DatePlanner::Plan& plan = m_plans.at(row);
        const QDateTime when =
            plan.newTime.isValid() ? plan.newTime : file.captureTime;
        m_newNames << ((renaming && when.isValid() && file.isWritable() &&
                        file.preflightProblem.isEmpty())
                           ? m_renameMask.preview(when, file.fileName())
                           : QString());
    }

    if (!m_files.isEmpty()) {
        emit dataChanged(index(0), index(m_files.size() - 1),
                         {SecondaryTextRole, WillChangeRole, TooltipRole,
                          NewFileNameRole, GeoTextRole, PendingGeoRole,
                          PlaceRole});
    }
    emit summaryChanged();
}

int FileGridModel::plannedChangeCount() const {
    int count = 0;
    for (int row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row)) ++count;
    }
    return count;
}

int FileGridModel::plannedChangeAlreadyWrittenCount() const {
    int count = 0;
    for (int row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row) && m_writtenThisSession.contains(m_files.at(row).path)) {
            ++count;
        }
    }
    return count;
}

qint64 FileGridModel::plannedBytes() const {
    qint64 total = 0;
    for (int row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row)) total += m_files.at(row).sizeBytes;
    }
    return total;
}

QList<BatchRunner::Item> FileGridModel::buildBatch(
    const TagRecipe::Options& options) const {
    QList<BatchRunner::Item> items;
    const bool renaming = !m_renameMaskText.isEmpty() && m_renameMask.isValid();

    for (int row = 0; row < m_files.size(); ++row) {
        // rowWillChange already refuses anything the filter excludes, so the
        // batch cannot contain a file the grid is not showing as changing.
        if (!rowWillChange(row)) continue;

        const MediaFile& file = m_files.at(row);
        const DatePlanner::Plan& plan = m_plans.at(row);

        // Per-file options: the rename expression carries this file's own date.
        TagRecipe::Options perFile = options;
        perFile.metadata = m_metadata;
        perFile.privacy = m_privacy;
        if (row < m_geoResults.size() && m_geoResults.at(row).ok()) {
            perFile.geoPosition = m_geoResults.at(row).position;
        }
        if (renaming) {
            perFile.renameMask = m_renameMask.dateFormat();
            // With a date change in flight the tags are rewritten first, so
            // CreateDate holds the new value. Without one, name from exactly the
            // tag the grid displayed, or the preview would be a different date.
            perFile.renameSourceTag =
                plan.newTime.isValid() ? QString("CreateDate") : file.captureTimeSource;
        }

        BatchRunner::Item item;
        item.path = file.path;
        item.sizeBytes = file.sizeBytes;

        const bool applyWm = m_watermark.enabled && WatermarkRenderer::isSupported(file.path);
        if (applyWm) {
            const QDateTime dateForWm = plan.newTime.isValid() ? plan.newTime : file.captureTime;
            const QString wmText = WatermarkRenderer::formatText(
                m_watermark.text, dateForWm, m_metadata.caption, m_metadata.copyright, file.cameraModel);

            const bool hasDest = !options.destinationDirectory.isEmpty();
            const QString srcPath = file.path;

            if (hasDest) {
                QString destPath = QDir(options.destinationDirectory).filePath(file.fileName());
                item.preAction = [srcPath, destPath, wmOpts = m_watermark, wmText](QString* err) {
                    if (!WatermarkRenderer::applyToFile(srcPath, destPath, wmOpts, wmText)) {
                        if (err) *err = QString("Failed to render watermark to: %1").arg(destPath);
                        return false;
                    }
                    return true;
                };

                TagRecipe::Options wmRecipeOpts = perFile;
                wmRecipeOpts.destinationDirectory.clear();
                wmRecipeOpts.overwriteInPlace = false;
                wmRecipeOpts.copyTagsFromFile = srcPath;

                MediaFile destMediaFile = file;
                destMediaFile.path = destPath;

                item.command = TagRecipe::forFile(destMediaFile, plan.newTime, wmRecipeOpts);
            } else {
                const QString tempPath = srcPath + ".ege_wm_tmp.jpg";
                item.preAction = [srcPath, tempPath, wmOpts = m_watermark, wmText](QString* err) {
                    if (!WatermarkRenderer::applyToFile(srcPath, tempPath, wmOpts, wmText)) {
                        if (err) *err = QString("Failed to render watermark to temporary file.");
                        return false;
                    }
                    return true;
                };

                TagRecipe::Options wmRecipeOpts = perFile;
                wmRecipeOpts.destinationDirectory.clear();
                wmRecipeOpts.overwriteInPlace = false;
                wmRecipeOpts.copyTagsFromFile = srcPath;

                MediaFile tempMediaFile = file;
                tempMediaFile.path = tempPath;

                item.command = TagRecipe::forFile(tempMediaFile, plan.newTime, wmRecipeOpts);

                item.postAction = [srcPath, tempPath](QString* err) {
                    if (QFile::exists(srcPath)) {
                        if (!QFile::remove(srcPath)) {
                            if (err) *err = QString("Could not overwrite original file: %1").arg(srcPath);
                            return false;
                        }
                    }
                    if (!QFile::rename(tempPath, srcPath)) {
                        if (err) *err = QString("Could not rename temporary file over original: %1").arg(srcPath);
                        return false;
                    }
                    return true;
                };
            }
        } else {
            item.command = TagRecipe::forFile(file, plan.newTime, perFile);
        }

        if (item.command.isEmpty() && !item.preAction) continue;
        items.append(item);
    }
    return items;
}

QList<MediaFile> FileGridModel::filesToWrite() const {
    QList<MediaFile> files;
    for (int row = 0; row < m_files.size(); ++row) {
        if (rowWillChange(row)) files << m_files.at(row);
    }
    return files;
}

void FileGridModel::applyOutcome(const BatchRunner::Outcome& outcome) {
    const auto row = m_rowByPath.constFind(outcome.path);
    if (row == m_rowByPath.constEnd()) return;

    MediaFile& file = m_files[*row];
    file.error = outcome.ok ? QString() : outcome.message;
    if (outcome.ok) {
        m_pendingRefresh << outcome.path;
        m_writtenThisSession.insert(outcome.path);
    }

    emit dataChanged(index(*row), index(*row));
}

void FileGridModel::refreshWritten() {
    if (m_pendingRefresh.isEmpty()) return;

    // Re-read what is now on disk. Showing the intended value would hide a write
    // that silently did something else.
    const QStringList paths = m_pendingRefresh;
    m_pendingRefresh.clear();
    for (const QString& path : paths) {
        const auto row = m_rowByPath.constFind(path);
        if (row != m_rowByPath.constEnd()) m_files[*row].metadataLoaded = false;
    }

    m_metadataBusy = true;
    QMetaObject::invokeMethod(m_metadataWorker, "readBatch", Qt::QueuedConnection,
                              Q_ARG(QStringList, paths));
    setLoading(true);
}

void FileGridModel::setLoading(bool loading) {
    if (m_loading == loading) return;
    m_loading = loading;
    emit loadingChanged(loading);
}

int FileGridModel::writableCount() const {
    int count = 0;
    for (const MediaFile& file : m_files) {
        if (file.isWritable()) ++count;
    }
    return count;
}

int FileGridModel::unsupportedCount() const {
    return m_files.size() - writableCount();
}

qint64 FileGridModel::totalBytes() const {
    qint64 total = 0;
    for (const MediaFile& file : m_files) total += file.sizeBytes;
    return total;
}

#include "FileGridModel.moc"
