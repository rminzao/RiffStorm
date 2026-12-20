#pragma once
#include "../rhythm/session.h"
#include <SDL.h>

namespace input {
inline constexpr SDL_Scancode keys[] = {SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F,
                                        SDL_SCANCODE_G};
inline constexpr int trigger = 7400;

inline int age(Uint32 now, Uint32 event) {
    // SDL timestamps wrap every 49 days. A future stamp has no measurable age.
    auto delta = now - event;
    return delta > 0x7fffffffU ? 0 : int(delta);
}

inline rhythm::Keys keyboard() {
    auto state = SDL_GetKeyboardState(nullptr);
    return {bool(state[keys[0]]), bool(state[keys[1]]), bool(state[keys[2]]), bool(state[keys[3]]),
            bool(state[keys[4]])};
}

inline rhythm::Keys controller(SDL_GameController *pad) {
    if (!pad)
        return {};
    return {SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > trigger,
            bool(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)),
            bool(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)),
            SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > trigger,
            bool(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A))};
}

struct LaneEvents {
    struct Change {
        Uint32 stamp;
        rhythm::Keys snapshot;
        bool press = false; // A replay snapshot without a known edge is a boundary.
    };
    std::vector<Change> pending;
    rhythm::Keys keyboardHeld{}, padHeld{};
    int last = -10000;

    rhythm::Keys merged() const {
        auto out = keyboardHeld;
        for (int l = 0; l < rhythm::laneCount; ++l)
            out[l] = out[l] || padHeld[l];
        return out;
    }

    rhythm::Keys reset(SDL_GameController *pad) {
        pending.clear();
        last = -10000;
        keyboardHeld = keyboard();
        padHeld = controller(pad);
        return merged();
    }

    void push(const SDL_Event &e, SDL_JoystickID active) {
        auto before = merged();
        if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
            if (e.key.repeat)
                return;
            for (int l = 0; l < rhythm::laneCount; ++l)
                if (e.key.keysym.scancode == keys[l])
                    keyboardHeld[l] = e.type == SDL_KEYDOWN;
        } else if (active >= 0 && e.type == SDL_CONTROLLERAXISMOTION && e.caxis.which == active) {
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT)
                padHeld[0] = e.caxis.value > trigger;
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT)
                padHeld[3] = e.caxis.value > trigger;
        } else if (active >= 0 && (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_CONTROLLERBUTTONUP) &&
                   e.cbutton.which == active) {
            bool pressed = e.type == SDL_CONTROLLERBUTTONDOWN;
            switch (e.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                padHeld[1] = pressed;
                break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                padHeld[2] = pressed;
                break;
            case SDL_CONTROLLER_BUTTON_A:
                padHeld[4] = pressed;
                break;
            }
        }
        const auto after = merged();
        // One SDL event changes at most one logical lane. Only adjacent
        // presses may form a chord. A release must reach the legato judge.
        for (int lane = 0; lane < rhythm::laneCount; ++lane) {
            if (before[lane] == after[lane])
                continue;
            const bool press = after[lane];
            if (press && !pending.empty() && pending.back().press &&
                pending.back().stamp == e.common.timestamp && pending.back().snapshot == before)
                pending.back().snapshot = after;
            else
                pending.push_back({e.common.timestamp, after, press});
            break;
        }
    }

    template <class Game>
    void advance(Game &game, int songMs, Uint32 now, rhythm::Keys kb, rhythm::Keys buttons,
                 int ratePercent = 100) {
        for (const auto &e : pending) {
            last = std::max(last, songMs - std::min(10000, age(now, e.stamp)) * ratePercent / 100);
            game.step(last, e.snapshot);
        }
        pending.clear();
        keyboardHeld = kb;
        padHeld = buttons;
        last = std::max(songMs, last);
        game.step(last, merged());
    }
};
} // namespace input
