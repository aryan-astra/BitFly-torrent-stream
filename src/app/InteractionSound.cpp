#include "InteractionSound.h"
#include <QFile>
#include <QtEndian>
#include <algorithm>
#include <vector>

namespace bitfly::sound {
namespace {
// The bank is peak-normalized to -4 dBFS. Leave headroom for all four
// lanes, including the tails of sounds being replaced.
struct ClipInfo {
    const char* name;
    float gain;
};
constexpr ClipInfo cues[]{{"", 0},          {"press", 0.18f},   {"select", 0.13f},
                          {"back", 0.15f},  {"confirm", 0.14f}, {"error", 0.15f},
                          {"light", 0.11f}, {"dark", 0.11f},    {"tick", 0.125f}};
static_assert(std::size(cues) == size_t(Cue::StopReveal));

// The bundled clips share a format, but encoders may include extra RIFF chunks.
std::vector<qint16> loadClip(const char* name) {
    QFile file(QStringLiteral(":/sounds/%1.wav").arg(QLatin1StringView(name)));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const auto wav = file.readAll();
    if (!wav.startsWith("RIFF") || wav.mid(8, 4) != "WAVE")
        return {};
    bool pcm = false;
    for (qsizetype offset = 12; offset + 8 <= wav.size();) {
        const auto* chunk = wav.constData() + offset;
        const auto* data = chunk + 8;
        const auto size = qFromLittleEndian<quint32>(chunk + 4);
        if (size > wav.size() - offset - 8)
            return {};
        const QByteArrayView id(chunk, 4);
        if (id == "fmt ") {
            pcm = size >= 16 && qFromLittleEndian<quint16>(data) == 1 &&
                  qFromLittleEndian<quint16>(data + 2) == 1 &&
                  qFromLittleEndian<quint32>(data + 4) == rate &&
                  qFromLittleEndian<quint16>(data + 14) == 16;
        } else if (id == "data" && pcm && size % 2 == 0 && size > 0) {
            std::vector<qint16> samples(size / 2);
            qFromLittleEndian<qint16>(data, samples.size(), samples.data());
            return samples;
        }
        offset += 8 + size + (size & 1);
    }
    return {};
}

std::span<const qint16> clip(Cue cue) {
    // Decode once, on the audio worker. Voices only advance views into this bank.
    static const auto clips = [] {
        std::array<std::vector<qint16>, std::size(cues)> bank;
        for (size_t i = 1; i < bank.size(); ++i) {
            bank[i] = loadClip(cues[i].name);
            if (bank[i].empty())
                qWarning("Missing or invalid BitFly sound: %s", cues[i].name);
        }
        return bank;
    }();
    return clips[size_t(cue)];
}
} // namespace

void preload() {
    // The first lookup initializes the entire bank before the audio callback runs.
    (void)clip(Cue::Press);
}

Cue namedCue(QStringView name) {
    for (size_t i = 1; i < std::size(cues); ++i) {
        if (name == QLatin1StringView(cues[i].name))
            return Cue(i);
    }
    return Cue::None;
}

bool Queue::push(Trigger trigger) {
    const auto cue = trigger.cue;
    if (cue == Cue::None)
        return false;
    Channel channel = Control;
    if (cue == Cue::Light || cue == Cue::Dark || cue == Cue::StopReveal)
        channel = Reveal;
    else if (cue == Cue::Tick)
        channel = Step;
    else if (cue == Cue::Confirm || cue == Cue::Error)
        channel = Notice;

    // Keep discrete actions in order. For continuous movement, only the
    // latest direction is relevant. Never play a backlog after a flick.
    constexpr size_t capacity[ChannelCount] = {3, 2, 1, 1};
    auto& lane = pending[channel];
    lane.count = std::min(lane.count + 1, capacity[channel]);
    lane.items[lane.count - 1] = trigger;
    return true;
}

bool Queue::empty() const {
    return std::none_of(pending.begin(), pending.end(),
                        [](const Pending& lane) { return lane.count != 0; });
}

Requests Queue::take() {
    // A tick has a 38 ms rounded envelope. Let it decay between taps.
    constexpr int spacing[ChannelCount] = {4, 6, 1, 5};
    Requests requests{};
    for (size_t i = 0; i < pending.size(); ++i) {
        auto& lane = pending[i];
        if (lane.waitBlocks > 0) {
            --lane.waitBlocks;
        } else if (lane.count) {
            requests[i] = lane.items.front();
            std::move(lane.items.begin() + 1, lane.items.begin() + lane.count, lane.items.begin());
            --lane.count;
            lane.waitBlocks = spacing[i] - 1;
        }
    }
    return requests;
}

bool Mixer::render(const Requests& requests, Samples& pcm) {
    std::array<float, 2 * block> mix{};
    bool active = false;
    for (size_t channel = 0; channel < voices.size(); ++channel) {
        auto& voice = voices[channel];
        const auto add = [&](bool interrupted) {
            const size_t count = std::min<size_t>(voice.samples.size(), block);
            active |= count != 0;
            // Release a replaced voice over one block to avoid clicks. The
            // regular last 5 ms also taper when a reveal is shorter than its clip.
            for (size_t i = 0; i < count; ++i) {
                const float tail = float(voice.samples.size() - i - 1) / (rate / 200);
                const float fade = interrupted ? float(block - 1 - i) / block : 1.f;
                const float value = voice.samples[i] * std::min(fade, tail);
                mix[2 * i] += value * voice.left;
                mix[2 * i + 1] += value * voice.right;
            }
            voice.samples = voice.samples.subspan(count);
        };
        const auto& trigger = requests[channel];
        if (trigger.cue != Cue::None) {
            add(true);
            voice = {};
            if (trigger.cue != Cue::StopReveal) {
                const auto samples = clip(trigger.cue);
                const size_t limit = std::clamp(trigger.durationMs, 1, 5000) * (rate / 1000);
                const float gain = cues[size_t(trigger.cue)].gain;
                voice = {samples.first(std::min(limit, samples.size())), gain * (1 - trigger.pan),
                         gain * (1 + trigger.pan)};
            }
        }
        add(false);
    }
    if (active) {
        std::transform(mix.begin(), mix.end(), pcm.begin(),
                       [](float s) { return qint16(std::clamp(s, -31000.f, 31000.f)); });
    } else {
        pcm.fill(0);
    }
    return active;
}
} // namespace bitfly::sound
