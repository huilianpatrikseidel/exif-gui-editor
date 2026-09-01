#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStyleHints>

#include "core/AppSettings.h"
#include "ui/AppController.h"
#include "ui/ThumbnailImageProvider.h"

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

    if (AppSettings::instance().theme() == "dark") {
        app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
    }

    QQmlApplicationEngine engine;
    engine.addImageProvider("thumbnails", new ThumbnailImageProvider);

    AppController controller;
    engine.rootContext()->setContextProperty("app", &controller);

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
