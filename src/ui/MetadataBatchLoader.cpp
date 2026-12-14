#include "ui/MetadataBatchLoader.h"

#include "core/AppSettings.h"
#include "core/FileScanner.h"
#include "core/PreflightCheck.h"
#include "exiftool/ExifToolLocator.h"

namespace ege {

MetadataBatchLoader::MetadataBatchLoader(IUiDispatcher* dispatcher)
    : m_dispatcher(dispatcher) {
    m_workerThread = std::thread([this]() { workerLoop(); });
    enqueueWorker([this]() {
        m_reader = std::make_unique<MetadataReader>();
        std::string error;
        const ExifToolLocator::Result located =
            ExifToolLocator::locate(AppSettings::instance().exifToolPath());
        if (!located.ok()) {
            const std::string err = located.error;
            postToUi([this, err]() { onSessionProblem.emit(err); });
            return;
        }
        if (!m_reader->start(located.executable, &error)) {
            postToUi([this, error]() { onSessionProblem.emit(error); });
            return;
        }
        postToUi([this]() {
            m_readerReady = true;
            onReaderReady.emit();
        });
    });
}

MetadataBatchLoader::~MetadataBatchLoader() {
    m_scanCancelled.store(true);
    if (m_scanThread.joinable()) m_scanThread.join();

    {
        std::lock_guard lock(m_workerMutex);
        m_workerStopping = true;
    }
    m_workerCv.notify_all();
    if (m_workerThread.joinable()) m_workerThread.join();
}

void MetadataBatchLoader::postToUi(std::function<void()> fn) {
    if (m_dispatcher) {
        m_dispatcher->post(std::move(fn));
    } else if (fn) {
        fn();
    }
}

void MetadataBatchLoader::enqueueWorker(std::function<void()> task) {
    {
        std::lock_guard lock(m_workerMutex);
        if (m_workerStopping) return;
        m_workerTasks.push_back(std::move(task));
    }
    m_workerCv.notify_one();
}

void MetadataBatchLoader::workerLoop() {
    for (;;) {
        std::function<void()> task;
        {
            std::unique_lock lock(m_workerMutex);
            m_workerCv.wait(lock, [this]() { return m_workerStopping || !m_workerTasks.empty(); });
            if (m_workerStopping && m_workerTasks.empty()) break;
            task = std::move(m_workerTasks.front());
            m_workerTasks.pop_front();
        }
        if (task) task();
    }
    if (m_reader) {
        m_reader->stop();
        m_reader.reset();
    }
}

void MetadataBatchLoader::startScan(const std::vector<std::string>& paths, bool recursive,
                                    uint64_t generation, ScanCallback onDone) {
    cancelScan();
    m_scanCancelled.store(false);
    FileScanner::Options options;
    options.recursive = recursive;

    m_scanThread = std::thread([this, paths, options, generation, onDone = std::move(onDone)]() {
        auto files = FileScanner::scan(paths, options, &m_scanCancelled);
        postToUi([generation, files = std::move(files), onDone]() mutable {
            if (onDone) onDone(generation, std::move(files));
        });
    });
}

void MetadataBatchLoader::cancelScan() {
    m_scanCancelled.store(true);
    if (m_scanThread.joinable()) m_scanThread.join();
    m_metadataBusy = false;
}

void MetadataBatchLoader::requestMetadataBatch(uint64_t generation,
                                               std::vector<std::string> batch,
                                               std::unordered_map<std::string, std::string> sidecars,
                                               std::vector<MediaFile> toInspect,
                                               MetadataCallback onMeta,
                                               PreflightCallback onPreflight) {
    if (!m_readerReady || m_metadataBusy || batch.empty()) return;
    m_metadataBusy = true;

    enqueueWorker([this, generation, batch = std::move(batch), sidecars = std::move(sidecars),
                   toInspect = std::move(toInspect), onMeta = std::move(onMeta),
                   onPreflight = std::move(onPreflight)]() {
        if (m_reader) {
            auto meta = m_reader->read(batch, sidecars);
            postToUi([this, generation, meta = std::move(meta), onMeta]() mutable {
                m_metadataBusy = false;
                if (onMeta) onMeta(generation, std::move(meta));
            });
        }
        std::unordered_map<std::string, std::string> problems;
        for (const MediaFile& file : toInspect) {
            problems[file.path] = PreflightCheck::inspect(file).explanation;
        }
        postToUi([generation, problems = std::move(problems), onPreflight]() mutable {
            if (onPreflight) onPreflight(generation, std::move(problems));
        });
    });
}

void MetadataBatchLoader::requestRefresh(uint64_t generation,
                                         std::vector<std::string> paths,
                                         std::unordered_map<std::string, std::string> sidecars,
                                         MetadataCallback onMeta) {
    if (paths.empty()) return;
    m_metadataBusy = true;
    enqueueWorker([this, generation, paths = std::move(paths), sidecars = std::move(sidecars),
                   onMeta = std::move(onMeta)]() {
        if (!m_reader) return;
        auto meta = m_reader->read(paths, sidecars);
        postToUi([this, generation, meta = std::move(meta), onMeta]() mutable {
            m_metadataBusy = false;
            if (onMeta) onMeta(generation, std::move(meta));
        });
    });
}

void MetadataBatchLoader::requestPlaces(uint64_t generation,
                                        std::vector<GeoPoint> wanted,
                                        PlacesCallback onPlaces) {
    if (wanted.empty()) return;
    enqueueWorker([this, generation, wanted = std::move(wanted), onPlaces = std::move(onPlaces)]() {
        if (!m_reader) return;
        auto places = m_reader->resolvePlaces(wanted);
        postToUi([generation, places = std::move(places), onPlaces]() mutable {
            if (onPlaces) onPlaces(generation, std::move(places));
        });
    });
}

}  // namespace ege
