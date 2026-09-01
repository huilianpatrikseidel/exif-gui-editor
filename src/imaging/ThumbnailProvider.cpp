#include "ThumbnailProvider.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>

#ifdef Q_OS_WIN
#include <windows.h>
// shobjidl.h must follow windows.h.
#include <objbase.h>
#include <shobjidl.h>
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
    // Ask for a real picture of the content first. Only if there is none do we
    // accept a generic per-type icon, and the caller is told which it got so the
    // grid can render them differently.
    QImage shell = shellThumbnail(filePath, size, /*thumbnailOnly=*/true, nullptr);
    Source shellSource = Source::Shell;
    if (shell.isNull()) {
        bool icon = false;
        shell = shellThumbnail(filePath, size, /*thumbnailOnly=*/false, &icon);
        if (icon) shellSource = Source::ShellIcon;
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
