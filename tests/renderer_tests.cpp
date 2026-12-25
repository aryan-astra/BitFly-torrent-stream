#include "../src/app/InteractionSound.h"
#include "../src/app/Renderer.h"
#include <QTest>
#include <algorithm>

using namespace bitfly;

class RendererTests : public QObject {
    Q_OBJECT
  private slots:
    void bundledSoundsRenderAndDrain() {
        for (const auto* name :
             {"press", "select", "back", "confirm", "error", "light", "dark", "tick"}) {
            sound::Queue queue;
            sound::Mixer mixer;
            sound::Samples pcm;
            QVERIFY2(queue.push({sound::namedCue(QString::fromLatin1(name))}), name);
            int peak = 0, blocks = 0;
            while (mixer.render(queue.take(), pcm)) {
                for (auto value : pcm)
                    peak = std::max(peak, std::abs(int(value)));
                QVERIFY2(++blocks <= 100, name);
            }
            QVERIFY2(peak > 100 && peak < 31000, name);
        }
    }
    void repeatsStayBoundedAndDoNotSuppressResults() {
        using namespace std::chrono_literals;
        using sound::Cue;
        sound::Queue queue;
        const auto now = sound::Queue::Clock::time_point{};
        QVERIFY(!queue.push({sound::namedCue(u"unknown")}, now));
        QVERIFY(queue.push({Cue::Press}, now));
        for (int i = 0; i < 1000; ++i)
            QVERIFY(!queue.push({Cue::Tick}, now + 20ms));
        QVERIFY(queue.push({Cue::Error}, now + 20ms));
        const auto requests = queue.take();
        QCOMPARE(requests[sound::Control].cue, Cue::Press);
        QCOMPARE(requests[sound::Notice].cue, Cue::Error);
        QVERIFY(queue.empty());
        QVERIFY(!queue.push({Cue::Tick}, now + 39ms));
        QVERIFY(queue.push({Cue::Tick}, now + 40ms));
    }
    void interruptionReleasesOnlyTheTheme() {
        using sound::Cue;
        sound::Mixer mixed, control;
        sound::Queue queue;
        sound::Samples pcm, reference;
        QVERIFY(queue.push({Cue::Dark}));
        QVERIFY(mixed.render(queue.take(), pcm));
        QVERIFY(queue.push({Cue::StopReveal}));
        QVERIFY(queue.push({Cue::Tick, -0.18f}));
        QVERIFY(mixed.render(queue.take(), pcm));
        QVERIFY(mixed.render({}, pcm));
        sound::Queue tick;
        QVERIFY(tick.push({Cue::Tick, -0.18f}));
        QVERIFY(control.render(tick.take(), reference));
        QVERIFY(control.render({}, reference));
        QVERIFY(pcm == reference);
    }
    void shortenedRevealsFadeAndStopOnTime() {
        sound::Queue queue;
        sound::Mixer mixer;
        sound::Samples pcm;
        QVERIFY(queue.push({sound::Cue::Light, 0, 30}));
        for (int i = 0; i < 3; ++i)
            QVERIFY(mixer.render(queue.take(), pcm));
        QCOMPARE(pcm.back(), 0);
        QVERIFY(!mixer.render({}, pcm));
    }
    void rapidOverlappingSoundsKeepHeadroom() {
        using namespace std::chrono_literals;
        using sound::Cue;
        sound::Queue queue;
        sound::Mixer mixer;
        sound::Samples pcm;
        const auto start = sound::Queue::Clock::time_point{};
        int peak = 0;
        for (int i = 0; i < 100; ++i) {
            const auto now = start + i * 10ms;
            if (i % 4 == 0)
                QVERIFY(queue.push({Cue::Tick, i % 8 ? -0.18f : 0.18f}, now));
            if (i % 12 == 0)
                QVERIFY(queue.push({i % 24 ? Cue::Confirm : Cue::Error}, now));
            if (i % 25 == 0)
                QVERIFY(queue.push({i % 50 ? Cue::Light : Cue::Dark}, now));
            QVERIFY(mixer.render(queue.take(), pcm));
            for (auto value : pcm)
                peak = std::max(peak, std::abs(int(value)));
        }
        QVERIFY(peak > 100 && peak < 31000);
    }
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
