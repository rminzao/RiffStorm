#include "../src/audio/string_tone.h"
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using audio::StringTone;
using battle::Side;
using battle::StringCue;
using battle::StringState;
constexpr int rate = StringTone::sampleRate;
constexpr int first = rate, last = 5 * rate;
constexpr float tau = 6.28318530718f;

void require(bool condition, const char *why) {
    if (!condition)
        throw std::runtime_error(why);
}
bool same(float a, float b) {
    return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}
StringCue cue(int restored = -1) {
    StringCue c;
    c.startsAt = 1000;
    c.endsAt = 5000;
    c.restoredAt = restored;
    c.state = restored < 0 ? StringState::Preview : StringState::Repaired;
    return c;
}

void bypass() {
    for (auto side : {Side::None, Side::Player, Side::Rival}) {
        StringTone tone;
        if (side != Side::None)
            tone.set(side, side == Side::Player ? StringCue{} : cue());
        for (double t : {-100.0, 0.0, double(first), double(first + 1000), double(last)}) {
            require(!tone.tick(t), "Unexpected stem read during bypass");
            for (float sample : {-1.f, -.37392f, -0.f, .27f, .99f})
                require(same(tone.mix(sample, .6f, 0), sample), "Dry mix was not bit-identical");
        }
    }
    StringTone tone;
    tone.set(Side::Player, cue(), 100);
    const int at = first + rate / 10;
    for (int t = at - 1000; t < at; ++t) {
        require(tone.tick(t) == (t >= at - StringTone::warmFrames), "Warm-up timing");
        require(same(tone.mix(.978f, .6f, 0), .978f) && same(tone.mix(-0.f, 0.f, 1), -0.f),
                "Audible warm-up");
    }
    for (int t = at; t < at + 1000; ++t) {
        tone.tick(t);
        const float sample = tone.mix(.6f, .6f, 0);
        require(same(tone.mix(-.28f, 0.f, 1), -.28f), "Channel bleed or backing changed");
        if (t >= at + StringTone::fadeFrames)
            require(std::abs(sample - .54f) < 1.e-5f, "Wrong DC response");
    }
    tone.reset();
    require(!tone.needsStem() && !tone.tick(at) && same(tone.mix(.3f, .6f, 0), .3f),
            "Restart inherited the filter");
}

void envelope() {
    constexpr float dry = .75f, lead = .6f;
    constexpr int repair = 2 * rate;
    for (bool restored : {false, true}) {
        StringTone tone;
        tone.set(Side::Player, cue());
        const int stop = restored ? repair : last;
        float previous = dry, jump = 0;
        int clean = -1;
        for (int pos = first - 300; pos <= stop + 1000; ++pos) {
            if (restored && pos == repair)
                tone.set(Side::Player, cue(2000));
            if (pos % 256 == 0)
                tone.set(Side::Player, cue()); // repeated notifications cannot rearm
            tone.tick(pos);
            const float out = tone.mix(dry, lead, 0);
            jump = std::max(jump, std::abs(out - previous));
            previous = out;
            if (pos < first || clean >= 0)
                require(same(out, dry), "Effect outside the scheduled phrase");
            if (pos == first + 1000)
                require(std::abs(out - .69f) < 1.e-5f, "Incorrect steady state");
            if (pos >= stop && clean < 0 && same(out, dry))
                clean = pos;
        }
        const int delay = clean - stop;
        require(jump < .00025f && delay >= 0 && delay <= StringTone::fadeFrames &&
                    (restored ? delay >= 430 : delay == 0),
                "Abrupt edge or late recovery");
        std::cout << (restored ? "Repair" : "Timeout") << " delay " << delay << " frames, max step " << jump
                  << "\n";
    }
}

