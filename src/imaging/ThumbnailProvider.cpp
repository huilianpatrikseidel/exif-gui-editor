#include "imaging/ThumbnailProvider.h"

#include "common/PlatformPaths.h"
#include "common/Subprocess.h"
#include "common/Utf8.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string_view>
#include <unordered_set>
#include <vector>

#if defined(_WIN32)
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <objbase.h>
#  include <shobjidl.h>
#  include <mfapi.h>
#  include <mfidl.h>
#  include <mfreadwrite.h>
#elif defined(__linux__)
#  include <sys/stat.h>
#endif

namespace {

#if defined(_WIN32)

class ComScope {
public:
    ComScope() {
        const HRESULT hr = CoInitializeEx(
            nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        m_ownsInit = SUCCEEDED(hr);
        m_usable = SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE;
    }
    ~ComScope() {
        if (m_ownsInit) CoUninitialize();
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;
    bool usable() const { return m_usable; }

private:
    bool m_ownsInit = false;
    bool m_usable = false;
};

class MfScope {
public:
    MfScope() { m_ok = SUCCEEDED(MFStartup(MF_VERSION)); }
    ~MfScope() { if (m_ok) MFShutdown(); }
    MfScope(const MfScope&) = delete;
    MfScope& operator=(const MfScope&) = delete;
    bool ok() const { return m_ok; }

private:
    bool m_ok = false;
};

ege::ImageBuffer hbitmapToImageBuffer(HBITMAP hbm) {
    if (!hbm) return {};
    BITMAP bm{};
    if (!GetObjectW(hbm, sizeof(BITMAP), &bm) || bm.bmWidth <= 0 || bm.bmHeight <= 0) {
        return {};
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = bm.bmWidth;
    bmi.bmiHeader.biHeight = -bm.bmHeight;  // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    std::vector<uint8_t> bgra(static_cast<size_t>(bm.bmWidth) * static_cast<size_t>(bm.bmHeight) * 4u);
    HDC hdc = GetDC(nullptr);
    const int lines = GetDIBits(hdc, hbm, 0, static_cast<UINT>(bm.bmHeight),
                                bgra.data(), &bmi, DIB_RGB_COLORS);
    ReleaseDC(nullptr, hdc);
    if (lines == 0) return {};

    ege::ImageBuffer img;
    img.width = bm.bmWidth;
    img.height = bm.bmHeight;
    img.rgba.resize(bgra.size());

    bool anyNonZeroAlpha = false;
    for (size_t i = 0; i < bgra.size(); i += 4) {
        if (bgra[i + 3] != 0) { anyNonZeroAlpha = true; break; }
    }

    for (size_t i = 0; i < bgra.size(); i += 4) {
        img.rgba[i + 0] = bgra[i + 2];  // R
        img.rgba[i + 1] = bgra[i + 1];  // G
        img.rgba[i + 2] = bgra[i + 0];  // B
        img.rgba[i + 3] = anyNonZeroAlpha ? bgra[i + 3] : 255;
    }
    return img;
}

ege::ImageBuffer wmfVideoThumbnail(const std::string& filePath, int maxW, int maxH) {
    ComScope com;
    if (!com.usable()) return {};
    MfScope mf;
    if (!mf.ok()) return {};

    const std::wstring wNative = ege::toWide(ege::toNativeSeparators(filePath));

    IMFAttributes* attrs = nullptr;
    HRESULT hr = MFCreateAttributes(&attrs, 1);
    if (FAILED(hr) || !attrs) return {};
    attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

    IMFSourceReader* reader = nullptr;
    hr = MFCreateSourceReaderFromURL(wNative.c_str(), attrs, &reader);
    attrs->Release();
    if (FAILED(hr) || !reader) return {};

    IMFMediaType* mediaType = nullptr;
    hr = MFCreateMediaType(&mediaType);
    if (FAILED(hr) || !mediaType) {
        reader->Release();
        return {};
    }
    mediaType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    mediaType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    hr = reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, mediaType);
    mediaType->Release();
    if (FAILED(hr)) {
        reader->Release();
        return {};
    }

    UINT32 width = 0, height = 0;
    IMFMediaType* currentType = nullptr;
    hr = reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &currentType);
    if (SUCCEEDED(hr) && currentType) {
        MFGetAttributeSize(currentType, MF_MT_FRAME_SIZE, &width, &height);
        currentType->Release();
    }
    if (width == 0 || height == 0) {
        reader->Release();
        return {};
    }

    DWORD streamIndex = 0, flags = 0;
    LONGLONG timestamp = 0;
    IMFSample* sample = nullptr;
    hr = reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0,
                            &streamIndex, &flags, &timestamp, &sample);

