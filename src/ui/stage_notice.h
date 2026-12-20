#pragma once
#include <cstdint>
#include <string>

// Include after ui.h. Keep the F8 notice local to the current play session.
// It never owns the global toast or its timeout, even when the song is paused.
namespace show {
class StageNotice {
    std::uint64_t began = 0, generation = 0;
    bool moving = false;

  public:
    static constexpr std::uint64_t duration = 2300;

    void announce(bool animated, std::uint64_t now, std::uint64_t run) {
        moving = animated;
        began = now;
        generation = run;
    }

    void draw(std::uint64_t now, std::uint64_t run) const {
        if (!generation || generation != run || now < began || now - began >= duration)
            return;

        // Replace the lower strip of the logo, clear of the duel's side card.
        box(1272, 95, 310, 52, alpha(black, 245));
        txt(moving ? "PALCO ANIMADO" : "PALCO ESTÁTICO", 1427, 121, 26, cyan, true, 286);
    }
};
} // namespace show
