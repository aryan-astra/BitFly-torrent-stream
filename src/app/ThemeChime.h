#pragma once

#include <QObject>
#include <QThreadPool>
#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <numbers>
#include <utility>
#include <vector>

#ifdef Q_OS_WIN
#include <qt_windows.h>

#include <mmsystem.h>
#endif

namespace bitfly {
class ThemeChime final : public QObject {
    Q_OBJECT
  public:
    ThemeChime() {
        worker.setMaxThreadCount(1);
    }
    ~ThemeChime() override {
        {
            std::lock_guard lock(mutex);
            pending = {};
            shuttingDown = true;
#ifdef Q_OS_WIN
            if (wake)
                SetEvent(wake);
#endif
        }
        worker.waitForDone();
#ifdef Q_OS_WIN
        if (wake)
            CloseHandle(wake);
#endif
    }

    Q_INVOKABLE void playBits(bool dark, int count, int durationMs) {
        if (count <= 0)
            return;
        std::lock_guard lock(mutex);
        pending.wave = {dark, std::min(count, 65536), std::clamp(durationMs, 120, 5000)};
        schedule();
    }

    Q_INVOKABLE void step(bool forward) {
        std::lock_guard lock(mutex);
        pending.steps.push_back(forward);
        schedule();
    }

    Q_INVOKABLE void stop() {
        std::lock_guard lock(mutex);
        // An interrupted reveal should let overlapping gallery taps ring out.
        pending.wave = {};
        pending.stopWave = true;
    }

  private:
    static constexpr int rate = 48000;
    static constexpr int block = rate / 100;
    static constexpr int tickFrames = rate * 80 / 1000;
    using Samples = std::array<qint16, 2 * block>;
    struct Wave {
        bool dark = false;
        int count = 0;
        int durationMs = 0;
    };
    struct Request {
        Wave wave;
        std::vector<bool> steps;
        bool stopWave = false;
    };

    // Render each short, resonant impact once. The two gallery keys have a
    // deeper body and a longer decay than the tiny clicks on the bit plane.
    static auto tap(double hz, bool gallery) {
        std::vector<float> samples(gallery ? tickFrames : rate * 8 / 1000);
        for (size_t i = 0; i < samples.size(); ++i) {
            const double t = double(i) / rate;
            const double phase = 2 * std::numbers::pi * hz * t;
            const double decay = t * (gallery ? 58 : 570);
            const double edge = 0.65 * std::sin(2.73 * phase) * std::exp(-3 * decay);
            const double body = std::sin(phase) + 0.36 * std::sin(0.52 * phase);
            const double fade = std::min({1.0, t * 4500, (samples.size() - i - 1) / 72.0});
            samples[i] = float(fade * (body * std::exp(-decay) + edge));
        }
        return samples;
    }

    struct Mixer {
        struct Frame {
            float left, right;
        };
        std::array<Frame, block + tickFrames> mix{};
        int remaining = 0;
        Wave wave;
        int index = 0, elapsed = 0;
        double scale = 0;
        unsigned random = 42;

        // Keep the fractional delay. At the dense end of a large reveal,
        // several distinct bit flips can happen within one sample interval.
        void add(const std::vector<float>& sound, double offset, float level, float pan) {
            const int begin = int(offset);
            const float fraction = float(offset - begin);
            const float left = level * (1 - pan), right = level * (1 + pan);
            // The first sample is zero, so the preceding sample is always available.
            for (size_t i = 1; i < sound.size(); ++i) {
                const float value = sound[i] + fraction * (sound[i - 1] - sound[i]);
                mix[begin + i].left += value * left;
                mix[begin + i].right += value * right;
            }
            remaining = std::max(remaining, begin + int(sound.size()));
        }

        void bits() {
            static const std::array clicks{tap(1190, false), tap(1440, false), tap(1720, false),
                                           tap(2060, false), tap(2380, false), tap(2790, false)};
            // Invert ThemeReveal's 6 * pow(count / 6, progress). Stagger the
            // six seeds across 10 ms so each has its own attack.
            while (index < wave.count) {
                const double time =
                    index < 6 ? index * std::min(rate * 0.002, scale * std::log(7.0 / 6) / 6)
                              : scale * std::log((index + 1) / 6.0);
                const double offset = time - elapsed;
                if (offset >= block)
                    break;
                // Vary pitch, position and polarity to keep overlapping clicks
                // independent. Compensate for the local number of active tails.
                random = random * 1664525u + 1013904223u;
                const int tone = (random >> 16) % 4 + (wave.dark ? 0 : 2);
                const float pan = float((random >> 8) & 255) * 0.003f - 0.38f;
                const double overlap =
                    index < 6 ? 2 : std::max(1.0, (index + 1) * rate * 0.008 / scale);
                const float gain = float(0.245 / std::sqrt(overlap));
                add(clicks[tone], offset, random >> 31 ? gain : -gain, pan);
                ++index;
            }
            elapsed += block;
        }

