#include "ThumbnailProvider.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>

#ifdef Q_OS_WIN
#include <windows.h>
// shobjidl.h must follow windows.h.
#include <objbase.h>
#include <shobjidl.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#endif

namespace {

QImage decodeWithQt(const QString& filePath, const QSize& size) {
    QImageReader reader(filePath);
    reader.setAutoTransform(true);  // honour the EXIF orientation tag

    // Scale on the way in rather than loading the full image and shrinking
    // afterwards - the difference is large for a 50 MP raw.
    const QSize source = reader.size();
    if (source.isValid() && !size.isEmpty()) {
        reader.setScaledSize(source.scaled(size, Qt::KeepAspectRatio));
    }
    return reader.read();
}

#ifdef Q_OS_WIN

// RAII for per-thread COM. Thumbnails are produced on pool threads, and the
// shell refuses to work on one that never initialised COM.
class ComScope {
public:
    ComScope() {
        const HRESULT hr =
            CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        // RPC_E_CHANGED_MODE means the thread is already initialised in another
        // mode. That is usable, but it is not ours to tear down.
        m_ownsInitialisation = SUCCEEDED(hr);
        m_usable = SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE;
    }
    ~ComScope() {
        if (m_ownsInitialisation) CoUninitialize();
    }
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;

    bool usable() const { return m_usable; }

private:
    bool m_ownsInitialisation = false;
    bool m_usable = false;
};

// RAII for per-thread Media Foundation startup and teardown.
class MfScope {
public:
    MfScope() {
        m_ok = SUCCEEDED(MFStartup(MF_VERSION));
    }
    ~MfScope() {
        if (m_ok) MFShutdown();
    }
    MfScope(const MfScope&) = delete;
    MfScope& operator=(const MfScope&) = delete;

    bool ok() const { return m_ok; }

private:
    bool m_ok = false;
};

// Extracts a video frame using Windows Media Foundation (IMFSourceReader).
// Built into Windows; handles MP4, MOV, M4V without requiring external codecs.
QImage wmfVideoThumbnail(const QString& filePath, const QSize& targetSize) {
    ComScope com;
    if (!com.usable()) return {};

    MfScope mf;
    if (!mf.ok()) return {};

    const QString native = QDir::toNativeSeparators(filePath);

    IMFAttributes* attrs = nullptr;
    HRESULT hr = MFCreateAttributes(&attrs, 1);
    if (FAILED(hr) || !attrs) return {};
    attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

    IMFSourceReader* reader = nullptr;
    hr = MFCreateSourceReaderFromURL(
        reinterpret_cast<const wchar_t*>(native.utf16()), attrs, &reader);
    attrs->Release();

    if (FAILED(hr) || !reader) return {};

    // Configure output media type to RGB32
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
    hr = reader->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &streamIndex, &flags, &timestamp, &sample);

    QImage resultImage;
    if (SUCCEEDED(hr) && sample) {
        IMFMediaBuffer* buffer = nullptr;
        hr = sample->ConvertToContiguousBuffer(&buffer);
        if (SUCCEEDED(hr) && buffer) {
            BYTE* data = nullptr;
            DWORD maxLen = 0, curLen = 0;
            hr = buffer->Lock(&data, &maxLen, &curLen);
            if (SUCCEEDED(hr) && data && curLen >= width * height * 4) {
                // Media Foundation RGB32 leaves alpha bytes as 0; Format_RGB32 treats
                // them as fully opaque (255) rather than 100% transparent.
                QImage img(data, width, height, width * 4, QImage::Format_RGB32);
                resultImage = img.copy(); // Deep copy before buffer is unlocked
                buffer->Unlock();
            }
            buffer->Release();
        }
        sample->Release();
    }

    reader->Release();

    if (!resultImage.isNull() && !targetSize.isEmpty()) {
        resultImage = resultImage.scaled(targetSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return resultImage;
}

QImage shellThumbnail(const QString& filePath, const QSize& size, bool thumbnailOnly,
                      bool* gotIcon) {
    ComScope com;
    if (!com.usable()) return {};

    const QString native = QDir::toNativeSeparators(filePath);

    IShellItemImageFactory* factory = nullptr;
    HRESULT hr = SHCreateItemFromParsingName(
        reinterpret_cast<const wchar_t*>(native.utf16()), nullptr,
        IID_IShellItemImageFactory, reinterpret_cast<void**>(&factory));
    if (FAILED(hr) || !factory) return {};

    // BIGGERSIZEOK lets the shell hand back a cached thumbnail that is larger
    // than asked for instead of rescaling it; we scale once, below.
    DWORD flags = SIIGBF_BIGGERSIZEOK;
    if (thumbnailOnly) flags |= SIIGBF_THUMBNAILONLY;

    const SIZE requested = {size.width(), size.height()};
    HBITMAP bitmap = nullptr;
    hr = factory->GetImage(requested, static_cast<SIIGBF>(flags), &bitmap);
    factory->Release();

    if (FAILED(hr) || !bitmap) return {};

    QImage image = QImage::fromHBITMAP(bitmap);
    DeleteObject(bitmap);

    if (gotIcon) *gotIcon = !thumbnailOnly;
    return image;
}

#endif  // Q_OS_WIN

}  // namespace

bool ThumbnailProvider::canDecodeDirectly(const QString& filePath) {
    return !QImageReader::imageFormat(filePath).isEmpty();
}

bool ThumbnailProvider::platformThumbnailsAvailable() {
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}

ThumbnailProvider::Result ThumbnailProvider::thumbnailFor(const QString& filePath,
                                                          const QSize& size) {
    Result result;
    if (size.isEmpty() || !QFileInfo::exists(filePath)) return result;

    if (canDecodeDirectly(filePath)) {
        QImage decoded = decodeWithQt(filePath, size);
        if (!decoded.isNull()) {
            result.image = std::move(decoded);
            result.source = Source::Decoded;
            return result;
        }
        // Fall through: a raw file Qt claims to know but cannot actually read is
        // still worth asking the shell about, since the camera vendor's codec
        // may be installed.
    }

#ifdef Q_OS_WIN
    // Ask for a real picture of the content first.
    QImage shell = shellThumbnail(filePath, size, /*thumbnailOnly=*/true, nullptr);
    Source shellSource = Source::Shell;
    if (shell.isNull()) {
        // If the shell thumbnail cache did not have it, try Windows Media Foundation
        // for video containers before falling back to generic icons.
        shell = wmfVideoThumbnail(filePath, size);
        if (!shell.isNull()) {
            shellSource = Source::Decoded;
        } else {
            bool icon = false;
            shell = shellThumbnail(filePath, size, /*thumbnailOnly=*/false, &icon);
            if (icon) shellSource = Source::ShellIcon;
        }
    }

    if (!shell.isNull()) {
        if (shell.size().width() > size.width() || shell.size().height() > size.height()) {
            shell = shell.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        }
        result.image = std::move(shell);
        result.source = shellSource;
    }
#endif

    return result;
}
