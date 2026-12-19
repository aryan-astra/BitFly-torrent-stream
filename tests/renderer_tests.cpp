#include "../src/app/Renderer.h"
#include <QTest>

using namespace bitfly;

class RendererTests : public QObject {
    Q_OBJECT
  private slots:
    void rendererOptionsPreserveInput() {
        const QString magnet = "magnet:?xt=urn:btih:0123456789012345678901234567890123456789";
        QStringList args{"BitFly.exe", magnet};
        QCOMPARE(takeRendererOption(args).value(), "auto");
        args.append({"--renderer", "software"});
        QCOMPARE(takeRendererOption(args).value(), "software");
        QCOMPARE(args, QStringList({"BitFly.exe", magnet}));
        args = {"BitFly.exe", "--renderer", "d3d11", "--startup-probe", "frame.json"};
        QCOMPARE(takeRendererOption(args).value(), "d3d11");
        QCOMPARE(args, QStringList({"BitFly.exe", "--startup-probe", "frame.json"}));
    }
    void invalidOptions() {
        QStringList args{"BitFly.exe", "--renderer"};
        QVERIFY(!takeRendererOption(args));
        args.append("bogus");
        QVERIFY(!takeRendererOption(args));
        args = {"BitFly.exe", "--renderer", "d3d11", "--renderer", "auto"};
        QVERIFY(!takeRendererOption(args));
    }
    void avoidDriverInitialization() {
        int attempts = 0;
        const auto createDevice = [&] {
            ++attempts;
            return true;
        };
        QVERIFY(!chooseRenderer("software", {true, false, 8192, 4096}, createDevice).accelerated);
        QVERIFY(!chooseRenderer("d3d11", {false, false, 8192, 4096}, createDevice).accelerated);
        QVERIFY(!chooseRenderer("auto", {true, true, 8192, 4096}, createDevice).accelerated);
        QVERIFY(!chooseRenderer("auto", {true, false, 4096, 2048}, createDevice).accelerated);
        QVERIFY(!chooseRenderer("auto", {true, false, 8192, 767}, createDevice).accelerated);
        QVERIFY(!chooseRenderer("auto", {true, false, 0, 0}, createDevice).accelerated);
        QCOMPARE(attempts, 0);
    }
    void requireWorkingHardware() {
        const RendererEnvironment desktop{true, false, 8192, 768};
        const RendererEnvironment lowMemory{true, false, 4096, 512};
        const auto available = [] { return true; };
        const auto unavailable = [] { return false; };
        QVERIFY(chooseRenderer("auto", desktop, available).accelerated);
        QVERIFY(chooseRenderer("d3d11", lowMemory, available).accelerated);
        const auto failed = chooseRenderer("auto", desktop, unavailable);
        QVERIFY(!failed.accelerated);
        QCOMPARE(failed.reason, "d3d11-unavailable");
        QVERIFY(!chooseRenderer("d3d11", desktop, unavailable).accelerated);
    }
};
QTEST_GUILESS_MAIN(RendererTests)
#include "renderer_tests.moc"
