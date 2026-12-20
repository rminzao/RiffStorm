// Offline probes of the real draw calls, with the fonts and primitives from ui.h.
#include "../src/battle/cut_attempt.h"
#include "../src/battle/cues.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef small
#undef small
#endif
#pragma comment(lib, "gdi32.lib")
#endif

namespace {
int checks = 0, drawings = 0;
void check(bool condition, const char *what) {
    ++checks;
    if (!condition)
        throw std::runtime_error(what);
}
struct Extent {
    int w, h;
};
std::map<std::tuple<std::string, int, bool>, Extent> cache;
Extent measure(const std::string &s, int size, bool heavy) {
    const auto key = std::tuple{s, size, heavy};
    if (auto found = cache.find(key); found != cache.end())
        return found->second;
    Extent result{0, size};
#ifdef _WIN32
    const auto n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, nullptr, 0);
    check(n > 1, "Invalid label");
    std::wstring wide(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, wide.data(), n);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-size * 2, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE e{};
    const bool ok = font && old && GetTextExtentPoint32W(dc, wide.c_str(), n - 1, &e);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    check(ok, "GDI text measurement");
    result = {int((e.cx + size + 1) / 2), int((e.cy + 5) / 2)};
#endif
    cache.emplace(key, result);
    return result;
}

using std::clamp;
using std::string;
using std::to_string;
enum C { white, black, yellow, cyan, red, dim };
constexpr C paint[]{red, white, yellow, cyan, white};
constexpr float skyline = 207, hitY = 754;
float laneX(float i, float y) {
    return 800 + (i - 2) * (34 + .202f * (y - skyline));
}
bool pad = false;
C shade(C c, float) {
    return c;
}
C alpha(C c, int) {
    return c;
}
void tape(int, int, int, int) {
}
void oval(float, float, float, float, C) {
}
void chip(int, int, int, int, const string &, bool, int) {
}

struct Rect {
    int left, top, right, bottom;
    bool overlaps(const Rect &r) const {
        return left < r.right && top < r.bottom && r.left < right && r.top < bottom;
    }
};
struct Label {
    string text;
    Rect bounds;
};
std::vector<Label> labels;
std::vector<Rect> marks;
int canvasWidth = 1600, shields = 0, mirror = 0, edges = 0, cards = 0, minGap = 1600, minSize = 100,
    probes = 0;
int scaled(double x) {
    return int(std::lround(x * canvasWidth / 1600));
}
Rect project(double x, double y, double w, double h) {
    return {scaled(x), scaled(y), scaled(x + w), scaled(y + h)};
}
void box(double x, double y, double w, double h, C) {
    if (y == 140 && w == 48 && h == 35)
        ++mirror;
    if (x != 1170)
        return;
    check(++cards == 1 && y == 166 && w == 412 && h == 160, "Duplicate or displaced side card");
    const auto r = project(x, y, w, h);
    const int gap = r.left - scaled(1136);
    minGap = std::min(gap, minGap);
    check(gap >= 27 && r.right <= canvasWidth && r.top > scaled(147) && r.bottom < scaled(474),
          "Side card overlaps the logo, HUD or captions");
    // Even the closest right rail and its full tremor stay to the left.
    check(laneX(4.5f, float(y + h)) + 25 < x, "Highway overlap");
}
void mark(Rect r) {
    for (const auto &label : labels)
        check(!r.overlaps(label.bounds), "Mark crossing text");
    marks.push_back(r);
}
void outline(double x, double y, double w, double h, C) {
    if (y == 148 && w == 24 && h == 20)
        ++shields;
    mark(project(x, y, w, h));
}
void stroke(double x, double y, double u, double v, double thick, C) {
    if (y >= skyline && v >= skyline) {
        ++edges;
        return;
    }
    mark(project(std::min(x, u) - thick / 2, std::min(y, v) - thick / 2, std::abs(x - u) + thick,
                 std::abs(y - v) + thick));
}
// The game measures at twice the logical font size. Scaling the resulting
// label bounds models the viewport, not a smaller font created by Windows.
void txt(const string &s, int x, int y, int size, C, bool center, int maxW = 1600, bool heavy = true) {
    const auto e = measure(s, size, heavy);
    const auto r = project(center ? x - e.w * .5 : x, y - e.h * .5, e.w, e.h);
    check(e.w <= maxW && scaled(size) >= 13, "Scaled or tiny text");
    const bool side = x >= 1170;
    if (side)
        minSize = std::min(minSize, scaled(size));
    check(r.left >= scaled(side ? 1170 : 464) && r.right <= scaled(side ? 1582 : 1136) &&
              r.top >= scaled(side ? 166 : 12) && r.bottom <= scaled(side ? 326 : 186),
          "Label escaped panel");
    for (const auto &other : labels)
        if (r.overlaps(other.bounds))
            throw std::runtime_error("Labels collide " + s + " / " + other.text);
    for (auto m : marks)
        if (r.overlaps(m))
            throw std::runtime_error("Mark overlaps " + s);
    labels.push_back({s, r});
}
void small(const string &s, int x, int y, int size, C c, bool center, int limit) {
    txt(s, x, y, size, c, center, limit, false);
}
bool has(std::string_view text) {
    return std::ranges::any_of(labels, [&](const Label &l) { return l.text == text; });
}
} // namespace
#include "../src/ui/duel_hud.h"
#include "../src/ui/cut_cues.h"
#include "../src/ui/steal_preview.h"

