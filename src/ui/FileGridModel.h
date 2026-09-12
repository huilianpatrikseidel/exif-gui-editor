#pragma once
#include <QAbstractListModel>
#include <QHash>
#include <QSet>
#include <QVariantList>
#include <atomic>

#include "core/BatchRunner.h"
#include "core/DateChange.h"
#include "core/FileFilter.h"
#include "core/GeoChange.h"
#include "core/MetadataChange.h"
#include "core/PrivacyChange.h"
#include "core/DatePlanner.h"
#include "core/MediaFile.h"
#include "core/MetadataReader.h"
#include "core/RenameMask.h"
#include "geo/GeoResolver.h"
#include "imaging/WatermarkRenderer.h"
#include "ui/AppLibExport.h"
#include "core/TagRecipe.h"

class QThread;
class MetadataWorker;

// The grid's data source.
//
// The scan walks the filesystem on one thread and metadata is read in batches
// through a persistent ExifTool session on another, so the window never blocks.
// Rows appear as soon as the scan finds them and fill in afterwards, which is
// what lets a folder of ten thousand files show something immediately.
//
// Thumbnails are not held here: QML asks ThumbnailImageProvider for them, and
// only for the tiles actually on screen.
//
// It also holds the pending DatePlanner result. The preview QML draws and the
// commands buildBatch() produces come from that same plan, so what the user
// reads is by construction what gets written.
class APPLIB_EXPORT FileGridModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        PathRole = Qt::UserRole + 1,
        FileNameRole,
        KindRole,
        SizeRole,
        CaptureTimeRole,
        SecondaryTextRole,  // what the tile shows under the name
        BadgeRole,          // short kind/status marker
        BadgeKindRole,      // so QML can colour it without matching on text
        ThumbnailUrlRole,
        ErrorRole,
        HasPositionRole,
        MetadataLoadedRole,
        WillChangeRole,
        TooltipRole,
        NewFileNameRole,
        GeoTextRole,
        PendingGeoRole,
        PlaceRole,          // reverse-geocoded name for the tile's third line
        FilteredOutRole,    // excluded by the Filters section
    };
    Q_ENUM(Roles)

    // Kept parallel to BadgeRole so the delegate never has to compare strings,
    // which would break the moment the UI is translated.
    enum BadgeKind { NoBadge, VideoBadge, ReadOnlyBadge, ErrorBadge, BlockedBadge };
    Q_ENUM(BadgeKind)

    explicit FileGridModel(QObject* parent = nullptr);
    ~FileGridModel() override;

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void load(const QStringList& paths, bool recursive);
    void clear();
    void cancelScan();

    void setDateChange(const DateChange& change);
    DateChange dateChange() const { return m_dateChange; }

    // Empty disables renaming. An invalid mask is kept so the UI can show why.
    void setRenameMask(const QString& mask);
    QString renameMaskError() const;

    void setMetadataChange(const MetadataChange& change);
    MetadataChange metadataChange() const { return m_metadata; }

    void setPrivacyChange(const PrivacyChange& change);
    PrivacyChange privacyChange() const { return m_privacy; }

    void setWatermarkOptions(const WatermarkRenderer::Options& options);
    WatermarkRenderer::Options watermarkOptions() const { return m_watermark; }

    // Narrows what the grid shows and what buildBatch produces. Both consult
    // this one object, so a file hidden by a filter can never be written.
    void setFilter(const FileFilter& filter);
    FileFilter filter() const { return m_filter; }
    int filteredOutCount() const;

    // Every distinct camera in the batch, sorted, for the filter's dropdown.
    // Built from what is loaded rather than from a fixed list, so it names the
    // cameras this user actually has.
    QStringList camerasPresent() const;

    void setGeoChange(const GeoChange& change);
    // Re-reads place names for everything on screen, or drops them when the
    // setting is off. No file is touched: the positions are already held.
    void refreshPlaces();

    // Markers for the map: one per distinct position rather than one per file.
    //
    // A folder shot in one town is thousands of files within a few hundred
    // metres; a MapItemView delegate for each would build thousands of items to
    // draw one dot. Positions are grouped on the same rounded key the place
    // cache uses (~1.1 km) and carry how many files fall in each, so the map
    // stays a fixed cost no matter how large the batch.
    //
    // Includes positions the files already carry and positions they are about
    // to be given, which is what makes the map a preview rather than a report.
    QVariantList positionMarkers(int limit = 500) const;

    // The name already resolved for a position, or empty while the lookup is
    // still in flight. Never blocks: the grid and the map both redraw when
    // placesReady arrives.
    QString placeNameFor(const GeoPoint& point) const;
    // Empty when the track loaded, or when there is no track to load.
    QString trackError() const { return m_trackError; }
    int pendingGeoCount() const;

    bool isLoading() const { return m_loading; }
    int fileCount() const { return m_files.size(); }
    int writableCount() const;
    int unsupportedCount() const;
    int plannedChangeCount() const;

    // How many files in the pending batch this session has already written
    // once. Only meaningful for a relative change; see DateChange::isRelative.
    int plannedChangeAlreadyWrittenCount() const;
    qint64 totalBytes() const;
    qint64 plannedBytes() const;

    // One item per file that will actually change. Files with nothing to do are
    // left out rather than sent as empty commands, so the progress count means
    // what it says.
    QList<BatchRunner::Item> buildBatch(const TagRecipe::Options& options) const;

    // The files the pending batch would touch, for the space check.
    QList<MediaFile> filesToWrite() const;

    // Records what happened to one file and queues a re-read, so the grid shows
    // what is now on disk rather than what was intended.
    void applyOutcome(const BatchRunner::Outcome& outcome);
    void refreshWritten();