void pausedAndCleared() {
    StringTone live, reference;
    live.set(Side::Player, cue());
    reference.set(Side::Player, cue());
    for (int pos = first - 300; pos < first + 1200; ++pos) {
        if (pos == first + 170) {
            for (int i = 0; i < 500; ++i) {
                require(!live.tick(pos, false), "Read stem while paused");
                require(same(live.mix(.13f, .38f, 0), .13f), "Filter ran during pause");
            }
        }
        live.tick(pos);
        reference.tick(pos);
        float sample = .6f * std::sin(tau * 330.f * (pos - first) / rate);
        require(same(live.mix(sample + .1f, sample, 0), reference.mix(sample + .1f, sample, 0)),
                "Pause changed the audio clock or filter");
    }
    live.clear();
    for (int i = 0; i <= StringTone::fadeFrames; ++i) {
        live.tick(first + 1200 + i);
        const float value = live.mix(.5f, .2f, 0);
        if (!i)
            require(!same(value, .5f), "Live bypass cut abruptly");
        if (i == StringTone::fadeFrames)
            require(!live.needsStem() && same(value, .5f), "Live bypass did not settle");
    }
    live.set(Side::Player, cue());
    require(live.tick(first + 2000) && !live.tick(0) && !live.tick(first + 2000),
            "Rewind reactivated an old effect");
}

void spectrumAndPeaks() {
    StringTone tone;
    tone.set(Side::Player, cue());
    double out[2]{}, in[2]{};
    for (int t = 0; t < rate; ++t) {
        tone.tick(first + t);
        for (int channel : {0, 1}) {
            const float dry = .55f * std::sin(tau * (channel ? 6000.f : 220.f) * t / rate);
            const float stem = tone.mix(dry + .125f, dry, channel) - .125f;
            if (t >= rate / 10) {
                out[channel] += stem * stem;
                in[channel] += dry * dry;
            }
        }
    }
    const double low = std::sqrt(out[0] / in[0]), high = std::sqrt(out[1] / in[1]);
    require(low > .8 && low < 1 && high > 0 && high < .25, "No audible spectral contrast");
    std::cout << "RMS ratio at 220 / 6000 Hz " << low << " / " << high << "\n";

    float peak = 0;
    for (int t = 0; t < rate; ++t) {
        tone.tick(2 * rate + t);
        const float guitar = t % 2 ? 1.95f : -1.95f;
        for (int channel : {0, 1}) {
            const float sample = tone.mix(channel ? .96f : -.96f, guitar, channel);
            require(std::isfinite(sample) && std::abs(sample) < 1.f, "New clipped peak");
            peak = std::max(peak, std::abs(sample));
        }
    }
    require(peak > .96f, "Stress signal did not exercise the soft knee");
    std::cout << "Peak " << peak << "\n";
    require(same(tone.mix(.21f, std::numeric_limits<float>::quiet_NaN(), 0), .21f),
            "Bad stem contaminated backing");
}

void benchmark() {
    constexpr int frames = 256, loops = 512, passes = 6;
    std::array<float, 2 * frames> buffer{};
    for (int i = 0; i < int(buffer.size()); ++i)
        buffer[i] = .4f * std::sin(tau * i / 43.f);
    double sum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int pass = 0; pass < passes; ++pass) {
        StringTone tone;
        tone.set(Side::Player, cue());
        for (int block = 0; block < loops; ++block) {
            for (int i = 0; i < frames; ++i) {
                tone.tick(first + block * frames + i);
                for (int c : {0, 1}) {
                    const float lead = buffer[2 * i + c];
                    sum += tone.mix(.1f + lead, lead, c);
                }
            }
        }
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    require(std::isfinite(sum) && sum > 0, "Invalid timing probe");
    const double us = std::chrono::duration<double, std::micro>(elapsed).count() / (passes * loops);
    std::cout << "256 stereo frames " << us << " us, block duration " << 1.e6 * frames / rate << " us\n";
}
} // namespace

int main() {
    try {
        bypass();
        envelope();
        pausedAndCleared();
        spectrumAndPeaks();
        benchmark();
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