    ege::ImageBuffer img;
    if (SUCCEEDED(hr) && sample) {
        IMFMediaBuffer* buffer = nullptr;
        hr = sample->ConvertToContiguousBuffer(&buffer);
        if (SUCCEEDED(hr) && buffer) {
            BYTE* data = nullptr;
            DWORD maxLen = 0, curLen = 0;
            hr = buffer->Lock(&data, &maxLen, &curLen);
            const size_t expected = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
            if (SUCCEEDED(hr) && data && curLen >= expected) {
                img.width = static_cast<int>(width);
                img.height = static_cast<int>(height);
                img.rgba.resize(expected);
                // WMF RGB32 is BGRX with alpha=0; convert to opaque RGBA8.
                for (size_t i = 0; i < expected; i += 4) {
                    img.rgba[i + 0] = data[i + 2];
                    img.rgba[i + 1] = data[i + 1];
                    img.rgba[i + 2] = data[i + 0];
                    img.rgba[i + 3] = 255;
                }
                buffer->Unlock();
            }
            buffer->Release();
        }
        sample->Release();
    }
    reader->Release();

    if (img.isValid() && maxW > 0 && maxH > 0) {
        return img.scaledToFit(maxW, maxH);
    }
    return img;
}

ege::ImageBuffer shellThumbnail(const std::string& filePath, int maxW, int maxH,
                                bool thumbnailOnly, bool* gotIcon) {
    ComScope com;
    if (!com.usable()) return {};

    const std::wstring wNative = ege::toWide(ege::toNativeSeparators(filePath));
    IShellItemImageFactory* factory = nullptr;
    HRESULT hr = SHCreateItemFromParsingName(
        wNative.c_str(), nullptr, IID_IShellItemImageFactory,
        reinterpret_cast<void**>(&factory));
    if (FAILED(hr) || !factory) return {};

    DWORD flags = SIIGBF_BIGGERSIZEOK;
    if (thumbnailOnly) flags |= SIIGBF_THUMBNAILONLY;

    const SIZE requested = {maxW, maxH};
    HBITMAP bitmap = nullptr;
    hr = factory->GetImage(requested, static_cast<SIIGBF>(flags), &bitmap);
    factory->Release();
    if (FAILED(hr) || !bitmap) return {};

    ege::ImageBuffer img = hbitmapToImageBuffer(bitmap);
    DeleteObject(bitmap);
    if (gotIcon) *gotIcon = !thumbnailOnly;
    return img;
}

#elif defined(__linux__)

constexpr int kMaxConcurrentVideoDecodes = 2;
constexpr int kVideoThumbTimeoutMs = 8000;
constexpr size_t kMaxSubprocessThumbBytes = 32u * 1024u * 1024u;
constexpr int kFreeDesktopMaxRequestDim = 512;

class VideoDecodeSlot {
public:
    VideoDecodeSlot() {
        std::unique_lock lock(s_mutex);
        s_cv.wait(lock, []() { return s_active < kMaxConcurrentVideoDecodes; });
        ++s_active;
    }
    ~VideoDecodeSlot() {
        {
            std::lock_guard lock(s_mutex);
            --s_active;
        }
        s_cv.notify_one();
    }
    VideoDecodeSlot(const VideoDecodeSlot&) = delete;
    VideoDecodeSlot& operator=(const VideoDecodeSlot&) = delete;

private:
    static inline std::mutex s_mutex;
    static inline std::condition_variable s_cv;
    static inline int s_active = 0;
};

std::string md5Hex(std::string_view input) {
    static constexpr std::array<uint32_t, 64> kS = {
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21
    };
    static constexpr std::array<uint32_t, 64> kK = {
        0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
        0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
        0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
        0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
        0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
        0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
        0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
        0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
        0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
        0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
        0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
        0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
        0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
        0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
        0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
        0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u
    };

    std::vector<uint8_t> msg(input.begin(), input.end());
    const uint64_t bitLen = static_cast<uint64_t>(msg.size()) * 8ull;
    msg.push_back(0x80u);
    while ((msg.size() % 64u) != 56u) {
        msg.push_back(0x00u);
    }
    for (int i = 0; i < 8; ++i) {
        msg.push_back(static_cast<uint8_t>((bitLen >> (i * 8)) & 0xFFu));
    }

    uint32_t a0 = 0x67452301u;
    uint32_t b0 = 0xefcdab89u;
    uint32_t c0 = 0x98badcfeu;
    uint32_t d0 = 0x10325476u;

    auto rotl = [](uint32_t x, uint32_t n) -> uint32_t {
        return (x << n) | (x >> (32u - n));
    };

    for (size_t offset = 0; offset < msg.size(); offset += 64u) {
        uint32_t M[16];
        for (int j = 0; j < 16; ++j) {
            const size_t idx = offset + static_cast<size_t>(j) * 4u;
            M[j] = static_cast<uint32_t>(msg[idx + 0]) |
                   (static_cast<uint32_t>(msg[idx + 1]) << 8) |
                   (static_cast<uint32_t>(msg[idx + 2]) << 16) |
                   (static_cast<uint32_t>(msg[idx + 3]) << 24);
        }

        uint32_t A = a0, B = b0, C = c0, D = d0;
        for (uint32_t i = 0; i < 64u; ++i) {
            uint32_t F = 0, g = 0;
            if (i < 16u) {
                F = (B & C) | ((~B) & D);
                g = i;
            } else if (i < 32u) {
                F = (D & B) | ((~D) & C);
                g = (5u * i + 1u) % 16u;
            } else if (i < 48u) {
                F = B ^ C ^ D;
                g = (3u * i + 5u) % 16u;
            } else {
                F = C ^ (B | (~D));
                g = (7u * i) % 16u;
            }
            F += A + kK[i] + M[g];
            A = D;
            D = C;
            C = B;
            B += rotl(F, kS[i]);
        }
        a0 += A;
        b0 += B;
        c0 += C;
        d0 += D;
    }

    static constexpr char kHex[] = "0123456789abcdef";
    std::string hex(32, '0');
    const uint32_t words[4] = {a0, b0, c0, d0};
    for (int w = 0; w < 4; ++w) {
        for (int b = 0; b < 4; ++b) {
            const uint8_t byte = static_cast<uint8_t>((words[w] >> (b * 8)) & 0xFFu);
            const size_t pos = static_cast<size_t>(w * 8 + b * 2);
            hex[pos + 0] = kHex[(byte >> 4) & 0x0Fu];
            hex[pos + 1] = kHex[byte & 0x0Fu];
        }
    }
    return hex;
}

std::string pathToFileUri(std::string_view absPath) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::string uri = "file://";
    uri.reserve(7 + absPath.size() + 16);
    for (unsigned char c : absPath) {
        const bool unreserved =
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '.' ||
            c == '_' || c == '~' || c == '/';
        if (unreserved) {
            uri.push_back(static_cast<char>(c));
        } else {
            uri.push_back('%');
            uri.push_back(kHex[(c >> 4) & 0x0Fu]);
            uri.push_back(kHex[c & 0x0Fu]);
        }
    }
    return uri;
}

