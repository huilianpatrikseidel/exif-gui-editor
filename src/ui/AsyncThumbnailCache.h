#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <guik/core/application.hpp>
#include <guik/core/irenderer.hpp>
#include <guik/core/signal.hpp>

#include "ui/AppLibExport.h"

namespace ege {

/// Asynchronous LRU GPU texture cache for ThumbnailGrid items (replaces QQuickAsyncImageProvider).
/// Decodes photos/videos on guik::TaskPool and uploads RGBA8 textures on the UI thread.
class APPLIB_EXPORT AsyncThumbnailCache {
public:
    static constexpr size_t kMaxEntries = 1000;
    static constexpr int kThumbSize = 256;

    explicit AsyncThumbnailCache(guik::ApplicationContext& ctx);
    ~AsyncThumbnailCache();

    AsyncThumbnailCache(const AsyncThumbnailCache&) = delete;
    AsyncThumbnailCache& operator=(const AsyncThumbnailCache&) = delete;

    struct CachedTex {
        guik::TextureHandle texture{0};
        guik::Vec2I pixelSize{0, 0};
    };

    /// Looks up a cached texture; if absent and not already in flight, schedules background decode.
    CachedTex lookupOrRequest(uint64_t itemId, const std::string& filePath);

    /// Destroys all uploaded GPU textures and invalidates any in-flight tasks.
    void clear();

    /// Emitted on the UI thread when a thumbnail texture finishes uploading.
    guik::Signal<uint64_t, guik::TextureHandle, guik::Vec2I> onThumbnailReady;

private:
    struct Entry {
        guik::TextureHandle texture{0};
        guik::Vec2I pixelSize{0, 0};
        uint64_t lastUsed{0};
    };

    void evictIfNeeded();

    guik::ApplicationContext& m_ctx;
    uint64_t m_generation{1};
    uint64_t m_clock{0};
    std::unordered_map<std::string, Entry> m_cache;
    std::unordered_set<std::string> m_inFlight;
    std::unordered_set<std::string> m_failed;
};

}  // namespace ege
