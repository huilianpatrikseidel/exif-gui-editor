#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTranslator>
#include <QLocale>

#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/ThumbnailImageProvider.h"
#include "ui/UiTheme.h"

#ifdef EGE_HAS_QWINDOWKIT
#include <QWKQuick/qwkquickglobal.h>
#endif

extern const char* APP_BUILD_NUMBER;

int main(int argc, char* argv[]) {
#if defined(Q_OS_WIN) && defined(EGE_HAS_QWINDOWKIT)
    // Both of these have to be in place before the first window exists, and the
    // Mica backdrop does not appear without either.
    //
    // The redirection surface is the one that cost the most to find. With it,
    // Qt presents through an HWND swap chain, where DXGI discards per-pixel
    // alpha - so a transparent window composites as opaque and no backdrop can
    // reach the screen. Qt's own answer to translucency is a *layered* window,
    // which DWM excludes from system backdrops, so that road is closed too.
    // Disabling the redirection surface is what lets the client area be
    // genuinely transparent while the window stays an ordinary one.
    qputenv("QT_QPA_DISABLE_REDIRECTION_SURFACE", "1");
    QQuickWindow::setDefaultAlphaBuffer(true);
#endif

    QGuiApplication app(argc, argv);

    // Embed and activate Google Noto Sans cross-platform typography
    QFontDatabase::addApplicationFont(":/fonts/NotoSans-Regular.ttf");
    QFontDatabase::addApplicationFont(":/fonts/NotoSans-SemiBold.ttf");
    QFontDatabase::addApplicationFont(":/fonts/NotoSans-Bold.ttf");

    QFont appFont("Noto Sans");
    appFont.setStyleHint(QFont::SansSerif);
    app.setFont(appFont);

    app.setOrganizationName("HPS Softwares");
    app.setApplicationName("EXIF GUI Editor");
    app.setApplicationVersion(QString("1.0.%1").arg(APP_BUILD_NUMBER));

    QTranslator translator;
    QString lang = AppSettings::instance().language();
    if (lang.isEmpty() || lang == "system") {
        const QString sysName = QLocale::system().name();
        if (sysName.startsWith("pt", Qt::CaseInsensitive)) {
            lang = "pt_BR";
        } else {
            lang = "en";
        }
    }
    if (lang == "pt_BR" || lang == "pt") {
        if (translator.load(":/i18n/exifguieditor_pt_BR.qm")) {
            app.installTranslator(&translator);
        }
    }

    // FluentWinUI3 is a Qt Quick Controls style, not a native one: it looks the
    // same on every platform rather than adapting to each. That uniformity is
    // the reason the UI moved from widgets to QML - see
    // docs/02-architecture/ui-styling.md.
    QQuickStyle::setStyle("FluentWinUI3");

    // Both schemes are applied explicitly. Setting only Dark left "light"
    // meaning "whatever Windows is doing", so choosing it on a dark system
    // changed nothing at all.
    const QString theme = AppSettings::instance().theme();
    if (theme == "dark") {
        app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    } else if (theme == "light") {
        app.styleHints()->setColorScheme(Qt::ColorScheme::Light);
    }

    // Declared before the engine so they outlive it. Destruction runs in
    // reverse, and an engine torn down after its context objects re-evaluates
    // every binding against a dangling pointer on the way out - a screenful of
    // "Cannot read property of null" as the window closes.
    AppController controller;
    UiTheme uiTheme;

    QQmlApplicationEngine engine;
    engine.addImageProvider("thumbnails", new ThumbnailImageProvider);

#ifdef EGE_HAS_QWINDOWKIT
    // Registers the WindowAgent behind `import QWindowKit 1.0`. A plain C++
    // call rather than a QML plugin, which is why the static build needs no
    // qmldir and deploys no extra library.
    QWK::registerTypes(&engine);
#endif

    engine.rootContext()->setContextProperty("app", &controller);
    // The design tokens WinUI 3 publishes. Qt's style draws the controls; this
    // is for everything the app paints itself.
    engine.rootContext()->setContextProperty("theme", &uiTheme);
    // Main.qml decides its own shape from this: with QWindowKit it takes over
    // the frame and asks for Mica, without it stays an ordinary framed window.
    engine.rootContext()->setContextProperty("hasWindowKit",
#ifdef EGE_HAS_QWINDOWKIT
                                             true
#else
                                             false
#endif
    );

    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty()) return -1;

    // Files and folders can be handed over on the command line, which is what
    // makes "Open with" and "Send to" work from Explorer.
    const QStringList paths = app.arguments().mid(1);
    if (!paths.isEmpty()) controller.openPaths(paths);

    return app.exec();
}
