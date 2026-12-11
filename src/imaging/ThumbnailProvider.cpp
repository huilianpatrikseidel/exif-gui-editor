#include "imaging/ThumbnailProvider.h"

#include "common/Utf8.h"

#include <algorithm>
#include <unordered_set>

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

#endif  // _WIN32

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
#endif

    return result;
}
