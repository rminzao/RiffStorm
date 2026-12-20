#pragma once
#include <SDL.h>

namespace input {
// A controller scan may attach a replacement in the same event. Match the ID
// the player had, and ignore the rest of the queue on an automatic pause.
struct Focus {
    bool away = false;
    bool ignoreBatch = false;
    void nextBatch() { ignoreBatch = false; }

    bool interrupted(const SDL_Event &e, SDL_JoystickID prior) {
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
            // The mouse click used to activate the window is not a menu choice.
            ignoreBatch |= away;
            away = false;
        }
        const bool lost = e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST;
        if (lost)
            away = true;
        return lost || (prior >= 0 && e.type == SDL_CONTROLLERDEVICEREMOVED && e.cdevice.which == prior);
    }
    bool dispatchCommon(const SDL_Event &e) const {
        return !suppressed() || e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED;
    }
    bool suppressed() const { return away || ignoreBatch; }
};
} // namespace input
