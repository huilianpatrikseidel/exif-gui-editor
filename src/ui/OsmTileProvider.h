#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <guik/core/application.hpp>
#include <guik/core/irenderer.hpp>
#include <guik/widgets/layout/layout_widgets.hpp>

#include "ui/AppLibExport.h"

namespace ege {

/// GPU OpenStreetMap Web Mercator tile provider implementing guik::IMapTileProvider.
/// Caches PNG tiles on disk (<cacheDir>/{z}/{x}/{y}.png) and uploads RGBA8 textures
/// lazily via an LRU GPU texture cache on the UI thread.
class APPLIB_EXPORT OsmTileProvider final : public guik::IMapTileProvider {
public:
    static constexpr size_t kMaxGpuTiles = 256;

    OsmTileProvider(guik::ApplicationContext& ctx,
                    std::string cacheDir,
                    std::function<void()> onTileUploaded = {});
    ~OsmTileProvider() override;

    OsmTileProvider(const OsmTileProvider&) = delete;
    OsmTileProvider& operator=(const OsmTileProvider&) = delete;

    [[nodiscard]] std::string providerName() const override { return "OpenStreetMap"; }
    [[nodiscard]] guik::TextureHandle getTileTexture(int z, int x, int y) override;
    void requestTile(int z, int x, int y) override;

    void clearGpuCache();

private:
    struct TileKey {
        int z = 0, x = 0, y = 0;
        bool operator==(const TileKey& o) const noexcept {
            return z == o.z && x == o.x && y == o.y;
        }
    };
    struct TileKeyHash {
        size_t operator()(const TileKey& k) const noexcept {
            return (static_cast<size_t>(k.z) << 40) ^
                   (static_cast<size_t>(k.x) << 20) ^
                   static_cast<size_t>(k.y);
        }
    };
    struct Entry {
        guik::TextureHandle texture{0};
        uint64_t lastUsed{0};
    };

    void evictIfNeeded();

    guik::ApplicationContext& m_ctx;
    std::string m_cacheDir;
    std::function<void()> m_onTileUploaded;
    uint64_t m_generation{1};
    uint64_t m_clock{0};
    std::unordered_map<TileKey, Entry, TileKeyHash> m_gpuCache;
    std::unordered_set<TileKey, TileKeyHash> m_inFlight;
    std::unordered_set<TileKey, TileKeyHash> m_failed;
};

}  // namespace ege
