#pragma once
#include <SDL.h>
#include <atomic>
#include <cmath>
#include <string>
#include <algorithm>

namespace ds {
// Only dedicated controller endpoints. Never open the default mic or PC speakers.
inline bool controllerEndpoint(const char *name) {
    if (!name)
        return false;
    std::string text = name;
    for (auto &ch : text)
        ch = char(SDL_tolower((unsigned char)ch));
    return text.find("dualsense") != std::string::npos ||
           text.find("wireless controller") != std::string::npos ||
           text.find("controle sem fio") != std::string::npos;
}

struct PadAudio {
    SDL_AudioDeviceID mic = 0, motors = 0;
    std::atomic<float> level{0}, left{0}, right{0};
    float phase = 0, ampL = 0, ampR = 0;
    static void SDLCALL capture(void *context, Uint8 *buffer, int len) {
        auto &self = *static_cast<PadAudio *>(context);
        const float *p = reinterpret_cast<float *>(buffer);
        int n = len / int(sizeof(float));
        float rms = 0;
        for (int k = 0; k < n; k++)
            rms += p[k] * p[k];
        self.level.store(std::sqrt(rms / std::max(1, n)), std::memory_order_relaxed);
    }
    static void SDLCALL vibrate(void *context, Uint8 *buffer, int len) {
        auto &self = *static_cast<PadAudio *>(context);
        auto *out = reinterpret_cast<float *>(buffer);
        float l = self.left.load(), r = self.right.load();
        for (int i = 0; i < len / int(4 * sizeof(float)); ++i) {
            self.ampL += (l - self.ampL) * .008f;
            self.ampR += (r - self.ampR) * .008f;
            out[4 * i] = out[4 * i + 1] = 0;
            out[4 * i + 2] = self.ampL * std::sin(self.phase);
            out[4 * i + 3] = self.ampR * std::sin(self.phase * 2);
            self.phase += 6.28318531f * 72 / 48000;
            if (self.phase > 6.28318531f)
                self.phase -= 6.28318531f;
        }
    }
    SDL_AudioDeviceID open(bool recording) {
        for (int i = 0; i < SDL_GetNumAudioDevices(recording); ++i) {
            auto name = SDL_GetAudioDeviceName(i, recording);
            if (!controllerEndpoint(name))
                continue;
            SDL_AudioSpec native{};
            if (!recording && (SDL_GetAudioDeviceSpec(i, 0, &native) != 0 || native.channels != 4))
                continue;
            SDL_AudioSpec wanted{}, got{};
            wanted.freq = 48000;
            wanted.channels = recording ? 1 : 4;
            wanted.format = AUDIO_F32SYS;
            wanted.samples = 512;
            wanted.callback = recording ? capture : vibrate;
            wanted.userdata = this;
            auto id = SDL_OpenAudioDevice(name, recording, &wanted, &got, 0);
            if (id) {
                SDL_PauseAudioDevice(id, 0);
                return id;
            }
        }
        return 0;
    }
    void stop() {
        if (mic)
            SDL_CloseAudioDevice(mic);
        if (motors)
            SDL_CloseAudioDevice(motors);
        motors = mic = 0;
        left = right = level = 0;
        ampL = ampR = phase = 0;
    }
};
} // namespace ds
