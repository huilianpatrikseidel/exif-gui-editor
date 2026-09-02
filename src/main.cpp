#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStyleHints>

#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/ThumbnailImageProvider.h"
#include "ui/UiTheme.h"

#ifdef Q_OS_WIN
#include <dwmapi.h>
#include <QQuickWindow>
#endif


extern const char* APP_BUILD_NUMBER;

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);

    app.setOrganizationName("Huilian Patrik");
    app.setApplicationName("EXIF GUI Editor");
    app.setApplicationVersion(QString("1.0.%1").arg(APP_BUILD_NUMBER));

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

    QQmlApplicationEngine engine;
    engine.addImageProvider("thumbnails", new ThumbnailImageProvider);

    AppController controller;
    UiTheme uiTheme;
    engine.rootContext()->setContextProperty("app", &controller);
    // The design tokens WinUI 3 publishes. Qt's style draws the controls; this
    // is for everything the app paints itself.
    engine.rootContext()->setContextProperty("theme", &uiTheme);

    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.load(QUrl("qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty()) return -1;

#ifdef Q_OS_WIN
    // Qt paints the title bar from the *system* scheme, not from the one this
    // app chose, so a light app on a dark Windows keeps a dark title bar above a
    // light window. DWM is the only way to set it, and Qt does not wrap it.
    //
    // Mica (DWMWA_SYSTEMBACKDROP_TYPE) was tried here too and removed: it needs
    // a transparent window, which leaves this app with no background at all
    // because Qt Quick paints none of its own. See ui-styling.md.
    if (!engine.rootObjects().isEmpty()) {
        if (auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first())) {
            const auto handle = reinterpret_cast<HWND>(window->winId());
            const BOOL darkTitleBar =
                app.styleHints()->colorScheme() == Qt::ColorScheme::Dark ? TRUE : FALSE;
            // DWMWA_USE_IMMERSIVE_DARK_MODE. Cosmetic, so an older Windows that
            // rejects it simply keeps the system's own title bar.
            DwmSetWindowAttribute(handle, 20, &darkTitleBar, sizeof(darkTitleBar));
            // The attribute alone changes nothing on a window that is already
            // showing: the non-client area is only repainted when the frame is
            // invalidated. Measured - without this the title bar stayed light on
            // a dark app.
            SetWindowPos(handle, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        }
    }
#endif

    // Files and folders can be handed over on the command line, which is what
    // makes "Open with" and "Send to" work from Explorer.
    const QStringList paths = app.arguments().mid(1);
    if (!paths.isEmpty()) controller.openPaths(paths);

    return app.exec();
}
