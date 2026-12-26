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
            int peak = 0, blocks = 0, previous = 0;
            double energy = 0, differenceEnergy = 0;
            while (mixer.render(queue.take(), pcm)) {
                for (int i = 0; i < sound::block; ++i) {
                    const int value = pcm[2 * i];
                    peak = std::max(peak, std::abs(int(value)));
                    energy += double(value) * value;
                    differenceEnergy += double(value - previous) * (value - previous);
                    previous = value;
                }
                QVERIFY2(++blocks <= 100, name);
            }
            QVERIFY2(peak > 1000 && peak < 4200, name);
            // A large derivative relative to the signal indicates clicks or
            // sustained high frequencies, even on a quiet normalized clip.
            QVERIFY2(differenceEnergy < 0.035 * energy, name);
            QCOMPARE(previous, 0);
            QVERIFY(std::all_of(pcm.begin(), pcm.end(), [](auto value) { return value == 0; }));
        }
    }
    void rapidStepsKeepTheirAttacksAndDirection() {
        using sound::Cue;
        sound::Queue queue;
        sound::Mixer mixer;
        sound::Samples pcm;
        for (int i = 0; i < 16; ++i) {
            const bool right = i % 2 == 0;
            QVERIFY(queue.push({Cue::Tick, right ? 0.18f : -0.18f}));
            QVERIFY(mixer.render(queue.take(), pcm));
            // Each new step must have an audible onset in its first block.
            int leftPeak = 0, rightPeak = 0;
            for (int j = 0; j < sound::block; ++j) {
                leftPeak = std::max(leftPeak, std::abs(int(pcm[2 * j])));
                rightPeak = std::max(rightPeak, std::abs(int(pcm[2 * j + 1])));
            }
            QVERIFY(std::min(leftPeak, rightPeak) > 1000);
            QCOMPARE(rightPeak > leftPeak, right);
            for (int j = 0; j < 4; ++j)
                mixer.render(queue.take(), pcm);
        }
        QVERIFY(queue.empty());
    }
    void coldStartKeepsLatestPositionAndPreservesDiscreteActions() {
        using sound::Cue;
        sound::Queue queue;
        QVERIFY(!queue.push({sound::namedCue(u"unknown")}));
        for (const float pan : {0.18f, -0.18f, -0.18f, 0.18f})
            QVERIFY(queue.push({Cue::Tick, pan}));
        for (const auto cue : {Cue::Press, Cue::Select, Cue::Confirm, Cue::Error})
            QVERIFY(queue.push({cue}));
        QList<float> steps;
        QList<Cue> controls, results;
        for (int i = 0; i < 12; ++i) {
            for (const auto& request : queue.take()) {
                if (request.cue == Cue::Tick)
                    steps.append(request.pan);
                else if (request.cue == Cue::Press || request.cue == Cue::Select)
                    controls.append(request.cue);
                else if (request.cue != Cue::None)
                    results.append(request.cue);
            }
        }
        QCOMPARE(steps, QList<float>({0.18f}));
        QCOMPARE(controls, QList<Cue>({Cue::Press, Cue::Select}));
        QCOMPARE(results, QList<Cue>({Cue::Confirm, Cue::Error}));
        QVERIFY(queue.empty());
    }
    void wheelFloodIsBoundedAndKeepsTheLastDirection() {
        using sound::Cue;
        sound::Queue queue;
        for (int i = 0; i < 1000; ++i)
            queue.push({Cue::Tick, 0.18f});
        queue.push({Cue::Tick, -0.18f});
        queue.push({Cue::Press});
        queue.push({Cue::Error});
        int ticks = 0;
        float lastPan = 0;
        for (int i = 0; i < 12; ++i) {
            const auto requests = queue.take();
            if (i == 0) {
                QCOMPARE(requests[sound::Control].cue, Cue::Press);
                QCOMPARE(requests[sound::Notice].cue, Cue::Error);
            }
            for (auto trigger : requests) {
                if (trigger.cue == Cue::Tick) {
                    ++ticks;
                    lastPan = trigger.pan;
                }
            }
        }
        QVERIFY(queue.empty());
        QCOMPARE(ticks, 1);
        QCOMPARE(lastPan, -0.18f);
    }
    void rapidReversalDoesNotQueueStaleTaps() {
        using sound::Cue;
        sound::Queue queue;
        queue.push({Cue::Tick, 0.1f});
        QCOMPARE(queue.take()[sound::Step].cue, Cue::Tick);
        for (int i = 0; i < 4; ++i) {
            queue.push({Cue::Tick, 0.1f});
            QCOMPARE(queue.take()[sound::Step].cue, Cue::None);
        }
        queue.push({Cue::Tick, -0.1f});
        QCOMPARE(queue.take()[sound::Step].pan, -0.1f);
        QVERIFY(queue.empty());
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
        using sound::Cue;
        sound::Queue queue;
        sound::Mixer mixer;
        sound::Samples pcm;
        int peak = 0;
        for (int i = 0; i < 100; ++i) {
            if (i % 2 == 0)
                QVERIFY(queue.push({Cue::Tick, i % 4 ? -0.18f : 0.18f}));
            if (i % 3 == 0)
                QVERIFY(queue.push({Cue::Press}));
            if (i % 12 == 0)
                QVERIFY(queue.push({i % 24 ? Cue::Confirm : Cue::Error}));
            if (i % 25 == 0)
                QVERIFY(queue.push({i % 50 ? Cue::Light : Cue::Dark}));
            QVERIFY(mixer.render(queue.take(), pcm));
            for (auto value : pcm)
                peak = std::max(peak, std::abs(int(value)));
        }
        QVERIFY(peak > 1000 && peak < 14000);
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
