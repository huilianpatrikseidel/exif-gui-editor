#include "ui/OsmTileProvider.h"

#include "common/Utf8.h"
#include "imaging/ImageBuffer.h"

#include <guik/platform/http_client.hpp>

#ifndef EGE_APP_VERSION
#define EGE_APP_VERSION "1.0.0"
#endif

#include <fstream>
#include <limits>
#include <memory>

namespace ege {

OsmTileProvider::OsmTileProvider(guik::ApplicationContext& ctx,
                                 std::string cacheDir,
                                 std::function<void()> onTileUploaded)
    : m_ctx(ctx)
    , m_cacheDir(std::move(cacheDir))
    , m_onTileUploaded(std::move(onTileUploaded)) {
    if (!m_cacheDir.empty()) createDirectories(m_cacheDir);
}

OsmTileProvider::~OsmTileProvider() {
    clearGpuCache();
}

void OsmTileProvider::clearGpuCache() {
    ++m_generation;
    if (auto* renderer = m_ctx.renderer()) {
        for (const auto& [key, entry] : m_gpuCache) {
            if (entry.texture != 0) renderer->destroyTexture(entry.texture);
        }
    }
    m_gpuCache.clear();
    m_inFlight.clear();
    m_failed.clear();
}

void OsmTileProvider::evictIfNeeded() {
    if (m_gpuCache.size() <= kMaxGpuTiles) return;
    auto* renderer = m_ctx.renderer();
    while (m_gpuCache.size() > kMaxGpuTiles) {
        auto oldest = m_gpuCache.end();
        uint64_t minTick = std::numeric_limits<uint64_t>::max();
        for (auto it = m_gpuCache.begin(); it != m_gpuCache.end(); ++it) {
            if (it->second.lastUsed < minTick) {
                minTick = it->second.lastUsed;
                oldest = it;
            }
        }
        if (oldest == m_gpuCache.end()) break;
        if (renderer && oldest->second.texture != 0) {
            renderer->destroyTexture(oldest->second.texture);
        }
        m_gpuCache.erase(oldest);
    }
}

guik::TextureHandle OsmTileProvider::getTileTexture(int z, int x, int y) {
    const TileKey key{z, x, y};
    if (const auto it = m_gpuCache.find(key); it != m_gpuCache.end()) {
        it->second.lastUsed = ++m_clock;
        return it->second.texture;
    }
    return 0;
}

void OsmTileProvider::requestTile(int z, int x, int y) {
    if (z < 0 || z > 19) return;
    const TileKey key{z, x, y};
    if (m_gpuCache.contains(key) || m_inFlight.contains(key) || m_failed.contains(key)) {
        return;
    }

    m_inFlight.insert(key);
    const uint64_t gen = m_generation;
    const std::string cacheDir = m_cacheDir;
    auto decoded = std::make_shared<ImageBuffer>();

    m_ctx.taskPool().submitTask(
        guik::TaskPriority::Low,
        "FetchOsmTile",
        [z, x, y, cacheDir, decoded](const guik::CancellationToken& tok, auto) {
            if (tok.isCancelled()) return;

            const std::string zDir = joinPath(cacheDir, std::to_string(z));
            const std::string xDir = joinPath(zDir, std::to_string(x));
            const std::string tilePath = joinPath(xDir, std::to_string(y) + ".png");

            // 1. Check disk cache first
            if (fileExists(tilePath)) {
                *decoded = ImageBuffer::decodeFromFile(tilePath, false);
                if (decoded->isValid()) return;
            }

            if (tok.isCancelled()) return;

            // 2. Fetch over HTTPS using GUIK native OS HTTP stack
            const std::string url = "https://tile.openstreetmap.org/" +
                std::to_string(z) + "/" + std::to_string(x) + "/" + std::to_string(y) + ".png";
            guik::HttpRequestOptions httpOpts;
            httpOpts.user_agent = std::string("ExifGuiEditor/") + EGE_APP_VERSION +
                " (+https://github.com/huilianpatrikseidel/exif-gui-editor)";
            httpOpts.timeout_ms = 8000;
            const guik::HttpResponse resp = guik::httpGet(url, httpOpts);
            if (!resp.ok()) return;

            *decoded = ImageBuffer::decodeFromMemory(resp.body.data(), resp.body.size(), false);
            if (!decoded->isValid()) return;

            // 3. Persist valid PNG to disk cache
            if (!cacheDir.empty()) {
                createDirectories(xDir);
                std::ofstream out(pathFromUtf8(tilePath), std::ios::binary | std::ios::trunc);
                if (out.is_open()) {
                    out.write(reinterpret_cast<const char*>(resp.body.data()),
                              static_cast<std::streamsize>(resp.body.size()));
                }
            }
        },
        [this, gen, key, decoded]() {
            if (gen != m_generation) return;
            m_inFlight.erase(key);

            auto* renderer = m_ctx.renderer();
            if (!renderer || !decoded->isValid()) {
                m_failed.insert(key);
                return;
            }

            const guik::TextureHandle tex = renderer->createTextureRgba8(
                decoded->width, decoded->height,
                std::span<const uint8_t>(decoded->rgba.data(), decoded->rgba.size()));
            if (tex == 0) {
                m_failed.insert(key);
                return;
            }

            m_gpuCache[key] = Entry{tex, ++m_clock};
            evictIfNeeded();
            if (m_onTileUploaded) m_onTileUploaded();
        });
}

}  // namespace ege
