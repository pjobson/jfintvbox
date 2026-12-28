#include "appsettings.h"
#include "artprovider.h"
#include "clockformat.h"
#include "gpu.h"
#include "idleinhibitor.h"
#include "inputfilter.h"
#include "itemsmodel.h"
#include "jellyfinclient.h"
#include "playbacksession.h"
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStandardPaths>
#include <clocale>

int main(int argc, char *argv[])
{
    // Desktop settings which mean nothing inside the sandbox but cause warnings.
    qunsetenv("SESSION_MANAGER");
    qunsetenv("GTK_MODULES");
    // The interface draws its own controls. Without this Qt loads GTK for the
    // desktop's widget theme, which then looks for modules of the host system.
    qputenv("QT_QPA_PLATFORMTHEME", "generic");
    // VAAPI decoding on X11 works through EGL; Qt would pick GLX.
    if (!qEnvironmentVariableIsSet("QT_XCB_GL_INTEGRATION"))
        qputenv("QT_XCB_GL_INTEGRATION", "xcb_egl");
    // Go straight to software drawing instead of failing to find a GPU first.
    if (!hasGpu() && !qEnvironmentVariableIsSet("LIBGL_ALWAYS_SOFTWARE"))
        qputenv("LIBGL_ALWAYS_SOFTWARE", "1");
    // mpv draws with OpenGL, so Qt Quick has to as well.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QGuiApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C"); // required by libmpv
    app.setApplicationName("jfintvbox");
    app.setApplicationDisplayName("JFin TV Box");
    app.setApplicationVersion(APP_VERSION);
    app.setDesktopFileName(APP_ID);
    app.setWindowIcon(QIcon::fromTheme(APP_ID));

    QCommandLineParser parser;
    parser.setApplicationDescription("Jellyfin video player for the couch");
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption windowed("windowed", "Start in a window, whatever the settings say.");
    parser.addOption(windowed);
    parser.process(app);

    AppSettings settings;
    JellyfinClient client(&settings);
    PlaybackSession session(&client, &settings);
    IdleInhibitor inhibitor;
    ClockFormat clockFormat;
    InputFilter input;
    app.installEventFilter(&input);
    qmlRegisterType<ItemsModel>("JFinTVBox.Core", 1, 0, "ItemsModel");
    qmlRegisterUncreatableType<JellyfinClient>("JFinTVBox.Core", 1, 0, "JellyfinClient", "Use the client object");

    QQmlApplicationEngine engine;
    engine.addImageProvider("art", new ArtProvider(
        QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/art"));
    engine.rootContext()->setContextProperties({
        {"settings", QVariant::fromValue(&settings)},
        {"client", QVariant::fromValue(&client)},
        {"session", QVariant::fromValue(&session)},
        {"inhibitor", QVariant::fromValue(&inhibitor)},
        {"clockFormat", QVariant::fromValue(&clockFormat)},
        {"input", QVariant::fromValue(&input)},
        {"startWindowed", parser.isSet(windowed)},
    });
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                     Qt::QueuedConnection);
    engine.loadFromModule("JFinTVBox", "Main");
    return app.exec();
}
