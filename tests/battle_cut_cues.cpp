// Offline probes of the real draw calls, with the fonts and palette from ui.h.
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

struct C {
    int r, g, b, a = 255;
};
constexpr C white{255, 241, 208}, black{12, 11, 12}, cyan{0, 232, 248}, yellow{255, 205, 0};
C alpha(C c, int a) {
    c.a = a;
    return c;
}

double luminance(C c) {
    auto linear = [](int v) {
        const auto s = v / 255.;
        return s <= .04045 ? s / 12.92 : std::pow((s + .055) / 1.055, 2.4);
    };
    return .2126 * linear(c.r) + .7152 * linear(c.g) + .0722 * linear(c.b);
}
struct Rect {
    int x, y, w, h;
};
std::vector<Rect> labels;
Rect panel{};
double background = 0, minText = 100, minMark = 100;
int boxes = 0, frames = 0, wireSegments = 0, symbols = 0;
void box(int x, int y, int w, int h, C c) {
    check(++boxes == 1 && x > 1136 && y > 147 && x + w <= 1582 && y + h < 474,
          "Logo, song, highway or caption overlap");
    panel = {x, y, w, h};
    // White behind the overlay is the least favourable stage for bright text.
    const auto blend = [&](int value) { return 255 - c.a * (255 - value) / 255; };
    background = luminance({blend(c.r), blend(c.g), blend(c.b)});
}
void inside(Rect r, C c, bool text = false) {
    check(boxes && r.x >= panel.x && r.y >= panel.y && r.x + r.w <= panel.x + panel.w &&
              r.y + r.h <= panel.y + panel.h,
          "Mark outside panel");
    auto &ratio = text ? minText : minMark;
    ratio = std::min(ratio, (luminance(c) + .05) / (background + .05));
    check(c.a == 255 && ratio >= (text ? 4.5 : 3.0), "Low contrast on a bright stage");
    for (const auto &o : labels)
        check(r.x + r.w <= o.x || r.y + r.h <= o.y || o.x + o.w <= r.x || o.y + o.h <= r.y, "Text collision");
}
void outline(int x, int y, int w, int h, C c) {
    ++frames;
    inside({x, y, w, h}, c);
}
void stroke(int ax, int ay, int bx, int by, int thick, C c) {
    const int half = (thick + 1) / 2;
    inside({std::min(ax, bx) - half, std::min(ay, by) - half, std::abs(ax - bx) + 2 * half,
            std::abs(ay - by) + 2 * half},
           c);
    if (ay < panel.y + 50)
        ++wireSegments;
    else
        ++symbols;
}
void txt(const std::string &s, int x, int y, int size, C c, bool center, int maxW, bool heavy = true) {
    const auto [w, h] = measure(s, size, heavy);
    if (w > maxW)
        throw std::runtime_error(s + " too wide " + std::to_string(w) + " > " + std::to_string(maxW));
    const Rect rect{x - (center ? w / 2 : 0), y - h / 2, w, h};
    inside(rect, c, true);
    labels.push_back(rect);
}
void small(const std::string &s, int x, int y, int size, C c, bool center, int maxW) {
    txt(s, x, y, size, c, center, maxW, false);
}
} // namespace

#include "../src/ui/cut_cues.h"
#include "../src/ui/steal_preview.h"

