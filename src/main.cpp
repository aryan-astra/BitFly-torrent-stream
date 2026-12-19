#include "app/ApplicationController.h"
#include "app/GraphicsDevice.h"
#include "app/ThemeChime.h"
#include "app/UpdateService.h"
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

namespace {
constexpr int retryWithSoftware = 3;

int runInterface(QGuiApplication& application, const QStringList& args, const QString& option,
                 const QElapsedTimer& startup) {
    const auto renderer = bitfly::initializeGraphics(option);
    const int diagnostic = args.indexOf("--diagnostic-data-dir");
    const QString diagnosticDirectory =
        diagnostic >= 0 && diagnostic + 1 < args.size() ? args[diagnostic + 1] : QString();
    bitfly::ApplicationController controller(nullptr, diagnosticDirectory);
    bitfly::ThemeChime themeChime;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("app", &controller);
    engine.rootContext()->setContextProperty("reducedEffects", !renderer.accelerated);
    engine.rootContext()->setContextProperty("themeChime", &themeChime);
    // Install graphics checks before Qt can expose the first frame.
    engine.setInitialProperties({{"visible", false}});
    engine.loadFromModule("BitFly", "Main");
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
    if (!window)
        return 1;
    bool graphicsFailed = false;
    const auto failGraphics = [&] {
        graphicsFailed = true;
        QCoreApplication::exit(renderer.accelerated ? retryWithSoftware : 1);
    };
    if (renderer.accelerated) {
        QObject::connect(
            window, &QQuickWindow::sceneGraphInitialized, window,
            [window, failGraphics] {
                if (!bitfly::usingHardwareAdapter(window))
                    QMetaObject::invokeMethod(window, failGraphics, Qt::QueuedConnection);
            },
            Qt::DirectConnection);
    }
    QObject::connect(
        window, &QQuickWindow::sceneGraphError, window,
        [failGraphics](QQuickWindow::SceneGraphError, const QString& message) {
            qWarning() << "Could not initialize Qt Quick:" << message;
            failGraphics();
        },
        Qt::QueuedConnection);

    // Wait for both signals so a software retry never dispatches an input twice.
    bool workerReady = false, frameReady = false;
    const auto openInput = [&] {
        if (workerReady && frameReady && args.size() == 2 && !args[1].startsWith("--"))
            controller.openInput(args[1]);
    };
    QObject::connect(
        &controller, &bitfly::ApplicationController::workerReady, window,
        [&] {
            workerReady = true;
            openInput();
        },
        Qt::SingleShotConnection);
    const int probe = args.indexOf("--startup-probe");
    QObject::connect(
        window, &QQuickWindow::frameSwapped, window,
        [&] {
            if (graphicsFailed)
                return;
            frameReady = true;
            openInput();
            if (probe >= 0 && probe + 1 < args.size()) {
                const auto api = window->rendererInterface()->graphicsApi();
                const QJsonObject result{
                    {"firstFrameMs", startup.elapsed()},
                    {"renderer", api == QSGRendererInterface::Direct3D11 ? "d3d11" : "software"},
                    {"rendererReason", renderer.reason},
                    {"reducedEffects", !renderer.accelerated}};
                QFile output(args[probe + 1]);
                if (output.open(QIODevice::WriteOnly))
                    output.write(QJsonDocument(result).toJson());
            }
        },
        Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    const int quit = args.indexOf("--quit-after");
    if (quit >= 0 && quit + 1 < args.size())
        QTimer::singleShot(qBound(100, args[quit + 1].toInt(), 60000), &application,
                           &QCoreApplication::quit);
    const int shot = args.indexOf("--screenshot");
    if (shot >= 0 && shot + 1 < args.size()) {
        QTimer::singleShot(1800, window, [&] {
            const bool saved = window->grabWindow().save(args[shot + 1]);
            application.exit(saved ? 0 : 2);
        });
    }
    window->show();
    return application.exec();
}
} // namespace

int main(int argc, char** argv) {
    bitfly::UpdateService::initialize();
    QElapsedTimer startup;
    startup.start();
    QGuiApplication application(argc, argv);
    QQuickStyle::setStyle("Basic");
    application.setOrganizationName("BitFly");
    application.setApplicationName("BitFly");
    application.setApplicationVersion(BITFLY_VERSION);
    application.setWindowIcon(QIcon(":/branding/BitFly.ico"));
    application.setFont(QFont("Segoe UI", 10));
    auto args = application.arguments();
    const auto option = bitfly::takeRendererOption(args);
    if (!option) {
        qWarning("Expected --renderer auto|d3d11|software");
        return 2;
    }
    const int result = runInterface(application, args, *option, startup);
    if (result != retryWithSoftware)
        return result;
    // Quick cannot change backends after creating a window. Retry once in a fresh
    // process after releasing the controller, its database and the failed window.
    args.append({"--renderer", "software"});
    // Bounded diagnostics must wait for the retry's actual frame and exit code.
    if (args.contains("--quit-after") || args.contains("--screenshot"))
        return QProcess::execute(application.applicationFilePath(), args.mid(1));
    return QProcess::startDetached(application.applicationFilePath(), args.mid(1)) ? 0 : 1;
}
