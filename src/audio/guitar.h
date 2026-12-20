#pragma once
#include "string_tone.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Called only under the SDL playback lock. No allocations in the sample loop.
struct GuitarBus {
    std::vector<float> samples;
    audio::StringTone tone;
    int duck = 0, cheer = 0, effect = 0, errorKind = 0;
    uint32_t noise = 0x1967abcd;
    float gain = 1, target = 1, bend = 0, ratio = 1, phase = 0, wet = 0, air = 0;

    void reset() {
        tone.reset();
        duck = cheer = effect = errorKind = 0;
        gain = target = ratio = 1;
        bend = wet = phase = air = 0;
    }

    void presence(int combo, bool activePower) {
        constexpr float levels[] = {1.f, 1.12f, 1.27f, 1.45f};
        target = samples.empty() ? 1.f : activePower ? 1.95f : levels[std::clamp(combo / 10, 0, 3)];
    }

    void hit(int combo) {
        duck = effect = 0;
        if (combo > 0 && combo % 40 == 0)
            cheer = 39690;
    }

    // Attack, slide and muted thump. Durations use the mixer's 44.1 kHz clock.
    struct Miss {
        int length, mute;
        float startHz, endHz, overtone, level;
    };
    static constexpr Miss misses[] = {{6500, 17640, 186.f, 65.f, 2.09f, .077f},
                                      {8600, 13230, 390.f, 72.f, 2.01f, .056f},
                                      {4500, 10584, 94.f, 45.f, 3.08f, .072f}};

    void mistake(int kind) {
        errorKind = std::clamp(kind, 0, 2);
        effect = misses[errorKind].length;
        duck = misses[errorKind].mute;
    }

    float errorSound() {
        if (!effect)
            return 0;
        const auto &m = misses[errorKind];
        const int elapsed = m.length - effect--;
        float t = float(elapsed) / m.length;
        float angle = (6.28318531f / 44100) * elapsed * (m.startHz + .5f * t * (m.endHz - m.startHz));
        float envelope = std::min(1.f, elapsed / 44.f) * (1 - t) * (1 - t);
        return m.level * envelope *
               (std::sin(angle) + .42f * std::sin(m.overtone * angle) + .23f * std::sin(5.11f * angle));
    }

    void tick() {
        if (samples.empty())
            return;
        // Fast duck, short recovery and a slower ramp between combo levels.
        float aim = duck ? 0.f : target;
        gain += (aim - gain) * (duck ? .011f : gain < 1 ? .003f : .00065f);
        if (std::abs(aim - gain) < .0001f)
            gain = aim;
        if (duck)
            --duck;
        ratio += (1 + bend - ratio) * .004f;
        wet += ((std::abs(bend) > .004f ? 1.f : 0.f) - wet) * .003f;
        phase += (ratio - 1) / 1664.f;
        phase -= std::floor(phase);
    }

    float read(double pos, int c) const {
        if (!(pos >= 0 && pos < samples.size() / 2))
            return 0;
        int frame = int(pos), idx = 2 * frame + c;
        float a = samples[idx];
        return idx + 2 < int(samples.size()) ? a + float(pos - frame) * (samples[idx + 2] - a) : a;
    }

    float mix(float original, double pos, int c) {
        if (!std::isfinite(original))
            original = 0;
        const bool clean = gain == 1.f && wet < .0001f;
        if (samples.empty() || (clean && !tone.needsStem()))
            return original;
        float dry = read(pos, c);
        float lead = dry;
        if (wet > .0001f) {
            // Complementary triangular windows crossfade two independent read heads.
            float b = phase < .5f ? phase + .5f : phase - .5f;
            float u = 1.f - std::abs(phase * 2 - 1);
            float pitch = read(pos + (phase - .5f) * 1664, c) * u + read(pos + (b - .5f) * 1664, c) * (1 - u);
            lead += wet * (pitch - dry);
        }
        // Process just the isolated post-bend contribution. During warm-up
        // a clean track still passes through without any sample arithmetic.
        const float isolated = lead * gain;
        const float base = clean ? original : original + (isolated - dry);
        if (!std::isfinite(base))
            return original;
        const float value = tone.mix(base, isolated, c);
        // A soft knee only on extra peaks. Preserve the original backing and
        // leave already-loud transients untouched when the guitar recedes.
        const float magnitude = std::abs(value);
        if (gain > 1 && magnitude > .9f) {
            const float knee = std::clamp(std::copysign(1.f, value) * original, .9f, 1.f);
            const float excess = magnitude - knee;
            if (excess > 0) {
                const float room = 1 - knee;
                return std::copysign(knee + room * excess / (room + excess), value);
            }
        }
        return std::clamp(value, -1.f, 1.f);
    }

    float audience() {
        if (!cheer)
            return 0;
        float u = 1 - cheer-- / 39690.f;
        noise = 1664525u * noise + 1013904223u;
        float n = float(noise >> 8) / 8388608.f - 1;
        air += (n - air) * .22f;
        return std::min(1.f, u * 19) * (1 - u) *
               (.085f * air + .008f * std::sin(u * 4030 + 2 * std::sin(42 * u)));
    }
};
