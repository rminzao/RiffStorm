// Compile the actual highway without creating a renderer. Only the shield
// silhouettes and the physical receptor captions are observed.
#include "../src/battle/guard_preview.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace std;
using rhythm::Note;
struct C {
    int r, g, b, a = 255;
    bool operator==(const C &) const = default;
};
struct Point {
    float x, y;
};
struct Shape {
    vector<Point> vertices;
    C color;
};
struct Song {
    int bpm = 120;
    string artist, title;
} song;
struct Game : rhythm::Session {
    C tint{};
    string msg;
} game;
struct Sound {
    int duration() const { return 82000; }
} sound;
struct SDL_Rect {
    int x, y, w, h;
};
bool pad;
int setArt;
const string keyName[]{"L2", "L1", "R1", "R2", "X"}, diffName[5]{};
constexpr C black{12, 11, 12}, white{255, 241, 208}, cyan{0, 232, 248}, yellow{255, 205, 0}, red{255, 66, 68},
    dim{}, paint[5]{}, levelColor[5]{};
C alpha(C c, int a) {
    c.a = a;
    return c;
}
C shade(C c, float) {
    return c;
}
constexpr auto ignoreDraw = [](auto...) {};
constexpr auto oval = ignoreDraw, glow = ignoreDraw, stroke = ignoreDraw, box = ignoreDraw, blit = ignoreDraw,
               outline = ignoreDraw, tape = ignoreDraw, small = ignoreDraw;
namespace fx {
constexpr auto burst = ignoreDraw, discharge = ignoreDraw;
}
namespace show {
constexpr auto draw = ignoreDraw;
}
bool canSkipIntro(int) {
    return false;
}
string upper(const string &s) {
    return s;
}
string fmt(int) {
    return {};
}
string scrollLabel(int) {
    return {};
}

vector<Shape> layers;
vector<string> buttons;
void poly(const vector<Point> &points, C c) {
    if (points.size() == 6 && c.a)
        layers.push_back({points, c});
}
void txt(const string &text, float, float y, int, C, bool = false, float = 1600) {
    if (y == 822)
        buttons.push_back(text);
}
} // namespace

#include "../src/ui/highway.h"

