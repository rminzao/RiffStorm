#pragma once
#include "gesture.h"
#include <SDL.h>
#include <array>

namespace ds {
// Feature order is shared by the menu, the profile and the device layer.
enum Feature { Rgb, Tilt, Triggers, Haptics, Mic, Player, Showman, Whammy, Heart, Count };
using Flags = std::array<bool, Count>;
inline constexpr Flags defaults{true, true, false, false, false, true, true, true, true};
inline constexpr const char *keys[Count] = {"rgb",    "motion", "triggers", "haptic", "mic",
                                            "lights", "show",   "bend",     "pulse"};

inline std::array<Uint8, 47> effects(int triggers, int lights) {
    std::array<Uint8, 47> state{};
    if (triggers >= 0) {
        state[0] = 0x0c;
        // SDL PS5 effect payload. Independent light resistance while a trigger holds a note.
        for (int i = 0; i < 2; i++) {
            int start = i ? 21 : 10;
            bool held = (triggers & (i ? 1 : 2)) != 0;
            state[start] = held ? 0x01 : 0x05;
            if (held) {
                state[start + 1] = 28;
                state[start + 2] = 65;
            }
        }
    }
    if (lights >= 0) {
        state[1] = 0x10;
        state[43] = Uint8(0x20 | ((1 << std::clamp(lights, 0, 5)) - 1));
    }
    return state;
}

inline bool dual(SDL_GameController *p) {
    return p && SDL_GameControllerGetType(p) == SDL_CONTROLLER_TYPE_PS5 &&
           SDL_GameControllerGetVendor(p) == 0x054c;
}

struct Pad {
    SDL_JoystickID id = -1;
    int previousHold = -1, previousLights = -1, previousRgb = -1;
    bool hasAccel = false, hasGyro = false, hasLight = false, effectOK = true;
    Motion motion;
    void connect(SDL_GameController *p, const Flags &opt) {
        *this = {};
        if (!p)
            return;
        id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(p));
        hasLight = opt[Rgb] && SDL_GameControllerHasLED(p);
        if (opt[Tilt] || opt[Showman] || opt[Whammy]) {
            auto enable = [p](SDL_SensorType type) {
                return SDL_GameControllerHasSensor(p, type) &&
                       SDL_GameControllerSetSensorEnabled(p, type, SDL_TRUE) == 0;
            };
            hasAccel = enable(SDL_SENSOR_ACCEL);
            hasGyro = enable(SDL_SENSOR_GYRO);
        }
    }
    bool read(SDL_GameController *p, int ms) {
        float a[3]{}, g[3]{};
        if (!hasAccel || SDL_GameControllerGetSensorData(p, SDL_SENSOR_ACCEL, a, 3) != 0)
            return false;
        if (hasGyro)
            SDL_GameControllerGetSensorData(p, SDL_SENSOR_GYRO, g, 3);
        return motion.read(a[0], a[1], a[2], g[0], g[2], ms);
    }
    void write(SDL_GameController *p, int rgb, int hold, int level) {
        if (hasLight && rgb != previousRgb) {
            hasLight = SDL_GameControllerSetLED(p, Uint8(rgb >> 16), Uint8(rgb >> 8), Uint8(rgb)) == 0;
            previousRgb = rgb;
        }
        if (!dual(p) || !effectOK || (previousHold == hold && previousLights == level))
            return;
        auto out = effects(previousHold == hold ? -1 : hold, previousLights == level ? -1 : level);
        effectOK = SDL_GameControllerSendEffect(p, out.data(), int(out.size())) == 0;
        previousHold = hold;
        previousLights = level;
    }
    void release(SDL_GameController *p) {
        if (p && id != -1 && SDL_GameControllerGetAttached(p) &&
            SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(p)) == id) {
            if (hasAccel)
                SDL_GameControllerSetSensorEnabled(p, SDL_SENSOR_ACCEL, SDL_FALSE);
            if (hasGyro)
                SDL_GameControllerSetSensorEnabled(p, SDL_SENSOR_GYRO, SDL_FALSE);
            if (dual(p) && (previousHold >= 0 || previousLights >= 0)) {
                auto neutral = effects(previousHold >= 0 ? 0 : -1, previousLights >= 0 ? 1 : -1);
                SDL_GameControllerSendEffect(p, neutral.data(), int(neutral.size()));
            }
            if (hasLight && previousRgb >= 0)
                SDL_GameControllerSetLED(p, 0, 0, 64);
        }
        *this = {};
    }
};
} // namespace ds
