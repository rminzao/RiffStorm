#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Called only under the SDL playback lock. No allocations in the sample loop.
struct GuitarBus {
    std::vector<float> samples;
    int duck = 0, cheer = 0;
    uint32_t noise = 0x1967abcd;
    float gain = 1, bend = 0, ratio = 1, phase = 0, wet = 0, air = 0;

    void reset() {
        duck = cheer = 0;
        gain = ratio = 1;
        bend = wet = phase = air = 0;
    }

    void tick() {
        gain += ((duck ? 0.f : 1.f) - gain) * (duck ? .011f : .003f);
        if (duck)
            --duck;
        ratio += (1 + bend - ratio) * .004f;
        wet += ((std::abs(bend) > .004f ? 1.f : 0.f) - wet) * .003f;
        phase += (ratio - 1) / 1664.f;
        phase -= std::floor(phase);
    }

    float read(double pos, int c) const {
        if (pos < 0 || pos >= samples.size() / 2)
            return 0;
        int frame = int(pos), idx = 2 * frame + c;
        float a = samples[idx];
        return idx + 2 < int(samples.size()) ? a + float(pos - frame) * (samples[idx + 2] - a) : a;
    }

    float mix(float original, double pos, int c) const {
        if (samples.empty() || (duck == 0 && gain > .9999f && wet < .0001f))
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
        return original - dry + lead * gain;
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
