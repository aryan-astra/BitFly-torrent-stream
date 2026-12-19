#pragma once

#include <QDataStream>
#include <QIODevice>
#include <QObject>
#include <QThreadPool>
#include <atomic>
#include <cmath>
#include <iterator>
#include <numbers>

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
        ++request;
        worker.waitForDone();
#ifdef Q_OS_WIN
        if (!waves[0].isEmpty() || !waves[1].isEmpty())
            PlaySoundW(nullptr, nullptr, 0);
#endif
    }

    Q_INVOKABLE void play(bool dark) {
#ifdef Q_OS_WIN
        worker.start([this, dark, ticket = ++request] {
            // PlaySound reads this buffer asynchronously. Keep it stable until stop().
            auto& wave = waves[dark];
            if (wave.isEmpty())
                wave = synthesize(dark);
            if (ticket == request)
                PlaySoundW(reinterpret_cast<LPCWSTR>(wave.constData()), nullptr,
                           SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
        });
#else
        Q_UNUSED(dark)
#endif
    }

    Q_INVOKABLE void stop() {
#ifdef Q_OS_WIN
        if (!request)
            return;
        ++request;
        worker.start([] { PlaySoundW(nullptr, nullptr, 0); });
#endif
    }

  private:
    QThreadPool worker;
    std::atomic_uint request{0};
    QByteArray waves[2];

    static QByteArray synthesize(bool dark) {
        constexpr quint32 rate = 24000, frames = rate * 1580 / 1000, bytes = frames * 4;
        QByteArray wave;
        wave.reserve(44 + bytes);
        QDataStream stream(&wave, QIODevice::WriteOnly);
        stream.setByteOrder(QDataStream::LittleEndian);
        stream.writeRawData("RIFF", 4);
        stream << quint32(36 + bytes);
        stream.writeRawData("WAVEfmt ", 8);
        stream << quint32(16) << quint16(1) << quint16(2) << rate << quint32(rate * 4) << quint16(4)
               << quint16(16);
        stream.writeRawData("data", 4);
        stream << bytes;

        // Follow the 1.58 s sweep, leaving 200 ms for the last glass tap to decay.
        constexpr double pitches[] = {659.25, 987.77, 830.61, 1318.51, 987.77, 1661.22};
        constexpr double taps[] = {0,     0.172, 0.322, 0.459, 0.586, 0.71,
                                   0.833, 0.959, 1.089, 1.228, 1.38};
        for (quint32 i = 0; i < frames; ++i) {
            double left = 0, right = 0;
            for (int j = 0; j < std::ssize(taps); ++j) {
                const double t = double(i) / rate - taps[j];
                if (t < 0 || t > 0.2)
                    continue;
                const double hz = pitches[dark ? std::size(pitches) - 1 - j / 2 : j / 2];
                const double phase = 2 * std::numbers::pi * hz * t;
                const double glass =
                    std::sin(phase) + 0.34 * std::sin(phase * 2.71) + 0.13 * std::sin(phase * 4.16);
                const double gain = j % 2 ? 950 : 2050;
                const double attack = 1 - std::exp(-1100 * t);
                const double tap = gain * glass * attack * std::exp(-30 * t) * (1 - t / 0.2);
                left += tap * (0.6 + 0.04 * j);
                right += tap * (1.0 - 0.04 * j);
            }
            stream << qint16(left) << qint16(right);
        }
        return wave;
    }
};
} // namespace bitfly