namespace {
using namespace battle;
using namespace showduel;
using J = rhythm::Judgement;
std::array<int, 4> widest{};

void layout(const CutCue &card) {
    boxes = frames = wireSegments = symbols = 0;
    labels.clear();
    drawCutCue(card);
    if (!card.visible()) {
        check(!boxes && labels.empty() && !frames && !wireSegments && !symbols, "Invisible overlay drew");
        return;
    }
    ++drawings;
    check(boxes == 1 && frames == 1 && wireSegments == 4 && !symbols && labels.size() == 4, "Cut layout");
    check(panel.x == 1170 && panel.y == 166 && panel.w == 412 && panel.h == 160 &&
              labels.front().x > panel.x + 60,
          "Plug or shield overlap");
    for (int i = 0; i < 4; ++i)
        widest[i] = std::max(widest[i], labels[i].w);
}

CutCue inspect(const CutAttempt &attempt, const Duel &d, int reserved = 0, bool buffered = false) {
    const auto before = d.view(Side::Player);
    check(!cutCue(attempt, d).visible(), "Unexpected opt-in");
    const auto card = cutCue(attempt, d, true, reserved, false, false, buffered);
    layout(card);
    auto padCard = cutCue(attempt, d, true, reserved, true, false, buffered);
    layout(padCard);
    if (card.status == "P   /   1 CARGA EM RISCO") {
        check(padCard.status == "TRIÂNGULO   /   1 CARGA EM RISCO", "Missing gamepad hint");
        padCard.status = card.status;
    }
    check(card == padCard, "Input hint changed unrelated content");
    check(card == cutCue(attempt, d, true, reserved, false, false, buffered) &&
              before == d.view(Side::Player),
          "Drawing changed state");
    check(!card.visible() || (!stealPreviewCue(d, true).visible() && !stealCue(d.lastSteal(), d).visible()),
          "Two cards in the same slot");
    return card;
}

Duel charged(const CutWindow &plan, int level, Arrangement version, bool both = true) {
    Duel d({level, 0, true}, {level, 0, true}, Duel::rounds(version));
    constexpr int picks[][4] = {{0, 500, 1500, 2000},
                                {0, 250, 500, 1500},
                                {0, 250, 500, 1500},
                                {0, 250, 500, 750},
                                {0, 250, 500, 750}};
    for (int offset : picks[level])
        for (Side side : {Side::Player, Side::Rival})
            if (both || side != plan.defender)
                check(d.judge(side, plan.armAt - Duel::armAt + offset, J::Good), "Charge group");
    check(d.advance(plan.armAt - 1), "Before arm");
    check(!inspect(CutAttempt(plan), d).visible(), "Early cut offer");
    check(d.advance(plan.armAt) && d.view(plan.defender).charges == int(both), "Charge amount");
    return d;
}

void offers(const CutWindow &plan, int level, Arrangement version) {
    const bool mine = plan.defender == Side::Player;
    CutAttempt attempt(plan);
    auto d = charged(plan, level, version);
    const Side attacker = d.view(Side::Player).attacker;
    check(!inspect(attempt, d).visible() && stealPreviewCue(d, true).visible() == !mine, "Not armed yet");
    auto late = d;
    check(late.advance(plan.reserveUntil) && late.attack(attacker, Power::Invert) &&
              !inspect(attempt, late).visible(),
          "Late attack reopened reservation");
    check(d.attack(attacker, Power::Steal), "Arm steal");
    const auto card = inspect(attempt, d);
    check(card == inspect(attempt, d, 0, true), "Early input cannot replace an offer");
    check(card.visible() == mine &&
              (!mine || (card.title == "CURTO-CIRCUITO" && card.detail == "VERDE   /   VERMELHA" &&
                         card.status == "P   /   1 CARGA EM RISCO" &&
                         card.instruction == "Só perde a carga se errar o corte.")),
          "Offer or rival intent");
    check(!inspect(attempt, d, -1).visible() && !inspect(attempt, d, 2).visible(), "Invalid reserve counts");
    auto empty = charged(plan, level, version, false);
    check(empty.attack(attacker, Power::Riff), "Attack against no charge");
    const auto noCharge = inspect(attempt, empty);
    check(noCharge == inspect(attempt, d, 1) && (!mine || noCharge.status == "SEM CARGA LIVRE"),
          "Unavailable charge");
    check(!attempt.reserve(empty), "Missing charge");
    check(d.advance(plan.reserveUntil - 1) && card == inspect(attempt, d), "Last reserve instant");
    check(d.advance(plan.reserveUntil) && !inspect(attempt, d).visible(),
          "First possible press closes offer");
    (void)attempt.advance(d.time());
    check(attempt.state() == CutState::Expired && !inspect(attempt, d).visible(), "Unused reservation");
}

void result(const CutWindow &plan, int level, Arrangement version, bool first, bool second) {
    const bool mine = plan.defender == Side::Player;
    CutAttempt attempt(plan);
    auto d = charged(plan, level, version);
    const auto attacker = d.view(Side::Player).attacker;
    check(d.attack(attacker, Power::String) && attempt.reserve(d), "Reservation");
    const auto pending = inspect(attempt, d, 1);
    check(pending.visible() == mine && (!mine || pending.status == "1 CARGA RESERVADA"),
          "Secret reservation");
    attempt.pause();
    check(!inspect(attempt, d).visible(), "Observer pause");
    attempt.resume();
    d.pause();
    check(!inspect(attempt, d).visible(), "Duel pause");
    d.resume();
    check(inspect(attempt, d) == pending, "Static resume");
    auto failure = d;
    check(failure.fail(attacker) && !inspect(attempt, failure).visible(), "Duel over");

    const int early = plan.notes[0].t - plan.reserveUntil;
    const int defenseOpens = plan.defenseAt - early;
    const int stamp = plan.notes[0].t;
    // A touched button has no group verdict until the nominal pick. Pass
    // the same wait signal on both sides to verify that Jô stays private.
    auto waitForPick = [&](int now, const CutCue &ordinary) {
        check(d.advance(now) && !attempt.advance(now), "Waiting for the nominal pick");
        const auto waiting = inspect(attempt, d, 1, true);
        auto expected = ordinary;
        if (mine)
            expected.instruction = "Toque recebido. Aguarde.";
        check(waiting == expected && inspect(attempt, d, 1) == ordinary, "Pending input or rival leak");
        d.pause();
        check(!inspect(attempt, d, 1, true).visible(), "Input visible during pause");
        d.resume();
        check(inspect(attempt, d, 1, true) == waiting, "Input lost on resume");
    };
    if (first)
        waitForPick(stamp - early, pending);
    const int at = stamp + (first ? 0 : early + 1);
    const std::array one{GroupResult{plan.defender, stamp, at, first ? J::Good : J::Passed, false}};
    check(d.advance(at) && !attempt.advance(at, one), "Only one judgment");
    const auto partial = inspect(attempt, d, 1);
    check(partial.visible() == mine &&
              (!mine ||
               (partial.title == "CURTO-CIRCUITO" &&
                partial.instruction.find(first ? "Falta uma" : "Siga o riff") != std::string_view::npos)),
          "Premature result");
    const auto shield = cue(d, Device::DualSense);
    check(shield.icon == CueIcon::Shield && !shield.confirmed && !shield.view.guardHits, "Guard unaffected");

    if (second) {
        waitForPick(plan.notes[1].t - std::min(70, early), partial);
        waitForPick(plan.notes[1].t - 1, partial);
    }
    // No event for the second miss. Only the actual deadline can resolve it.
    const int end = second ? plan.notes[1].t : plan.expiresAt;
    check(d.advance(end - 1) && !attempt.advance(end - 1) && inspect(attempt, d) == partial,
          "Premature timeout");
    const std::array two{GroupResult{plan.defender, end, end, J::Perfect, false}};
    const auto outcome = second ? attempt.advance(end, two) : attempt.advance(end);
    const bool success = first && second;
    check(outcome && outcome->interrupted() == success && !inspect(attempt, d).visible(),
          "Future result leaked");
    check(d.advance(end), "Duel at outcome");
    const auto card = inspect(attempt, d);
    check(card == inspect(attempt, d, 1, true), "Stale input hid a verdict");
    check(card.visible() && card.player == mine && card.title == (success ? "CORTE CERTO" : "CORTE FALHOU"),
          "Wrong owner or result");
    check(card.status == (success ? "2 DE 2 ACERTOS" : "1 CARGA GASTA"), "Wrong cost");
    if (success)
        check(card.detail == (mine ? "Você manteve a carga." : "Jô manteve a carga."),
              "Successful cut charged");
    check(d.advance(defenseOpens - 1) && card == inspect(attempt, d), "Result duration");
    check(d.advance(defenseOpens) && !inspect(attempt, d).visible(), "First legal defense press");
    if (!success) {
        check(d.judge(plan.defender, plan.defenseAt, J::Good) &&
                  d.judge(plan.defender, stamp + 2500, J::Good),
              "Failed cut stole guard slots");
        check(cue(d, Device::Keyboard).view.guardHits == 2 && !inspect(attempt, d).visible(), "Guard count");
        check(d.advance(stamp + 4000) && d.view(plan.defender).defense == Defense::Block &&
                  !inspect(attempt, d).visible(),
              "Ordinary block after failure");
    }
    check(d.advance(stamp + 8000) && !inspect(attempt, d).visible(), "No overlap with string effect");
}
} // namespace