std::string freeDesktopCacheDir() {
    if (const char* xdg = std::getenv("XDG_CACHE_HOME"); xdg && *xdg) {
        return ege::joinPath(ege::cleanPath(xdg), "thumbnails");
    }
    if (const char* home = std::getenv("HOME"); home && *home) {
        return ege::joinPath(ege::cleanPath(home), ".cache/thumbnails");
    }
    return {};
}

uint32_t readBE32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

/// Reads Thumb::MTime from PNG tEXt header chunks (returns true if tag was found).
bool readPngThumbMtime(const std::string& pngPath, int64_t* outMtime) {
    std::ifstream in(ege::pathFromUtf8(pngPath), std::ios::binary);
    if (!in.is_open()) return false;

    uint8_t sig[8] = {};
    if (!in.read(reinterpret_cast<char*>(sig), 8)) return false;
    static constexpr uint8_t kPngSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (std::memcmp(sig, kPngSig, 8) != 0) return false;

    for (int chunkCount = 0; chunkCount < 64; ++chunkCount) {
        uint8_t hdr[8] = {};
        if (!in.read(reinterpret_cast<char*>(hdr), 8)) break;
        const uint32_t len = readBE32(hdr);
        const char* type = reinterpret_cast<const char*>(hdr + 4);

        if (std::memcmp(type, "IDAT", 4) == 0 || std::memcmp(type, "IEND", 4) == 0) {
            break;
        }
        if (std::memcmp(type, "tEXt", 4) == 0 && len > 13 && len < 4096) {
            std::string data(len, '\0');
            if (!in.read(data.data(), static_cast<std::streamsize>(len))) break;
            in.seekg(4, std::ios::cur);  // skip CRC
            const size_t nul = data.find('\0');
            if (nul != std::string::npos && data.substr(0, nul) == "Thumb::MTime") {
                bool ok = false;
                const int64_t val = ege::parseInt64(data.substr(nul + 1), &ok);
                if (ok) {
                    *outMtime = val;
                    return true;
                }
            }
            continue;
        }
        if (len > 16u * 1024u * 1024u) break;
        in.seekg(static_cast<std::streamoff>(len) + 4, std::ios::cur);
    }
    return false;
}

