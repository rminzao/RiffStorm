#include "base.h"
#include "../src/input/pad_audio.h"
#include <array>
#include <bit>
#include <iostream>
#include <limits>

namespace {
void gains() {
    GuitarBus bus;
    bus.samples = {.25f, -.25f};
    constexpr float track = .327182f;
    auto settle = [&](int combo, bool power, float expected) {
        bus.presence(combo, power);
        const float start = bus.gain;
        for (int i = 0; i < 18000; ++i) {
            bus.tick();
            if (i == 0)
                check(std::abs(bus.gain - start) < .001f, "Gain jumped on the first sample");
        }
        const float expectedLeft = track + .25f * (expected - 1);
        check(std::abs(bus.mix(track, 0, 0) - expectedLeft) < .0001f, "Wrong guitar level");
        check(std::abs(bus.mix(-track, 0, 1) + expectedLeft) < .0001f, "Stereo imbalance");
        if (expected == 1.f)
            check(std::bit_cast<uint32_t>(bus.mix(track, 0, 0)) == std::bit_cast<uint32_t>(track),
                  "Clean track lost bit identity");
    };
    settle(9, false, 1.f);
    settle(10, false, 1.12f);
    settle(20, false, 1.27f);
    settle(30, false, 1.45f);
    settle(80, true, 1.95f);
    settle(1, true, 1.95f);
    settle(0, false, 1.f);
    settle(30, true, 1.95f);
    bus.samples = {.95f, -.95f};
    const float peak = bus.mix(.93f, 0, 0);
    check(peak > .93f && peak < 1 && peak == -bus.mix(-.93f, 0, 1), "Peak protection");
    bus.samples[0] = std::numeric_limits<float>::quiet_NaN();
    check(bus.mix(track, 0, 0) == track, "Invalid stem should fall back to the original");
    check(std::isfinite(bus.mix(bus.samples[0], 0, 1)), "Non-finite output");
}

void playback() {
    // Drive the real callback with a memory buffer. No audio devices are opened.
    constexpr int frames = 18000;
    std::vector<float> output(2 * frames);
    Sound player;
    player.gain(100);
    player.set(std::vector<float>(2 * frames, .32371f));
    player.run(true);
    player.presence(80, true);
    player.render(output.data(), frames);
    check(output == player.data, "Power altered the backing on a track without a stem");

    player.set(std::vector<float>(2 * (frames + 12000), .26f), std::vector<float>(2 * (frames + 12000), .2f));
    player.run(true);
    player.presence(80, true);
    player.render(output.data(), frames);
    check(std::abs(output.back() - .45f) < .0001f, "Power gain in playback");
    player.mistake();
    player.render(output.data(), 7000);
    check(std::abs(output[13999] - .06f) < .0001f, "Backing lost on a miss");
    player.presence(0, false);
    player.hit(1);
    player.render(output.data(), 4000);
    check(output[7999] == .26f, "First hit did not restore the original track");

    std::array<std::array<float, 512>, 3> errors{};
    for (int kind = 0; kind < 3; ++kind) {
        player.set(std::vector<float>(1024));
        player.run(true);
        player.mistake(kind);
        player.render(errors[kind].data(), 256);
        float energy = 0;
        for (float sample : errors[kind]) {
            check(std::isfinite(sample) && std::abs(sample) < 1.f, "Invalid error sound");
            energy += sample * sample;
        }
        check(energy > .01f, "Silent mistake");
        player.hit(1);
        player.render(output.data(), 256);
        check(std::all_of(output.begin(), output.begin() + 512, [](float x) { return x == 0; }),
              "Error noise continued after next hit");
    }
    check(errors[0] != errors[1] && errors[0] != errors[2] && errors[1] != errors[2],
          "Same sound for every error");
}
} // namespace

int main() {
    try {
        gains();
        playback();
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 10;
    }
    GuitarBus bus;
    bus.samples.resize(2 * 44100);
    for (int i = 0; i < 44100; i++) {
        bus.samples[i * 2] = bus.samples[i * 2 + 1] = .38f * std::sin(6.28318531f * i * 440.f / 44100);
    }
    float mix = bus.samples[2030] + .13f;
    if (bus.mix(mix, 1015, 0) != mix)
        return 1;
    bus.duck = 17640;
    for (int t = 0; t < 2000; t++)
        bus.tick();
    if (std::abs(bus.mix(mix, 1015, 0) - .13f) > .0001f)
        return 2;
    bus.duck = 0;
    for (int t = 0; t < 4000; t++)
        bus.tick();
    if (std::abs(bus.mix(mix, 1015, 0) - mix) > .001f)
        return 3;
    bus.bend = .12f;
    int crossings = 0;
    float last = 0;
    for (int t = 0; t < 44100; t++) {
        bus.tick();
        float v = bus.mix(bus.samples[2 * t], t, 0);
        if (!std::isfinite(v))
            return 4;
        if (t > 4000 && v > 0 && last <= 0)
            crossings++;
        last = v;
    }
    if (crossings < 430 || crossings > 475)
        return 5;
    ds::PadAudio pad;
    std::array<float, 2048> x{};
    pad.left = .13f;
    pad.right = .28f;
    ds::PadAudio::vibrate(&pad, reinterpret_cast<Uint8 *>(x.data()), sizeof(x));
    float energy = 0;
    for (int i = 0; i < 2048; i += 4) {
        if (x[i] || x[i + 1])
            return 6;
        energy += std::abs(x[i + 2]) + std::abs(x[i + 3]);
    }
    if (energy < 1)
        return 7;
    if (ds::controllerEndpoint("USB Headset") || ds::controllerEndpoint("Microfone Realtek"))
        return 8;
    if (!ds::controllerEndpoint("Microphone (DualSense Wireless Controller)"))
        return 9;
    return 0;
}
