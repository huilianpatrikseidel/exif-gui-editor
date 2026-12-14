#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include <guik/core/signal.hpp>

#include "core/MediaFile.h"
#include "core/MetadataReader.h"
#include "geo/GeoPlace.h"
#include "geo/GeoPoint.h"
#include "ui/AppLibExport.h"
#include "ui/UiDispatcher.h"

namespace ege {

/// Owns background file scanning, ExifTool MetadataReader sessions, preflight checks,
/// and offline GeoPlace resolution on a single worker thread, marshalling results to UI.
class APPLIB_EXPORT MetadataBatchLoader {
public:
    using ScanCallback = std::function<void(uint64_t generation, std::vector<MediaFile> files)>;
    using MetadataCallback = std::function<void(uint64_t generation,
                                                std::unordered_map<std::string, MediaMetadata> meta)>;
    using PreflightCallback = std::function<void(uint64_t generation,
                                                 std::unordered_map<std::string, std::string> problems)>;
    using PlacesCallback = std::function<void(uint64_t generation,
                                              std::unordered_map<std::string, GeoPlace> places)>;

    explicit MetadataBatchLoader(IUiDispatcher* dispatcher);
    ~MetadataBatchLoader();

    MetadataBatchLoader(const MetadataBatchLoader&) = delete;
    MetadataBatchLoader& operator=(const MetadataBatchLoader&) = delete;

    void startScan(const std::vector<std::string>& paths, bool recursive,
                   uint64_t generation, ScanCallback onDone);
    void cancelScan();

    [[nodiscard]] bool readerReady() const noexcept { return m_readerReady; }
    [[nodiscard]] bool isMetadataBusy() const noexcept { return m_metadataBusy; }

    void requestMetadataBatch(uint64_t generation,
                              std::vector<std::string> batch,
                              std::unordered_map<std::string, std::string> sidecars,
                              std::vector<MediaFile> toInspect,
                              MetadataCallback onMeta,
                              PreflightCallback onPreflight);

    void requestRefresh(uint64_t generation,
                        std::vector<std::string> paths,
                        std::unordered_map<std::string, std::string> sidecars,
                        MetadataCallback onMeta);

    void requestPlaces(uint64_t generation,
                       std::vector<GeoPoint> wanted,
                       PlacesCallback onPlaces);

    void postToUi(std::function<void()> fn);

    guik::Signal<> onReaderReady;
    guik::Signal<const std::string&> onSessionProblem;

private:
    void workerLoop();
    void enqueueWorker(std::function<void()> task);

    IUiDispatcher* m_dispatcher = nullptr;
    std::unique_ptr<MetadataReader> m_reader;
    std::thread m_workerThread;
    std::mutex m_workerMutex;
    std::condition_variable m_workerCv;
    std::deque<std::function<void()>> m_workerTasks;
    bool m_workerStopping = false;
    bool m_readerReady = false;
    bool m_metadataBusy = false;

    std::thread m_scanThread;
    std::atomic_bool m_scanCancelled{false};
};

}  // namespace ege