namespace {
using namespace battle;
using namespace showduel;
using J = rhythm::Judgement;
constexpr auto player = Side::Player, rival = Side::Rival;

// Project the real banners together after resolving the two physical picks.
void frame(const Duel &d, const CutAttempt &cut, bool expectCut, Power selected, int level) {
    const auto v = d.view(player);
    check(!cutCue(cut, d).visible(), "Cut must be opt-in");
    for (int canvas : {1600, 1280})
        for (bool controller : {false, true}) {
            pad = controller;
            const auto card = cutCue(cut, d, true, 0, controller);
            check(card.visible() == expectCut, "Wrong cut visibility");
            canvasWidth = canvas;
            labels.clear();
            marks.clear();
            shields = mirror = edges = cards = 0;
            const bool cutting = cut.state() == CutState::Reserved && cut.plan().defender == player;
            drawDuelHud(d, selected, 100, 17, d.canReverse(player), true, true, true, cutting);
            const auto receipt = stealCue(d.lastSteal(), d);
            const auto offer = stealPreviewCue(d, selected == Power::Steal);
            drawStealCue(receipt.visible() ? receipt : offer);
            drawCutCue(card);
            ++drawings;
            check(has("VOCÊ") && has("JÔ") && has("100") && has("17"), "Missing musician or HP");
            check(cards == int(expectCut || receipt.visible() || offer.visible()), "Missing side panel");
            check(shields == (v.phase == Phase::Guard && v.warning && !v.paused && !cutting ? 3 : 0),
                  "Three guard marks");
            if (cutting && v.phase == Phase::Guard)
                check(!has("DEFENDA") && !has("ACERTE 2 DE 3"), "Shield during a reserved cut");
            if (expectCut) {
                check(has(card.title) && has(card.status) && has(card.instruction) && has(card.detail),
                      "Lost text");
                if (cut.state() == CutState::Ready)
                    check(has(pad ? "TRIÂNGULO   /   1 CARGA EM RISCO" : "P   /   1 CARGA EM RISCO") &&
                              has("Só perde a carga se errar o corte."),
                          "Risk");
            }
            if (v.cut == CutResult::Interrupted) {
                check(!shields && !v.warning && !v.active && !mirror && !edges && !has("DEFENDA") &&
                          !has("JÔ DEFENDE") && !has("BOTÕES"),
                      "Cancelled attack still presents an effect or defense");
                ++probes;
            }
            if (v.cut == CutResult::Failed && v.phase == Phase::Guard)
                check(shields == 3 && has(v.target == player ? "SÓ BLOQUEIO   /   2 DE 3"
                                                             : "JÔ SÓ BLOQUEIA   /   2 DE 3"),
                      "Wrong defense after a failed cut");
            const bool mapped =
                v.power == Power::Invert && v.target == player && (v.phase == Phase::Preview || v.active);
            check(mirror == (mapped ? rhythm::rules[level].lanes : 0), "Wrong inversion labels");
            if (mapped)
                for (int lane = 0; lane < rhythm::rules[level].lanes; ++lane)
                    check(has(buttonLabel(d, player, lane, v.startsAt,
                                          pad ? Device::DualSense : Device::Keyboard)),
                          "Physical button missing");
            check(edges == (v.staticEdges ? 50 : v.edgePixels ? 2 : 0), "Tremor mode");
            check(d.view(player) == v, "HUD changed duel");
        }
}

enum class Path { Interrupted, Failed, Late };
void run(int level, bool assist, int round, Power power, Path path, int strength, bool reverse) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const int first = base + Duel::guardAt;
    const rhythm::Chart notes{{first, 0, 0},
                              {first + 500, 1, 0},
                              {base + (level ? 12000 : 11500), 0, 0},
                              {base + 12500, 1, 0},
                              {base + 13500, 2, 0}};
    const auto plan = planCut(notes, level, round, Arrangement::Rehearsal, assist).value();
    const bool mine = plan.defender == player;
    const Side attacking = mine ? rival : player;
    Duel d({level, 100, true}, {level, 100, true}, 2);
    CutAttempt cut(plan);
    d.setShake(strength);
    d.setReturn(reverse);
    // Earn both charges. A failed cut leaves a spare, so an erroneous
    // reversal cannot hide behind an empty wallet.
    for (int bar = 0; bar < 4; ++bar)
        for (int when : {0, 250, 500, 750, 1500, 1750}) {
            if ((when == 250 && !level) || (when == 750 && level < 3) || (when == 1750 && level < 4))
                continue;
            for (Side side : {player, rival})
                check(d.judge(side, base + bar * 2000 + when, J::Good), "Charging phrase");
        }
    check(d.advance(plan.armAt), "Arm clock");
    check(d.view(plan.defender).charges == 2, "Missing second charge");
    frame(d, cut, false, Power::Steal, level);
    check(d.attack(attacking, power), "Cannot arm");
    frame(d, cut, mine, power, level);
    d.pause();
    cut.pause();
    frame(d, cut, false, power, level);
    d.resume();
    cut.resume();