ege::ImageBuffer readFreeDesktopThumbnail(const std::string& filePath, int maxW, int maxH) {
    if (maxW > kFreeDesktopMaxRequestDim || maxH > kFreeDesktopMaxRequestDim) return {};
    const std::string cacheRoot = freeDesktopCacheDir();
    if (cacheRoot.empty()) return {};

    struct stat srcSt{};
    if (::stat(filePath.c_str(), &srcSt) != 0) return {};
    const int64_t srcMtime = static_cast<int64_t>(srcSt.st_mtime);

    const std::string absPath = ege::absolutePath(filePath);
    std::vector<std::string> uris;
    uris.push_back(pathToFileUri(absPath));
    std::error_code ec;
    const auto canon = std::filesystem::weakly_canonical(ege::pathFromUtf8(absPath), ec);
    if (!ec) {
        const std::string canonStr = ege::pathToUtf8(canon, false);
        if (!canonStr.empty() && canonStr != absPath) {
            uris.push_back(pathToFileUri(canonStr));
        }
    }

    for (const std::string& uri : uris) {
        const std::string hash = md5Hex(uri);
        for (const char* tier : {"large", "normal"}) {
            const std::string candidate = ege::joinPath(ege::joinPath(cacheRoot, tier), hash + ".png");
            struct stat cacheSt{};
            if (::stat(candidate.c_str(), &cacheSt) != 0) continue;

            int64_t thumbMtime = 0;
            if (readPngThumbMtime(candidate, &thumbMtime)) {
                if (thumbMtime != srcMtime) continue;
            } else if (static_cast<int64_t>(cacheSt.st_mtime) < srcMtime) {
                continue;
            }

            ege::ImageBuffer img = ege::ImageBuffer::decodeFromFile(candidate, false);
            if (img.isValid()) {
                return img.scaledToFit(maxW, maxH);
            }
        }
    }
    return {};
}

bool isVideoExtension(const std::string& filePath) {
    static const std::unordered_set<std::string> kVideos = {
        "mp4", "mov", "m4v", "3gp", "3g2", "qt",
        "mkv", "webm", "avi", "wmv", "asf", "flv",
        "mts", "m2ts", "mpg", "mpeg", "vob", "rm", "ogv", "divx"
    };
    return kVideos.contains(ege::extensionLowerOf(filePath));
}

std::string runCaptureStdout(const std::string& exe,
                             const std::vector<std::string>& args,
                             int timeoutMs) {
    ege::Subprocess proc;
    if (!proc.start(exe, args)) return {};
    proc.closeStdin();

    std::string out, err;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (proc.isRunning()) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline || out.size() > kMaxSubprocessThumbBytes) {
            proc.kill();
            proc.waitForFinished(500);
            return {};
        }
        const int rem = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count());
        proc.waitForActivity(std::min(rem, 50), out, err);
    }
    proc.readAvailable(out, err);

    if (!proc.exitedNormally() || proc.exitCode() != 0 ||
        out.empty() || out.size() > kMaxSubprocessThumbBytes) {
        return {};
    }
    return out;
}

ege::ImageBuffer decodePngScaled(const std::string& bytes, int maxW, int maxH) {
    if (bytes.empty()) return {};
    ege::ImageBuffer img = ege::ImageBuffer::decodeFromMemory(
        reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), false);
    if (!img.isValid()) return {};
    return img.scaledToFit(maxW, maxH);
}

