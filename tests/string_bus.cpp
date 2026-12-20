#include "../src/audio/guitar.h"
#include "../src/audio/string_tone.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using audio::StringTone;
using battle::Side;
constexpr int length = 118000, onset = 4410, restore = 97020;

void require(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}
bool same(float a, float b) {
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}

// Offline reference for the insertion point in GuitarBus::mix. Exercise
// the current two-head pitch read and knee even when the tone is bypassed,
// then compare each output bit with an independently stepped GuitarBus.
float reference(const GuitarBus &bus, StringTone &tone, float original, double pos, int c) {
    if (!std::isfinite(original))
        original = 0;
    if (bus.samples.empty())
        return original;
    const float dry = bus.read(pos, c);
    float lead = dry;
    if (bus.wet > .0001f) {
        const float b = bus.phase < .5f ? bus.phase + .5f : bus.phase - .5f;
        const float u = 1.f - std::abs(bus.phase * 2 - 1);
        const float pitch =
            bus.read(pos + (bus.phase - .5f) * 1664, c) * u + bus.read(pos + (b - .5f) * 1664, c) * (1 - u);
        lead += bus.wet * (pitch - dry);
    }
    const float isolated = lead * bus.gain;
    const float base = bus.gain == 1.f && bus.wet < .0001f ? original : original + (isolated - dry);
    if (!std::isfinite(base))
        return original;
    const float value = tone.mix(base, isolated, c);
    const float magnitude = std::abs(value);
    if (bus.gain > 1 && magnitude > .9f) {
        const float knee = std::clamp(std::copysign(1.f, value) * original, .9f, 1.f);
        const float excess = magnitude - knee;
        if (excess > 0) {
            const float room = 1 - knee;
            return std::copysign(knee + room * excess / (room + excess), value);
        }
    }
    return std::clamp(value, -1.f, 1.f);
}

float wave(int frame, int c, int hz) {
    return std::sin(6.28318531f * frame * hz / StringTone::sampleRate + .3f * c);
}

std::vector<float> render(bool stem, bool irregular) {
    GuitarBus bus;
    if (stem) {
        bus.samples.resize(2 * length);
        for (int t = 0; t < length; ++t)
            for (int c : {0, 1})
                bus.samples[2 * t + c] = .34f * wave(t, c, 330) + .15f * wave(t, c, 3500);
    }
    GuitarBus live = bus, rival = bus;
    StringTone active, off;
    battle::StringCue cue;
    cue.state = battle::StringState::Preview;
    cue.startsAt = 100;
    cue.endsAt = 4100;
    active.set(Side::Player, cue);
    live.tone.set(Side::Player, cue);
    rival.tone.set(Side::Rival, cue);
    std::vector<float> result(2 * length);
    const std::array blocks{7, 511, 1, 128, 256, 301};
    int block = 0, changed = 0, peaks = 0;
    double errors = 0;
    for (int at = 0; at < length;) {
        const int size = irregular ? blocks[block++ % blocks.size()] : 256;
        const int end = std::min(length, at + size);
        for (int t = at; t < end; ++t) {
            auto automate = [&](GuitarBus &track) {
                if (t == 7000)
                    track.presence(29, false);
                if (t == 24000) {
                    require(track.gain == (stem ? 1.27f : 1.f), "3x did not settle");
                    track.presence(30, false);
                }
                if (t == 41000) {
                    require(track.gain == (stem ? 1.45f : 1.f), "4x did not settle");
                    track.presence(31, true);
                }
                if (t == 60000) {
                    require(track.gain == (stem ? 1.95f : 1.f), "Power did not settle");
                    track.bend = .11f;
                }
                if (t == 74500) {
                    require(!stem || track.wet > .99f, "Bend was not exercised");
                    track.mistake(1);
                }
                if (t == 85000)
                    track.hit(31);
                if (t == 88500)
                    track.bend = 0;
                if (t == 93000)
                    track.presence(0, false);
            };
            automate(bus);
            automate(live);
            automate(rival);
            if (t == 67000 && irregular) {
                const auto before = std::array{live.gain, live.ratio, live.phase, live.wet};
                for (int i = 0; i < 1024; ++i)
                    require(!active.tick(t, false) && !live.tone.tick(t, false) &&
                                same(active.mix(.37f, .5f, 0), .37f) &&
                                same(live.mix(.37f, t, 0), bus.mix(.37f, t, 0)),
                            "Paused callback applied the effect");
                require(before == std::array{live.gain, live.ratio, live.phase, live.wet},
                        "Pause advanced bend");
            }
            if (t == restore) {
                cue.state = battle::StringState::Repaired;
                cue.restoredAt = 2200;
                active.set(Side::Player, cue);
                live.tone.set(Side::Player, cue);
            }
            for (auto *track : {&bus, &live, &rival}) {
                track->tick();
                track->tone.tick(t, true);
            }
            active.tick(t);
            off.tick(t);
            const float fx = bus.errorSound();
            require(same(fx, live.errorSound()) && same(fx, rival.errorSound()), "Error sound changed");
            errors += fx * fx;
            for (int c : {0, 1}) {
                const float backing = .14f + .19f * wave(t, c, 110);
                const float original = backing + bus.read(t, c);
                const float current = bus.mix(original, t, c);
                const float sample = live.mix(original, t, c);
                require(same(sample, reference(bus, active, original, t, c)),
                        "Live bus differs from reference");
                require(same(current, reference(bus, off, original, t, c)) &&
                            same(current, rival.mix(original, t, c)),
                        "Changed idle or rival output");
                require(std::isfinite(sample) && std::abs(sample) <= 1, "Invalid post-knee output");
                if (!stem || t < onset || t >= restore + StringTone::fadeFrames)
                    require(same(current, sample), "Dry signal changed outside the cue");
                if (stem && t > 81500 && t < 85000)
                    require(bus.gain == 0 && std::abs(sample - backing) < 1.e-6f,
                            "Error duck removed backing or retained a guitar tail");
                changed += !same(current, sample);
                peaks += std::abs(current) > .9f;
                // Error sound stays on its own branch, outside the filter.
                result[2 * t + c] = std::clamp((sample + fx) * .76f, -1.f, 1.f);
            }
        }
        at = end;
    }
    require(errors > .01 && (stem ? changed > 100000 && peaks > 0 : changed == 0), "Missing coverage");
    std::cout << (stem ? "Stem" : "No stem") << " changed " << changed << ", peaks " << peaks << "\n";
    return result;
}
void resetDuringCue() {
    GuitarBus bus;
    bus.samples.resize(2400, .4f);
    battle::StringCue cue;
    cue.state = battle::StringState::Broken;
    cue.startsAt = 0;
    cue.endsAt = 4000;
    bus.tone.set(Side::Player, cue);
    float output = 0;
    for (int i = 0; i < 1000; ++i) {
        bus.tone.tick(i);
        for (int c : {0, 1})
            output = bus.mix(.5f, i, c);
    }
    require(output < .49f && bus.tone.needsStem(), "Bypassed at unity gain during the effect");
    bus.reset();
    require(!bus.tone.needsStem() && !bus.tone.tick(1000) && same(bus.mix(.5f, 1000, 0), .5f) &&
                same(bus.mix(-0.f, 1000, 1), -0.f),
            "Stale tone after reset");
}
} // namespace

int main() {
    try {
        resetDuringCue();
        for (bool stem : {false, true}) {
            const auto steady = render(stem, false);
            const auto jitter = render(stem, true);
            require(std::equal(steady.begin(), steady.end(), jitter.begin(), same),
                    "Mixer block size or pause changed samples");
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
