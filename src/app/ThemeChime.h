#pragma once

#include <QObject>
#include <QThreadPool>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <numbers>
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
        stop();
        worker.waitForDone();
#ifdef Q_OS_WIN
        if (wake)
            CloseHandle(wake);
#endif
    }

    Q_INVOKABLE void play(bool dark) {
        start(dark ? Dark : Light);
    }

    Q_INVOKABLE void step(bool forward) {
        // Discard ticks during a chime or another tick instead of queuing a burst.
        if (!active)
            start(forward ? Forward : Back);
    }

    Q_INVOKABLE void stop() {
        active = 0;
#ifdef Q_OS_WIN
        if (wake)
            SetEvent(wake);
#endif
    }

  private:
    enum Cue { Light, Dark, Forward, Back };
    using Samples = std::vector<qint16>;
    static constexpr int rate = 48000;
    std::array<Samples, 4> sounds;
    QThreadPool worker;
    unsigned serial = 0;
    std::atomic_uint active{0};

    void start(Cue cue) {
#ifdef Q_OS_WIN
        if (!wake) {
            qWarning("Could not initialize BitFly audio");
            return;
        }
        const auto ticket = ++serial;
        active = ticket;
        SetEvent(wake);
        worker.start([this, cue, ticket] {
            if (active != ticket)
                return;
            auto& pcm = sounds[cue];
            if (pcm.empty())
                pcm = synthesize(cue);
            if (active == ticket) {
                const auto result = output(pcm, ticket);
                if (result != MMSYSERR_NOERROR)
                    qWarning("BitFly audio output failed (WinMM %u)", unsigned(result));
            }
            auto current = ticket;
            active.compare_exchange_strong(current, 0);
        });
#else
        Q_UNUSED(cue)
#endif
    }

#ifdef Q_OS_WIN
    // Playback and cancellation share one event. Only the worker touches the
    // device, and the PCM and header stay alive until the driver returns them.
    HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    MMRESULT output(Samples& pcm, unsigned ticket) {
        WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
        HWAVEOUT device = nullptr;
        auto result = waveOutOpen(&device, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(wake),
                                  0, CALLBACK_EVENT);
        if (result != MMSYSERR_NOERROR)
            return result;

        WAVEHDR header{};
        header.lpData = reinterpret_cast<char*>(pcm.data());
        header.dwBufferLength = DWORD(pcm.size() * sizeof(qint16));
        result = waveOutPrepareHeader(device, &header, sizeof(header));
        if (result == MMSYSERR_NOERROR) {
            ResetEvent(wake);
            if (active == ticket) {
                result = waveOutWrite(device, &header, sizeof(header));
                if (result == MMSYSERR_NOERROR) {
                    while (active == ticket && !(header.dwFlags & WHDR_DONE)) {
                        if (WaitForSingleObject(wake, 3000) != WAIT_OBJECT_0) {
                            result = MMSYSERR_ERROR;
                            break;
                        }
                    }
                    if (!(header.dwFlags & WHDR_DONE))
                        waveOutReset(device);
                }
            }
            waveOutUnprepareHeader(device, &header, sizeof(header));
        }
        waveOutClose(device);
        return result;
    }
#endif

    // A damped sine recurrence evaluates trig and decay coefficients once per
    // partial, keeping first-use synthesis short even on a busy machine.
    static auto partial(double hz, double decay, double gain) {
        const double angle = 2 * std::numbers::pi * hz / rate;
        const double radius = std::exp(-decay / rate);
        return [a = 2 * radius * std::cos(angle), b = radius * radius,
                previous = -gain * std::sin(angle) / radius, current = 0.0]() mutable {
            const double next = a * current - b * previous;
            previous = current;
            current = next;
            return previous;
        };
    }

    static Samples synthesize(Cue cue) {
        const bool tick = cue == Forward || cue == Back;
        const int frames = rate * (tick ? 90 : 1830) / 1000;
        Samples pcm(frames * 2);
        // Each flip has a short bright edge, a softer octave and a ringing body.
        // Fade the last 30 ms of each tap to silence.
        auto tap = [&](int ms, double hz, double pan, double level, double decay) {
            const int begin = ms * rate / 1000;
            const int count = std::min(frames - begin, rate / 2);
            const double left = level * std::sqrt((1 - pan) / 2);
            const double right = level * std::sqrt((1 + pan) / 2);
            auto body = partial(hz, decay, 1.0);
            auto octave = partial(0.5 * hz, decay, 0.29);
            auto edge = partial(2.01 * hz, decay + 52, 0.34);
            auto glass = partial(3.47 * hz, decay + 52, 0.16);
            const double attackRate = std::exp(-1200.0 / rate);
            double attack = 1;
            for (int i = 0; i < count; ++i) {
                const double tail = std::min(1.0, double(count - i - 1) / (rate * 0.03));
                const double fade = tail * tail * (3 - 2 * tail);
                const double value =
                    32767 * (1 - attack) * fade * (body() + octave() + edge() + glass());
                attack *= attackRate;
                const auto add = [value](qint16& sample, double gain) {
                    sample = qint16(std::clamp(sample + value * gain, -32767.0, 32767.0));
                };
                add(pcm[2 * (begin + i)], left);
                add(pcm[2 * (begin + i) + 1], right);
            }
        };
        if (tick) {
            tap(0, cue == Forward ? 936 : 742, cue == Forward ? 0.32 : -0.32, 0.155, 48);
            return pcm;
        }

        // Mirror the arpeggio for dark mode. Each pair flips to the upper
        // octave as the stereo image travels across the reveal.
        constexpr std::array notes{440.0, 554.37, 659.26, 830.61, 987.77, 1108.73};
        constexpr std::array starts{0, 213, 402, 572, 728, 880, 1030, 1184, 1345, 1515};
        for (size_t i = 0; i < starts.size(); ++i) {
            const auto position = i * (notes.size() - 1) / (starts.size() - 1);
            const auto hz = notes[cue == Dark ? notes.size() - 1 - position : position];
            const auto pan = 0.64 - 1.28 * i / (starts.size() - 1);
            tap(starts[i], hz, pan, i % 2 ? 0.31 : 0.39, 12);
            tap(starts[i] + 39, hz * 2, pan * 0.4, 0.115, 32);
        }
        return pcm;
    }
};
} // namespace bitfly
