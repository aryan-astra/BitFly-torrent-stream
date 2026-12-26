#pragma once

#include <QStringView>
#include <array>
#include <span>

namespace bitfly::sound {

constexpr int rate = 48000;
constexpr int block = rate / 100;
using Samples = std::array<qint16, 2 * block>;

enum class Cue { None, Press, Select, Back, Confirm, Error, Light, Dark, Tick, StopReveal };
Cue namedCue(QStringView name);
void preload();

struct Trigger {
    Cue cue = Cue::None;
    float pan = 0;
    int durationMs = 5000;
};

enum Channel { Control, Notice, Reveal, Step, ChannelCount };
using Requests = std::array<Trigger, ChannelCount>;

class Queue {
  public:
    bool push(Trigger trigger);
    bool empty() const;
    // Call once per available 10 ms output block, including while a clip decays.
    Requests take();

  private:
    struct Pending {
        std::array<Trigger, 3> items{};
        size_t count = 0;
        int waitBlocks = 0;
    };
    std::array<Pending, ChannelCount> pending{};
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