namespace {
using namespace battle;
using J = rhythm::Judgement;
constexpr Side player = Side::Player, jo = Side::Rival;
int frames = 0, shields = 0, returns = 0;
float minRail = 1000, minWidth = 1000, minHeight = 1000;
void check(bool ok, const char *message) {
    if (!ok)
        throw runtime_error(message);
}

rhythm::Chart phrase(int level, int base) {
    return {{base + 10000, 0, 0},
            {base + 10500, 1, 0},
            {base + (level ? 12000 : 11500), 2, 0},
            {base + 12500, 1, 0},
            {base + 13500, 0, 0}};
}

Duel armed(int base, Power power, bool charge = true) {
    const int level = game.level;
    Duel duel({level, 0, true}, {level, 100, true}, 2);
    for (int bar = 0; bar < 4; ++bar)
        for (int t : {0, 250, 500, 750, 1500, 1750}) {
            if ((t == 250 && !level) || (t == 750 && level < 3) || (t == 1750 && level < 4))
                continue;
            for (auto side : {jo, player})
                if (side != player || charge)
                    check(duel.judge(side, base + 2000 * bar + t, J::Perfect), "Charge");
        }
    check(duel.advance(base + 8000), "Arm time");
    if (power != Power::None)
        check(duel.attack(base == 16000 ? jo : player, power), "Arm power");
    return duel;
}

// Index by lane, because each pickup reuses a colour from the actual guard.
array<int, 5> render(int now, const optional<GuardPreview> &guard = nullopt, int lead = 0) {
    ++frames;
    layers.clear();
    buttons.clear();
    highway(now, song, lead, .5f, nullopt, false, -1, guard);
    check(int(buttons.size()) == game.lanes, "Lost a receptor");
    for (int l = 0; l < game.lanes; ++l) {
        const int key = game.receptorButton(l, now);
        check(buttons[l] == (pad ? keyName[key] : string(1, "ASDFG"[key])), "Changed physical controls");
    }

    array<int, 5> result{};
    for (size_t k = 0; k < layers.size();) {
        check(guard && guard->defender == player, "Non-player shield");
        const auto &polygon = layers[k].vertices;
        const auto top = polygon[0], bottom = polygon[3];
        const float cy = (top.y + bottom.y) / 2;
        const int lane = int(lround((top.x - 800) / fretWidth(cy))) + 2;
        check(lane >= 0 && lane < game.lanes && !result[lane], "Shield lane");
        const auto it =
            find_if(guard->notes.begin(), guard->notes.end(), [&](auto n) { return n.l == lane; });
        check(it != guard->notes.end(), "Mark outside defender's phrase");
        const float y = atY(float(it->t - now - lead));
        check(abs(top.x - laneX(lane, cy)) < .01f && bottom.y <= hitY - 34 && top.y > skyline &&
                  bottom.y < y - fretWidth(y) * .16f &&
                  (bottom.y >= y - fretWidth(y) * .16f - 5 || bottom.y == hitY - 34),
              "Shield covered a head, fret or unrelated pickup");
        for (float scale : {1.f, .8f}) {
            const float w = (polygon[1].x - polygon[5].x) * scale;
            const float h = (bottom.y - top.y) * scale;
            minWidth = min(minWidth, w);
            minHeight = min(minHeight, h);
            check(w >= 14 && h >= 17 && (hitY - bottom.y) * scale >= 27, "Scaled shield");
            for (auto p : polygon) {
                const float edge = min(p.x - laneX(-.5f, p.y), laneX(4.5f, p.y) - p.x);
                minRail = min(minRail, (edge - 10.5f) * scale);
                check((edge - 10.5f) * scale >= 1.f && p.x > laneX(lane - .5f, p.y) &&
                          p.x < laneX(lane + .5f, p.y),
                      "Shield crossed the bright rail or an adjacent lane");
            }
        }
        const bool reverse = guard->canReverse && *it == guard->notes.back();
        const C colors[]{black, cyan, black, white, black};
        for (int i = 0; i < (reverse ? 5 : 3); ++i, ++k) {
            check(k < layers.size() && alpha(layers[k].color, 255) == colors[i], "Wrong shield rings");
            if (i)
                check(layers[k].vertices[0].y >= layers[k - 1].vertices[0].y + 1.99f, "Merged rings");
        }
        ++shields;
        returns += reverse;
        result[lane] = reverse ? 2 : 1;
    }
    return result;
}

void cases(int level, bool assist, bool failedCut, bool miss, bool reverse, bool charge) {
    game.reset(phrase(level, 16000), level, 0, false, assist);
    const GuardPlans guards(game.notes, level, Arrangement::Rehearsal);
    auto d = armed(16000, Power::Invert, charge);
    d.setReturn(reverse);
    CutAttempt cut(planCut(game.notes, level, 0, Arrangement::Rehearsal, assist).value());
    auto view = [&] { return guardPreview(d, guards, &cut, assist, game.state); };
    if (failedCut)
        check(cut.reserve(d), "Reserve");
    check(d.advance(26000), "First pickup");
    d.pause();
    check(!view() && render(d.time(), view()) == array<int, 5>{}, "Pause");
    d.resume();
    for (int t : {26000, 26500}) {
        check(d.advance(t), "Pickup time");
        const auto marks = render(t, view());
        check(!marks[0] && !marks[1] && (!failedCut || !view()), "Cut shown as guard");
    }
    if (failedCut) {
        const auto receipt = cut.advance(cut.plan().expiresAt);
        check(receipt && !receipt->interrupted() && d.advance(receipt->at) &&
                  d.settleCut(player, receipt->at, CutResult::Failed) && d.view(player).charges == 1,
              "A failed cut must spend one of two charges");
    }
    for (int j = 2; j < 5; ++j) {
        const auto n = game.notes[j];
        check(d.advance(n.t), "Guard clock");
        // With two hits already banked the last pick matters only for a return.
        const bool guaranteed = j == 4 && !miss;
        const int rings = !guaranteed ? 1 : charge && reverse && !failedCut ? 2 : 0;
        check(render(n.t, view())[n.l] == rings, "Wrong ring at target");
        rhythm::Keys keys{};
        if (miss && j == 2) {
            const int at = n.t + game.window() + 1;
            game.step(at, keys);
            check(d.advance(at) && d.judge(player, n.t, J::Passed) && game.state[j] == 2, "Missed guard");
            check(!render(at, view(), -game.window())[n.l], "A passed note was marked");
        } else {
            keys[n.l] = true;
            game.step(n.t, keys);
            check(d.judge(player, n.t, J::Perfect) && game.state[j] == 1, "Defence hit");
            check(!render(n.t, view())[n.l], "Already awarded a hit");
            game.step(n.t + 1, {});
        }
    }
    check(d.advance(30000) && !view(), "Closed guard");
}

void exclusions(int level) {
    game.reset(phrase(level, 16000), level);
    auto d = armed(16000, Power::Invert);
    CutAttempt cut(planCut(game.notes, level, 0, Arrangement::Rehearsal).value());
    check(cut.reserve(d) && d.advance(26500), "Cut setup");
    const array batch{GroupResult{player, 26000, 26000, J::Perfect, false},
                      GroupResult{player, 26500, 26500, J::Good, false}};
    const auto receipt = cut.advance(26500, batch);
    check(receipt && receipt->interrupted() && d.settleCut(player, 26500, CutResult::Interrupted) &&
              d.advance(28500) && !guardPreview(d, game.notes, level, &cut),
          "Interrupted shield");
    for (auto power : {Power::None, Power::Improv}) {
        auto clear = armed(16000, power);
        check(clear.advance(28500) && !guardPreview(clear, game.notes, level) &&
                  render(28500, guardPreview(clear, game.notes, level)) == array<int, 5>{},
              "Non-hostile power");
    }
    game.reset(phrase(level, 0), level);
    Duel intro({level}, {level}, 2);
    check(intro.advance(12500) && !guardPreview(intro, game.notes, level) &&
              render(12500, guardPreview(intro, game.notes, level)) == array<int, 5>{},
          "Intro taught a live guard");
    game.reset(phrase(level, 48000), level);
    auto enemy = armed(48000, Power::Riff);
    check(enemy.advance(60500), "Enemy clock");
    const auto other = guardPreview(enemy, game.notes, level);
    check(other && other->defender == jo && render(60500, other) == array<int, 5>{}, "Jô's defence leaked");

    game.reset(phrase(level, 16000), level);
    auto normal = armed(16000, Power::Shake);
    // One defended pick keeps the block possible on the final note.
    check(normal.judge(player, game.notes[2].t, J::Good) && normal.advance(29500), "Label clock");
    const auto guard = guardPreview(normal, game.notes, level);
    check(guard && render(29500) == array<int, 5>{}, "Default play");
    game.mirror(29000, 30000, 1);
    check(render(29500, guard) == array<int, 5>{}, "Mirror badge conflict");
    game.reset(phrase(level, 16000), level);
    for (auto technique : {rhythm::Technique::Hammer, rhythm::Technique::Pull}) {
        game.notes.back().technique = technique;
        check(render(29500, guard) == array<int, 5>{}, "Overlapped a legato chevron");
    }
}

// Hold the public plan fixed while sweeping the projection. Eligibility and
// the three changing judgements are covered separately in cases().
void projection(int level) {
    for (int speed : {50, rhythm::rules[level].scroll, 300}) {
        game.reset(phrase(level, 16000), level, speed);
        auto d = armed(16000, Power::Riff);
        check(d.advance(26000), "Projection clock");
        const auto guard = guardPreview(d, game.notes, level);
        check(guard && guard->canReverse, "Missing return");
        for (int lead : {-300, 0, 300})
            for (int t = 26000; t < 30000; t += 23)
                render(t, guard, lead);
    }
}
} // namespace

int main() try {
    for (bool controller : {false, true}) {
        pad = controller;
        for (int level = 0; level < rhythm::levels; ++level) {
            for (bool assist : {false, true}) {
                cases(level, assist, false, false, true, true);
                cases(level, assist, false, true, true, true);
                cases(level, assist, false, false, false, true);
                cases(level, assist, false, false, true, false);
                cases(level, assist, true, false, true, true);
            }
            exclusions(level);
            projection(level);
        }
    }
    cout << frames << " highway probes, " << shields << " shields, " << returns
         << " double rims, min 720p bounds " << minWidth << 'x' << minHeight << ", rail +" << minRail << '\n';
    return 0;
} catch (const exception &e) {
    cerr << e.what() << '\n';
    return 1;
}
