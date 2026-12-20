#include "guitar.h"
#include "../src/input/pad_audio.h"
#include <array>

int main() {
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