int main() try {
    int schedules = 0, gap = Duel::roundMs;
    for (const auto version : {Arrangement::Rehearsal, Arrangement::Stage})
        for (int round = 0; round < Duel::rounds(version); ++round)
            for (int level = 0; level < rhythm::levels; ++level)
                for (const bool assist : {false, true}) {
                    const int t = 26000 + round * 32000;
                    const rhythm::Chart chart{{t, 0, 0},
                                              {t + 500, 1, 0},
                                              {t + (level ? 2000 : 1500), 0, 0},
                                              {t + 2500, 1, 0},
                                              {t + 3500, 2, 0}};
                    const auto plan = planCut(chart, level, round, version, assist);
                    check(plan && plan->armAt == t - 2000, "Betim cut");
                    gap = std::min(gap, plan->defenseAt - rhythm::hitWindow(level, assist) - plan->expiresAt);
                    offers(*plan, level, version);
                    for (bool a : {false, true})
                        for (bool b : {false, true})
                            result(*plan, level, version, a, b);
                    ++schedules;
                }
    check(schedules == 60 && gap == 599, "Coverage and guard margins");
    std::cout << "Cut cues: " << schedules << " schedules, " << gap << " ms min, " << checks << " checks, "
              << drawings << " cards, "
              << "widths " << widest[0] << "/" << widest[1] << "/" << widest[2] << "/" << widest[3]
              << ", contrast " << minText << "/" << minMark << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
