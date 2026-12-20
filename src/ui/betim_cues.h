#pragma once
#include "../stage/betim_sequence.h"
#include <array>
#include <string>
#include <string_view>

// Include after ui.h. The host only draws this during Play in the career
// rehearsal, after the HUD and after the negative audio preroll has elapsed.
namespace betimui {
struct CueBox {
    int x, y, w, h;
    constexpr int center() const { return x + w / 2; }
    bool operator==(const CueBox &) const = default;
};

struct HighwayCue {
    // Right of the highway and its prompts, above the performance gauge.
    static constexpr CueBox bounds{1226, 474, 356, 84};
    static constexpr std::array<std::string_view, 4> beats{"1", "2", "VAZIO", "4"};
    std::string_view heading, line;
    int activeBeat = -1, underline = 0;

    static constexpr CueBox beatBox(int i) { return {bounds.x + 12 + 84 * i, bounds.y + 35, 80, 38}; }
    bool visible() const { return !heading.empty(); }
    bool operator==(const HighwayCue &) const = default;
};

inline HighwayCue highwayCue(const riffstorm::stage::betim::Sequence &take, bool animated) {
    using namespace riffstorm::stage::betim;
    if (take.route().mode != Mode::Career || !take.playing())
        return {};
    const auto frame = take.frame();
    if (frame.shot == "BET-07")
        return {"NO CANTO DO PALCO", "Lia solta o ar e baixa os ombros."};
    if (frame.shot != "BET-05")
        return {};

    HighwayCue cue;
    switch (frame.count) {
    case Count::One:
        cue.activeBeat = 0;
        break;
    case Count::Two:
        cue.activeBeat = 1;
        break;
    case Count::Rest:
        cue.activeBeat = 2;
        break;
    case Count::Four:
        cue.activeBeat = 3;
        break;
    case Count::None:
        return {};
    }
    cue.heading = "NINA   /   CONTAGEM";
    // Highlight the current beat even in static mode. Only a thin line
    // follows the 120 BPM beat, always using the same paused song clock.
    if (animated)
        cue.underline = HighwayCue::beatBox(cue.activeBeat).w * (take.songMs() % 500) / 500;
    return cue;
}

inline void drawCue(const HighwayCue &cue) {
    if (!cue.visible())
        return;
    const auto r = HighwayCue::bounds;
    box(r.x, r.y, r.w, r.h, alpha(black, 232));
    txt(std::string(cue.heading), r.center(), r.y + 18, 23, cyan, true, r.w - 24);
    if (!cue.line.empty()) {
        small(std::string(cue.line), r.center(), r.y + 54, 18, white, true, r.w - 24);
        return;
    }
    for (int i = 0; i < int(HighwayCue::beats.size()); ++i) {
        const auto b = HighwayCue::beatBox(i);
        const bool current = i == cue.activeBeat;
        if (current) {
            box(b.x, b.y, b.w, b.h, yellow);
            if (cue.underline)
                box(b.x, b.y + b.h + 3, cue.underline, 3, cyan);
        }
        txt(std::string(HighwayCue::beats[i]), b.center(), b.y + b.h / 2, i == 2 ? 21 : 27,
            current ? black : white, true, b.w - 8);
    }
}
} // namespace betimui
