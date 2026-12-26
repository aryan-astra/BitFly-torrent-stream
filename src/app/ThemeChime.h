#pragma once

#include "InteractionSound.h"
#include <QObject>
#include <memory>

namespace bitfly {
class ThemeChime final : public QObject {
    Q_OBJECT
  public:
    ThemeChime();
    ~ThemeChime() override;

    Q_INVOKABLE void play(const QString& name) {
        submit({sound::namedCue(name)});
    }
    Q_INVOKABLE void playReveal(bool dark, int durationMs) {
        submit({dark ? sound::Cue::Dark : sound::Cue::Light, 0, durationMs});
    }
    Q_INVOKABLE void step(bool forward) {
        submit({sound::Cue::Tick, forward ? 0.09f : -0.09f});
    }
    Q_INVOKABLE void stop() {
        submit({sound::Cue::StopReveal});
    }

  private:
    struct Output;
    std::unique_ptr<Output> output;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void submit(sound::Trigger trigger);
};
} // namespace bitfly
