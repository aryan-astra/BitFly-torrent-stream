#include "app/ApplicationController.h"
#include "app/GraphicsDevice.h"
#include "app/ReleaseHistory.h"
#include "app/ThemeChime.h"
#include "app/UpdateService.h"
#include "app/WindowCaption.h"
#include <QCursor>
#include <QDir>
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
#include <QScreen>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <optional>

namespace {
constexpr int retryWithSoftware = 3;

void placeWindow(QQuickWindow* window) {
    auto* screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
        screen = window->screen();
    if (!screen)
        return;

    const auto available = screen->availableGeometry();
    const QSize limit(available.width() * 84 / 100, available.height() * 86 / 100);
    window->setScreen(screen);
    window->resize(QSize(1060, 700).boundedTo(limit).expandedTo(window->minimumSize()));
    // Get native borders while hidden so the visible frame is centered on first show.
    window->create();
    auto frame = window->frameGeometry();
    frame.moveCenter(available.center());
    window->setFramePosition(
        {qMax(frame.left(), available.left()), qMax(frame.top(), available.top())});
}

int runInterface(QGuiApplication& application, const QStringList& args, const QString& option,
                 const QElapsedTimer& startup) {
    const auto renderer = bitfly::initializeGraphics(option);
    const int diagnostic = args.indexOf("--diagnostic-data-dir");
    const int probe = args.indexOf("--startup-probe");
    const int quit = args.indexOf("--quit-after");
    const int shot = args.indexOf("--screenshot");
    std::optional<QTemporaryDir> temporaryProfile;
    QString diagnosticDirectory;
    if (diagnostic >= 0) {
        diagnosticDirectory = args.value(diagnostic + 1);
        if (diagnosticDirectory.isEmpty() || diagnosticDirectory.startsWith("--") ||
            !QDir().mkpath(diagnosticDirectory)) {
            qWarning("Expected a usable --diagnostic-data-dir path");
            return 2;
        }
    } else if (probe >= 0 || shot >= 0 || quit >= 0) {
        // A standalone probe must never load or overwrite the user's sessions or UI settings.
        temporaryProfile.emplace();
        if (!temporaryProfile->isValid())
            return 2;
        diagnosticDirectory = temporaryProfile->path();
    }
    bitfly::ApplicationController controller(nullptr, diagnosticDirectory);
    const QDir profile(diagnosticDirectory.isEmpty()
                           ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                           : diagnosticDirectory);
    bitfly::ThemeChime themeChime;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("app", &controller);
    engine.rootContext()->setContextProperty("releaseHistory", bitfly::releaseHistory());
    engine.rootContext()->setContextProperty(
        "preferencesLocation", QUrl::fromLocalFile(profile.absoluteFilePath("ui.ini")));
    engine.rootContext()->setContextProperty("reducedEffects", !renderer.accelerated);
    engine.rootContext()->setContextProperty("themeChime", &themeChime);
    // Install graphics checks before Qt can expose the first frame.
    QVariantMap initial{{"visible", false}};
    if (args.contains("--library"))
        initial.insert("page", QStringLiteral("Library"));
    engine.setInitialProperties(initial);
    engine.loadFromModule("BitFly", "Main");
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
    if (!window)
        return 1;
    window->installEventFilter(&themeChime);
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
        if (workerReady && frameReady && args.size() == 2 && !args[1].startsWith("--")) {
            window->setProperty("page", QStringLiteral("Library"));
            controller.openInput(args[1]);
        }
    };
    QObject::connect(
        &controller, &bitfly::ApplicationController::workerReady, window,
        [&] {
            workerReady = true;
            openInput();
        },
        Qt::SingleShotConnection);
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
    if (quit >= 0 && quit + 1 < args.size())
        QTimer::singleShot(qBound(100, args[quit + 1].toInt(), 60000), &application,
                           &QCoreApplication::quit);
    if (shot >= 0 && shot + 1 < args.size()) {
        QTimer::singleShot(1800, window, [&] {
            const bool saved = window->grabWindow().save(args[shot + 1]);
            application.exit(saved ? 0 : 2);
        });
    }
    placeWindow(window);
#ifdef Q_OS_WIN
    bitfly::WindowCaption caption(window);
#endif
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
