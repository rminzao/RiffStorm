#pragma once
#include "partida.h"
#include "../input/dualsense.h"
#include "../input/pad_audio.h"

namespace performance {
using namespace ds;
inline Flags options = defaults;
inline Pad device;
inline PadAudio audio;
inline Show show;
inline float whammyAmount = 0;
inline bool engaged = false;
inline int hitAt = -5000, lastVoice = -5000, voiceMs = 0, lastPulse = 0;
inline Uint64 lastRead = 0;

void stop() {
    if (!engaged)
        return;
    if (pad && !audio.motors && SDL_GameControllerHasRumble(pad))
        SDL_GameControllerRumble(pad, 0, 0, 0);
    device.release(pad);
    audio.stop();
    whammyAmount = 0;
    sound.whammy(0);
    lastRead = 0;
    voiceMs = lastPulse = 0;
    engaged = false;
}
void start(bool vibration) {
    stop();
    if (!pad || testing)
        return;
    engaged = true;
    device.connect(pad, options);
    if (dual(pad)) {
        if (options[Mic])
            audio.mic = audio.open(true);
        if (options[Haptics] && vibration)
            audio.motors = audio.open(false);
    }
    if (options[Mic] && !audio.mic)
        toast("Microfone do controle indisponível.", 3200);
    else if (options[Haptics] && vibration && !audio.motors)
        toast("Saída tátil USB indisponível. Usando vibração convencional.", 3100);
}
void reset() {
    stop();
    show = {};
    hitAt = lastVoice = -5000;
}

void update(int t, int hits, int bpm, bool vibration, bool extraHit = false) {
    if (!pad || testing) {
        stop();
        return;
    }
    if (!engaged || SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) != device.id)
        start(vibration);
    const auto now = ticks();
    int ms = lastRead ? int(now - lastRead) : 0;
    lastRead = now;
    bool lifted = device.read(pad, ms);
    bool sustain = std::any_of(game.end, game.end + 5, [t](int e) { return e > t && e >= 0; });
    const int attacks = game.hits - hits + int(extraHit);
    if (attacks > 0)
        hitAt = t;
    if (options[Tilt] && lifted && t >= 0)
        game.activate(t);

    float bend = options[Whammy] && sustain ? device.motion.bend() : 0.f;
    whammyAmount = bend;
    sound.whammy(bend);
    // Keep only instantaneous loudness. A short shout must be followed by silence to rearm.
    bool voice = false;
    if (audio.mic && audio.level.load() > .18f) {
        voiceMs += std::min(ms, 50);
        if (voiceMs >= 165 && voiceMs < 1000 && t - lastVoice >= 4000 && t >= 0) {
            voice = true;
            voiceMs = 2000;
            lastVoice = t;
            sound.cheer();
        }
    } else
        voiceMs = 0;
    if (options[Showman] && !game.practice &&
        show.update(t, ms, lifted, device.motion.speed, sustain, bend, hitAt, 60000 / bpm, voice))
        sound.cheer();

    int rgb = t < game.boost     ? 0x00c8ff
              : game.hp <= 22    ? ((t / 230) % 2 ? 0xea0612 : 0x4e0000)
              : game.combo >= 30 ? 0xffac00
              : game.combo >= 10 ? 0x17db69
                                 : 0x273aa0;
    int hold = (game.end[0] > t && game.end[0] >= 0 ? 1 : 0) | (game.end[3] > t && game.end[3] >= 0 ? 2 : 0);
    int lights = t < game.boost ? 5 : (game.power + 19) / 20;
    device.write(pad, rgb, options[Triggers] ? hold : -1, options[Player] ? lights : -1);
    if (!vibration)
        return;
    float heart = options[Heart] ? heartbeat(t, game.hp) : 0;
    int pulse = int(heart * 10);
    if (audio.motors) {
        // Estimate music and stem energy without touching the audio callback's position.
        float music = 0, guitar = 0;
        if (t >= 0) {
            size_t first = size_t(t * 44.1) * 2;
            for (size_t k = first; k < first + 1024 && k < sound.data.size(); k += 8) {
                music += std::abs(sound.data[k]);
                if (k < sound.guitar.samples.size())
                    guitar += std::abs(sound.guitar.samples[k]);
            }
        }
        float pick = std::clamp(1 - (t - hitAt) / 90.f, 0.f, 1.f);
        audio.left = std::min(.29f, music * .002f + heart * .22f + pick * .08f);
        audio.right = std::min(.29f, guitar * .0035f + pick * .21f + (sustain ? .035f : 0.f));
    } else if (attacks > 0 || (pulse && pulse != lastPulse)) {
        int strength = std::min(3, attacks);
        SDL_GameControllerRumble(pad, Uint16(5000 * strength + 15500 * heart),
                                 Uint16(8500 * strength + 4400 * heart), pulse ? 60 : 43);
    }
    lastPulse = pulse;
}
} // namespace performance
