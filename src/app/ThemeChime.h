#pragma once

#include "InteractionSound.h"
#include <QObject>
#include <QThreadPool>
#include <algorithm>
#include <chrono>
#include <mutex>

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

    Q_INVOKABLE void play(const QString& name) {
        submit({sound::namedCue(name)});
    }

    Q_INVOKABLE void playReveal(bool dark, int durationMs) {
        submit({dark ? sound::Cue::Dark : sound::Cue::Light, 0, durationMs});
    }

    Q_INVOKABLE void step(bool forward) {
        submit({sound::Cue::Tick, forward ? 0.18f : -0.18f});
    }

    Q_INVOKABLE void stop() {
        submit({sound::Cue::StopReveal});
    }

  private:
    QThreadPool worker;
    std::mutex mutex;
    sound::Queue queue;
    bool running = false, shuttingDown = false;

    void submit(sound::Trigger trigger) {
#ifdef Q_OS_WIN
        std::lock_guard lock(mutex);
        if (!wake || shuttingDown || (trigger.cue == sound::Cue::StopReveal && !running))
            return;
        if (std::chrono::steady_clock::now() < retryAfter || !queue.push(trigger))
            return;
        if (running)
            SetEvent(wake);
        else
            schedule();
#else
        Q_UNUSED(trigger)
#endif
    }

#ifdef Q_OS_WIN
    HANDLE wake = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::chrono::steady_clock::time_point retryAfter{};

    // Called with mutex held. One job owns the stream, including its shutdown.
    void schedule() {
        running = true;
        worker.start([this] {
            const auto result = output();
            std::lock_guard lock(mutex);
            running = false;
            if (result != MMSYSERR_NOERROR) {
                queue = {};
                retryAfter = std::chrono::steady_clock::now() + std::chrono::seconds(2);
                qWarning("BitFly audio output failed (WinMM %u)", unsigned(result));
            } else if (!shuttingDown && !queue.empty()) {
                // A request can arrive while the previous stream closes.
                schedule();
            }
        });
    }

    MMRESULT output() {
        constexpr auto rate = sound::rate;
        WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
        HWAVEOUT device = nullptr;
        auto result = waveOutOpen(&device, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(wake),
                                  0, CALLBACK_EVENT);
        if (result != MMSYSERR_NOERROR)
            return result;

        // Queue at most 30 ms. Incoming cues join the next free block.
        struct Buffer {
            sound::Samples pcm;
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
        sound::Mixer mixer;
        size_t next = 0;
        while (result == MMSYSERR_NOERROR) {
            // Clear before checking both producers (WinMM and the UI) so that a
            // notification after the checks cannot be lost before the wait.
            ResetEvent(wake);
            auto& buffer = buffers[next];
            const bool free = !(buffer.header.dwFlags & WHDR_INQUEUE);
            sound::Requests requests{};
            {
                std::lock_guard lock(mutex);
                if (shuttingDown)
                    break;
                if (free)
                    requests = queue.take();
            }
            if (free && mixer.render(requests, buffer.pcm)) {
                result = waveOutWrite(device, &buffer.header, sizeof(WAVEHDR));
                next = (next + 1) % buffers.size();
                continue;
            }
            // Leave the stream ready between closely spaced actions, without
            // writing silence or polling an idle device.
            const bool idle =
                free && std::none_of(buffers.begin(), buffers.end(),
                                     [](const auto& b) { return b.header.dwFlags & WHDR_INQUEUE; });
            const auto wait = WaitForSingleObject(wake, idle ? 650 : 3000);
            if (idle && wait == WAIT_TIMEOUT)
                break;
            if (wait != WAIT_OBJECT_0)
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