    const bool late = path == Path::Late;
    check(d.advance(plan.reserveUntil - int(!late)) && cut.reserve(d) == !late, "Reservation deadline");
    frame(d, cut, mine && !late, power, level);
    if (late) {
        (void)cut.advance(d.time());
        check(cut.state() == CutState::Expired, "Stale request");
    } else {
        const std::array a{GroupResult{plan.defender, first, first + 60, J::Good, false}};
        check(d.advance(first + 60) && !cut.advance(d.time(), a), "First hit cannot end the cut");
        frame(d, cut, mine, power, level);
        const bool ok = path == Path::Interrupted;
        const int end = ok ? first + 560 : plan.expiresAt;
        const std::array b{GroupResult{plan.defender, first + 500, end, J::Good, false}};
        check(d.advance(end), "Second hit clock");
        const auto receipt = ok ? cut.advance(end, b) : cut.advance(end);
        check(receipt && receipt->interrupted() == ok && cut.blockOnly() == !ok, "Terminal cut outcome");
        const auto outcome = receipt->interrupted() ? CutResult::Interrupted : CutResult::Failed;
        check(d.settleCut(receipt->defender, receipt->at, outcome) &&
                  d.view(plan.defender).charges == (ok ? 2 : 1) && d.view(player).cut == outcome,
              "Cut settlement");
        const auto card = cutCue(cut, d, true);
        check(card.title == (ok ? "CORTE CERTO" : "CORTE FALHOU") &&
                  card.status == (ok ? "2 DE 2 ACERTOS" : "1 CARGA GASTA"),
              "Wrong settlement text");
        frame(d, cut, true, power, level);
    }
    check(d.advance(plan.defenseAt - rhythm::hitWindow(level, assist)), "Defense start");
    frame(d, cut, false, power, level);
    if (path == Path::Interrupted) {
        for (int stamp : {base + Duel::previewAt, base + Duel::impactAt + 30}) {
            check(d.advance(stamp) && !d.mapping(plan.defender, base + Duel::impactAt).inverted,
                  "Stale inversion");
            frame(d, cut, false, power, level);
        }
        return;
    }
    // A failed cut leaves the ordinary block available. A late request
    // reserves nothing, so its three hits can still lead to a reversal.
    check(d.judge(plan.defender, plan.defenseAt, J::Good) && d.judge(plan.defender, base + 12500, J::Good),
          "Guard hits");
    check(d.judge(plan.defender, base + 13500, J::Perfect), "Return pick");
    check(d.advance(base + Duel::previewAt) && d.canReverse(player) == reverse,
          "Preview or reversal setting");
    const bool returned = late && (!mine || reverse);
    check(d.view(player).defense == (returned ? Defense::Reverse : Defense::Block), "Block or return");
    frame(d, cut, false, power, level);
    check(d.advance(base + Duel::impactAt + 30), "Impact");
    frame(d, cut, false, power, level);
}
} // namespace
int main() try {
    for (int level = 0; level < rhythm::levels; ++level)
        for (bool assist : {false, true})
            for (int round : {0, 1})
                for (Power power : {Power::Invert, Power::Shake, Power::Riff, Power::Difficulty,
                                    Power::String, Power::Steal})
                    for (Path path : {Path::Interrupted, Path::Failed, Path::Late})
                        for (int strength : {0, 100})
                            for (bool reverse : {false, true})
                                run(level, assist, round, power, path, strength, reverse);
    std::cout << "Cut HUD: " << drawings << " frames, " << checks << " checks, " << cache.size()
              << " GDI metrics, " << minGap << " px side gap, " << minSize << " px side font, " << probes
              << " frames with interrupted attack\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