ege::ImageBuffer extractVideoFrameLinux(const std::string& filePath, int maxW, int maxH) {
    const std::string ffmpegThumb = ege::findExecutableInPath("ffmpegthumbnailer");
    const std::string ffmpeg = ege::findExecutableInPath("ffmpeg");
    const std::string gstLaunch = ege::findExecutableInPath("gst-launch-1.0");
    if (ffmpegThumb.empty() && ffmpeg.empty() && gstLaunch.empty()) return {};

    VideoDecodeSlot slot;
    const int targetDim = std::max(maxW, maxH);

    if (!ffmpegThumb.empty()) {
        const std::string bytes = runCaptureStdout(
            ffmpegThumb,
            {"-i", filePath, "-o", "-", "-c", "png", "-s", std::to_string(targetDim), "-t", "10%"},
            kVideoThumbTimeoutMs);
        if (auto img = decodePngScaled(bytes, maxW, maxH); img.isValid()) {
            return img;
        }
    }

    if (!ffmpeg.empty()) {
        const std::string scaleFilter =
            "scale='min(" + std::to_string(maxW) + ",iw)':'min(" +
            std::to_string(maxH) + ",ih)':force_original_aspect_ratio=decrease";
        std::string bytes = runCaptureStdout(
            ffmpeg,
            {"-v", "error", "-nostdin", "-ss", "00:00:01", "-i", filePath,
             "-frames:v", "1", "-vf", scaleFilter, "-f", "image2pipe", "-vcodec", "png", "-"},
            kVideoThumbTimeoutMs);
        if (auto img = decodePngScaled(bytes, maxW, maxH); img.isValid()) {
            return img;
        }
        // Fallback for clips shorter than 1s
        bytes = runCaptureStdout(
            ffmpeg,
            {"-v", "error", "-nostdin", "-i", filePath,
             "-frames:v", "1", "-vf", scaleFilter, "-f", "image2pipe", "-vcodec", "png", "-"},
            kVideoThumbTimeoutMs);
        if (auto img = decodePngScaled(bytes, maxW, maxH); img.isValid()) {
            return img;
        }
    }

    if (!gstLaunch.empty()) {
        const std::string uri = pathToFileUri(ege::absolutePath(filePath));
        const std::string bytes = runCaptureStdout(
            gstLaunch,
            {"-q", "playbin",
             "uri=" + uri,
             "flags=0x00000001",
             "audio-sink=fakesink",
             "text-sink=fakesink",
             "video-sink=videoflip method=automatic ! videoconvert ! video/x-raw ! pngenc snapshot=true compression-level=1 ! fdsink fd=1"},
            kVideoThumbTimeoutMs);
        if (auto img = decodePngScaled(bytes, maxW, maxH); img.isValid()) {
            return img;
        }
    }

    return {};
}

#endif  // _WIN32 / __linux__

}  // namespace

bool ThumbnailProvider::canDecodeDirectly(const std::string& filePath) {
    static const std::unordered_set<std::string> kDirect = {
        "jpg", "jpeg", "jpe", "png", "bmp", "gif", "tga", "psd", "pnm", "ppm", "pgm"
    };
    return kDirect.contains(ege::extensionLowerOf(filePath));
}

bool ThumbnailProvider::platformThumbnailsAvailable() {
#if defined(_WIN32) || defined(__APPLE__)
    return true;
#elif defined(__linux__)
    return !ege::findExecutableInPath("ffmpegthumbnailer").empty() ||
           !ege::findExecutableInPath("ffmpeg").empty() ||
           !ege::findExecutableInPath("gst-launch-1.0").empty();
#else
    return false;
#endif
}

ThumbnailProvider::Result ThumbnailProvider::thumbnailFor(const std::string& filePath,
                                                          int maxWidth, int maxHeight) {
    Result result;
    if (maxWidth <= 0 || maxHeight <= 0 || !ege::fileExists(filePath)) return result;

    if (canDecodeDirectly(filePath)) {
        ege::ImageBuffer decoded = ege::ImageBuffer::decodeFromFile(filePath, true);
        if (decoded.isValid()) {
            result.image = decoded.scaledToFit(maxWidth, maxHeight);
            result.source = Source::Decoded;
            return result;
        }
    }

#if defined(_WIN32)
    ege::ImageBuffer shell = shellThumbnail(filePath, maxWidth, maxHeight, true, nullptr);
    Source shellSource = Source::Shell;
    if (shell.empty()) {
        shell = wmfVideoThumbnail(filePath, maxWidth, maxHeight);
        if (shell.isValid()) {
            shellSource = Source::Decoded;
        } else {
            bool icon = false;
            shell = shellThumbnail(filePath, maxWidth, maxHeight, false, &icon);
            if (icon) shellSource = Source::ShellIcon;
        }
    }

    if (shell.isValid()) {
        if (shell.width > maxWidth || shell.height > maxHeight) {
            shell = shell.scaledToFit(maxWidth, maxHeight);
        }
        result.image = std::move(shell);
        result.source = shellSource;
    }
#elif defined(__linux__)
    ege::ImageBuffer cached = readFreeDesktopThumbnail(filePath, maxWidth, maxHeight);
    if (cached.isValid()) {
        result.image = std::move(cached);
        result.source = Source::Shell;
        return result;
    }
    if (isVideoExtension(filePath)) {
        ege::ImageBuffer frame = extractVideoFrameLinux(filePath, maxWidth, maxHeight);
        if (frame.isValid()) {
            result.image = std::move(frame);
            result.source = Source::Decoded;
        }
    }
#endif

    return result;
}
