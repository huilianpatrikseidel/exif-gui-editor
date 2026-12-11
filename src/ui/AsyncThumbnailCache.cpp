#include "ui/AsyncThumbnailCache.h"

#include "imaging/ThumbnailProvider.h"

#include <limits>
#include <memory>

namespace ege {

AsyncThumbnailCache::AsyncThumbnailCache(guik::ApplicationContext& ctx)
    : m_ctx(ctx) {}

AsyncThumbnailCache::~AsyncThumbnailCache() {
    clear();
}

void AsyncThumbnailCache::clear() {
    ++m_generation;
    if (auto* renderer = m_ctx.renderer()) {
        for (const auto& [path, entry] : m_cache) {
            if (entry.texture != 0) renderer->destroyTexture(entry.texture);
        }
    }
    m_cache.clear();
    m_inFlight.clear();
    m_failed.clear();
}

void AsyncThumbnailCache::evictIfNeeded() {
    if (m_cache.size() <= kMaxEntries) return;
    auto* renderer = m_ctx.renderer();
    while (m_cache.size() > kMaxEntries) {
        auto oldest = m_cache.end();
        uint64_t minTick = std::numeric_limits<uint64_t>::max();
        for (auto it = m_cache.begin(); it != m_cache.end(); ++it) {
            if (it->second.lastUsed < minTick) {
                minTick = it->second.lastUsed;
                oldest = it;
            }
        }
        if (oldest == m_cache.end()) break;
        if (renderer && oldest->second.texture != 0) {
            renderer->destroyTexture(oldest->second.texture);
        }
        m_cache.erase(oldest);
    }
}

AsyncThumbnailCache::CachedTex AsyncThumbnailCache::lookupOrRequest(
    uint64_t itemId, const std::string& filePath) {
    if (filePath.empty()) return {};

    if (const auto it = m_cache.find(filePath); it != m_cache.end()) {
        it->second.lastUsed = ++m_clock;
        return {it->second.texture, it->second.pixelSize};
    }
    if (m_failed.contains(filePath) || m_inFlight.contains(filePath)) {
        return {};
    }

    m_inFlight.insert(filePath);
    const uint64_t gen = m_generation;
    auto decoded = std::make_shared<ThumbnailProvider::Result>();

    m_ctx.taskPool().submitTask(
        guik::TaskPriority::Normal,
        "DecodeThumbnail",
        [filePath, decoded](const guik::CancellationToken& tok, auto) {
            if (tok.isCancelled()) return;
            *decoded = ThumbnailProvider::thumbnailFor(filePath, kThumbSize, kThumbSize);
        },
        [this, gen, itemId, filePath, decoded]() {
            if (gen != m_generation) return;
            m_inFlight.erase(filePath);

            auto* renderer = m_ctx.renderer();
            if (!renderer || !decoded->ok()) {
                m_failed.insert(filePath);
                return;
            }

            const auto& img = decoded->image;
            const guik::TextureHandle tex = renderer->createTextureRgba8(
                img.width, img.height,
                std::span<const uint8_t>(img.rgba.data(), img.rgba.size()));
            if (tex == 0) {
                m_failed.insert(filePath);
                return;
            }

            const guik::Vec2I pxSize{img.width, img.height};
            m_cache[filePath] = Entry{tex, pxSize, ++m_clock};
            evictIfNeeded();
            onThumbnailReady.emit(itemId, tex, pxSize);
        });

    return {};
}

}  // namespace ege