signals:
    void loadingChanged(bool loading);
    void summaryChanged();
    void sessionProblem(const QString& message);

private:
    void applyScanResults(const QList<MediaFile>& files);
    void applyMetadata(const QHash<QString, MediaMetadata>& metadata);
    void applyPlaces(const QHash<QString, GeoPlace>& places);
    // Asks the worker to name any position on screen it has not named yet -
    // read from a file or worked out for one. Cheap to call repeatedly: it
    // sends only the coordinates missing from m_places.
    void requestPlaces();
    void applyPreflight(const QHash<QString, QString>& problems);
    void requestNextMetadataBatch();
    void recomputePlans();
    void recomputeAnchors();
    void recomputeGeo();
    // A file is worth writing when its date moves or its name does.
    bool rowWillChange(int row) const;
    // The position a row's place name describes: its own if it has one, else
    // the one it is about to be given. Invalid when it has neither.
    GeoPoint placeAnchorFor(int row) const;
    void setLoading(bool loading);

    QList<MediaFile> m_files;
    QList<DatePlanner::Plan> m_plans;  // aligned with m_files
    QHash<QString, int> m_rowByPath;
    DateChange m_dateChange;
    QString m_renameMaskText;
    RenameMask m_renameMask{QString()};
    QStringList m_newNames;  // aligned with m_files; empty entry means no rename

    MetadataChange m_metadata;
    PrivacyChange m_privacy;
    WatermarkRenderer::Options m_watermark;
    FileFilter m_filter;

    GeoChange m_geoChange;
    QList<GeoPoint> m_anchors;               // from the track, or from the files
    QList<GeoResolver::Result> m_geoResults; // aligned with m_files
    // Every place name on screen, keyed by PlaceLookup::cacheKey - one cache
    // for positions read from files and positions the app worked out, because
    // a file about to join its neighbours should read the same as they do.
    QHash<QString, GeoPlace> m_places;
    QString m_trackError;

    QThread* m_metadataThread = nullptr;
    MetadataWorker* m_metadataWorker = nullptr;
    int m_nextMetadataRow = 0;
    bool m_metadataBusy = false;
    QStringList m_pendingRefresh;
    QSet<QString> m_writtenThisSession;

    bool m_loading = false;
    std::atomic_bool m_scanCancelled{false};
};