        bool render(const Request& request, Samples& pcm) {
            if (request.stopWave)
                index = wave.count;
            if (request.wave.count) {
                wave = request.wave;
                elapsed = index = 0;
                scale = wave.durationMs * (rate / 1000.0) / std::log(std::max(7, wave.count) / 6.0);
            }
            if (index == wave.count && !remaining && request.steps.empty())
                return false;
            if (index < wave.count)
                bits();
            if (!request.steps.empty()) {
                static const std::array keys{tap(720, true), tap(950, true)};
                const auto spacing = double(block) / request.steps.size();
                const float level = float(0.46 / std::sqrt(request.steps.size()));
                for (size_t i = 0; i < request.steps.size(); ++i) {
                    const bool forward = request.steps[i];
                    add(keys[forward], i * spacing, level, forward ? 0.14f : -0.14f);
                }
            }
            // Limit only after summing all voices, with headroom for rapid steps.
            const auto sample = [](float value) {
                return qint16(31000 * value / std::sqrt(1 + value * value));
            };
            for (int i = 0; i < block; ++i) {
                pcm[2 * i] = sample(mix[i].left);
                pcm[2 * i + 1] = sample(mix[i].right);
            }
            std::move(mix.begin() + block, mix.end(), mix.begin());
            std::fill(mix.end() - block, mix.end(), Frame{});
            remaining = std::max(0, remaining - block);
            return true;
        }
    };

    QThreadPool worker;
    std::mutex mutex;
    Request pending;
    bool running = false, shuttingDown = false;

    // Called with mutex held. One job owns the stream, including its shutdown.
    void schedule() {
#ifdef Q_OS_WIN
        if (!wake) {
            qWarning("Could not initialize BitFly audio");
            pending = {};
            return;
        }
        if (running) {
            SetEvent(wake);
            return;
        }
        running = true;

        worker.start([this] {
            const auto result = output();
            std::lock_guard lock(mutex);
            running = false;
            if (result != MMSYSERR_NOERROR) {
                pending = {};
                qWarning("BitFly audio output failed (WinMM %u)", unsigned(result));
            } else if (pending.wave.count || !pending.steps.empty()) {
                // A request can arrive while the previous stream closes.
                schedule();
            }
        });
#else
        pending = {};
#endif
    }

#ifdef Q_OS_WIN
    HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    MMRESULT output() {
        WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
        HWAVEOUT device = nullptr;
        auto result = waveOutOpen(&device, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(wake),
                                  0, CALLBACK_EVENT);
        if (result != MMSYSERR_NOERROR)
            return result;

        // Queue at most 30 ms. Gallery taps can join the next free block
        // without stopping a reveal or waiting for a previous tap to finish.
        struct Buffer {
            Samples pcm;
            WAVEHDR header{};
        };
        std::array<Buffer, 3> buffers;
        for (auto& buffer : buffers) {
            buffer.header.lpData = reinterpret_cast<char*>(buffer.pcm.data());
            buffer.header.dwBufferLength = sizeof(buffer.pcm);
            result = waveOutPrepareHeader(device, &buffer.header, sizeof(WAVEHDR));
            if (result != MMSYSERR_NOERROR)
                break;
        }
        Mixer mixer;
        size_t next = 0;
        while (result == MMSYSERR_NOERROR) {
            auto& buffer = buffers[next];
            const bool free = !(buffer.header.dwFlags & WHDR_INQUEUE);
            Request request;
            {
                std::lock_guard lock(mutex);
                if (shuttingDown)
                    break;
                if (free)
                    request = std::exchange(pending, {});
            }
            if (free && mixer.render(request, buffer.pcm)) {
                result = waveOutWrite(device, &buffer.header, sizeof(WAVEHDR));
                next = (next + 1) % buffers.size();
                continue;
            }
            if (free && std::none_of(buffers.begin(), buffers.end(),
                                     [](const auto& b) { return b.header.dwFlags & WHDR_INQUEUE; }))
                break;
            if (WaitForSingleObject(wake, 3000) != WAIT_OBJECT_0)
                result = MMSYSERR_ERROR;
        }
        waveOutReset(device);
        for (auto& buffer : buffers)
            waveOutUnprepareHeader(device, &buffer.header, sizeof(WAVEHDR));
        waveOutClose(device);
        return result;
    }
#endif
};
} // namespace bitfly
