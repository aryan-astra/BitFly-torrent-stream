#pragma once

#include <QStringView>
#include <array>
#include <chrono>
#include <span>

namespace bitfly::sound {

constexpr int rate = 48000;
constexpr int block = rate / 100;
using Samples = std::array<qint16, 2 * block>;

enum class Cue { None, Press, Select, Back, Confirm, Error, Light, Dark, Tick, StopReveal };
Cue namedCue(QStringView name);

struct Trigger {
    Cue cue = Cue::None;
    float pan = 0;
    int durationMs = 5000;
};

// Each kind of feedback has one voice and at most one pending change.
enum Channel { Control, Notice, Reveal, ChannelCount };
using Requests = std::array<Trigger, ChannelCount>;

class Queue {
  public:
    using Clock = std::chrono::steady_clock;
    bool push(Trigger trigger, Clock::time_point now = Clock::now());
    bool empty() const;
    Requests take();

  private:
    Requests pending{};
    std::array<Clock::time_point, ChannelCount> next{};
};

class Mixer {
  public:
    bool render(const Requests& requests, Samples& pcm);

  private:
    struct Voice {
        std::span<const qint16> samples;
        float left = 0, right = 0;
    };
    std::array<Voice, ChannelCount> voices{};
};
} // namespace bitfly::sound
