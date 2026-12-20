#pragma once
#include "../battle/string_cue.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace audio {
// One stereo guitar stem belongs to the player. The indicated string is
// a visual cue only. No per-string or opponent stems exist in this mix.
class StringTone {
  public:
    static constexpr int sampleRate = 44100, fadeFrames = 441, warmFrames = 220;

    // Update with the resolved cue under the same lock as the guitar bus.
    // Duel time = audio time - offset. Repeated updates never reset a ramp.
    void set(battle::Side target, const battle::StringCue &cue, int offsetMs = 0) noexcept {
        if (target != battle::Side::Player || cue.state == battle::StringState::Hidden || cue.startsAt < 0 ||
            cue.endsAt <= cue.startsAt) {
            clear();
            return;
        }
        const auto frame = [offsetMs](int ms) { return (double(ms) + offsetMs) * (sampleRate / 1000.0); };
        const double nextStart = frame(cue.startsAt);
        // The timeout is known in advance. Be completely dry on bar 12.
        double stop = frame(cue.endsAt) - fadeFrames;
        if (cue.restoredAt >= 0)
            stop = std::min(stop, frame(cue.restoredAt));
        release = armed && nextStart == start ? std::min(stop, release) : stop;
        start = nextStart;
        armed = true;
    }

    void clear() noexcept { armed = false; } // live bypass fades out
    void reset() noexcept { *this = {}; }    // stopped, new track or seek
    bool needsStem() const noexcept { return reading; }

    // Once per stereo frame, before either channel. Use Sound::pos, never
    // wall time. Paused callbacks must not advance filters or the envelope.
    bool tick(double pos, bool playing = true) noexcept {
        if ((!armed && !primed) || !playing || !std::isfinite(pos))
            return reading = false;
        if (pos < previous && previous >= 0)
            reset();
        const double step = previous < 0 ? 1.0 : std::clamp(pos - previous, 0.0, 2.0);
        previous = pos;
        const bool on = armed && pos >= start && pos < release;
        ramp = std::clamp(ramp + (on ? step : -step), 0.0, double(fadeFrames));
        reading = ramp > 0 || (armed && pos >= start - warmFrames && pos < release);
        if (!reading) {
            if (primed)
                filter = {};
            primed = false;
            return false;
        }
        primed = true;
        const float t = float(ramp / fadeFrames);
        wet = t * t * (3.f - 2.f * t);
        return true;
    }

    // base already contains the post-bend, post-gain guitar contribution
    // lead. Only that contribution is filtered. Warm-up returns the exact
    // input sample, even when the clean backing is close to full scale.
    float mix(float base, float lead, int channel) noexcept {
        if (!reading || channel < 0 || channel >= 2)
            return base;
        auto &f = filter[channel];
        if (!std::isfinite(lead)) {
            f = {};
            return base;
        }
        f.first += .19f * (lead - f.first);
        f.second += .19f * (f.first - f.second);
        if (std::abs(f.first) + std::abs(f.second) < 1.e-20f)
            f = {};
        if (!wet)
            return base;
        const float delta = .78f * f.second - .88f * lead;
        const float changed = base + wet * delta;
        if (!std::isfinite(changed))
            return base;
        // Reducing a guitar can undo cancellation with the backing. Soften
        // only additional peaks. The host still owns its usual peak limiter.
        const float peak = std::abs(changed);
        if (peak <= .94f)
            return changed;
        const float knee = std::max(.94f, std::copysign(1.f, changed) * base);
        if (peak <= knee)
            return changed;
        if (knee >= 1.f)
            return base;
        const float room = 1.f - knee;
        const float extra = peak - knee;
        return std::copysign(knee + room * (extra / (room + extra)), changed);
    }

  private:
    struct Filter {
        float first = 0, second = 0;
    };
    std::array<Filter, 2> filter{};
    double start = 0, release = 0, previous = -1, ramp = 0;
    float wet = 0;
    bool armed = false, reading = false, primed = false;
};
} // namespace audio
