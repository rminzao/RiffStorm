// Exercise the career layout with both real drawing routines, no SDL.
#include "../src/ui/betim_count.h"
#include "../src/battle/cues.h"
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {
using std::clamp;
using std::string;
using std::to_string;
enum C { white, black, dim, red, yellow, cyan };
constexpr C paint[]{red, white, yellow, cyan, dim};
constexpr float skyline = 207, hitY = 754;
bool pad = false;
float laneX(float, float) {
    return 0;
}
C shade(C c, float) {
    return c;
}
C alpha(C c, int) {
    return c;
}
void stroke(double, double, double, double, double, C) {
}
void oval(double, double, double, double, C) {
}
void outline(double, double, double, double, C) {
}
void tape(int, int, int, int) {
}
void chip(int, int, int, int, const string &, bool, int) {
}

bool masksSticks = false;
std::vector<string> labels;
void box(double x, double y, double w, double h, C) {
    // Conservative bounds of both raised sticks in bateria.png cell 6.
    masksSticks |= x < 893 && x + w > 711 && y < 85 && y + h > 23;
}
void txt(const string &s, int, int, int, C, bool, int = 1600, bool = true) {
    labels.push_back(s);
}
void small(const string &s, int x, int y, int size, C c, bool center, int limit) {
    txt(s, x, y, size, c, center, limit);
}
bool shows(std::string_view prefix) {
    return std::ranges::any_of(labels, [&](const string &s) { return s.starts_with(prefix); });
}
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
} // namespace

#include "../src/ui/betim_cues.h"
#include "../src/ui/duel_hud.h"

int main() try {
    using namespace riffstorm::stage::betim;
    Sequence scene({Mode::Career});
    battle::Duel duel;
    check(scene.skip() && scene.choose(Reply::Promise) && scene.skip() && scene.start(), "Stage entry");
    int frames = 0;
    for (int ms : {0, 499, 500, 999, 1000, 1499, 1500, 1999, 2000, 6999, 7000, 15999, 16000}) {
        check(scene.track(ms) && duel.advance(ms), "Clocks");
        for (bool animated : {false, true}) {
            const auto layout = betimui::countPresentation(scene.frame().count, animated);
            const auto caption = betimui::highwayCue(scene, animated);
            labels.clear();
            masksSticks = false;
            if (layout.showDuelHud)
                showduel::drawDuelHud(duel, battle::Power::Shake, 55, 55);
            betimui::drawCue(caption);
            check(shows("VOCÊ") == (!animated || ms >= 2000), "Score returned at the wrong beat");
            check(layout.drumRest == (animated && ms >= 1000 && ms < 1500) &&
                      (!layout.drumRest || !masksSticks),
                  "Hidden or mistimed sticks");
            check(shows("NINA") == (ms < 2000) && (animated || !caption.underline), "Missing static count");
            if (ms == 1000 || ms == 1499)
                check(caption.activeBeat == 2 && shows("VAZIO"), "Missed rest after F8");
            check(shows("ESCUDO") == (ms < 7000 && layout.showDuelHud) &&
                      shows("INVERSÃO") == (ms >= 7000 && ms < 16000),
                  "Guide handoff");
            ++frames;
        }
    }
    const auto freePlay = betimui::countPresentation(Count::None, true);
    check(freePlay.showDuelHud && !freePlay.drumRest, "Free duel lost HUD");
    std::cout << "Betim count HUD: " << frames << " layouts OK\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
