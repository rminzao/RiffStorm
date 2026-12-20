// Offline probes of the real draw calls, with the fonts and palette from ui.h.
#include "../src/battle/improv_attempt.h"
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
std::vector<Rect> labels, marks;
int viewport = 1600, maxWidth = 0, minSize = 100, minGap = 1600;
int px(int distance) {
    return (distance * viewport + 800) / 1600;
}
Rect project(Rect r) {
    return {px(r.x), px(r.y), px(r.x + r.w) - px(r.x), px(r.y + r.h) - px(r.y)};
}
bool apart(Rect a, Rect b) {
    return a.x + a.w <= b.x || a.y + a.h <= b.y || b.x + b.w <= a.x || b.y + b.h <= a.y;
}
bool playerStyle = false;
Rect panel{};
double background = 0, minText = 100, minMark = 100;
int boxes = 0, frames = 0, wireSegments = 0, symbols = 0;
void box(int x, int y, int w, int h, C c) {
    panel = project({x, y, w, h});
    check(++boxes == 1 && x == 1170 && y == 166 && w == 412 && h == 160, "Occupied wrong slot");
    minGap = std::min(minGap, panel.x - px(1136));
    check(minGap >= 27 && panel.y - px(147) >= 15 && panel.x + panel.w <= viewport &&
              panel.y + panel.h < px(474),
          "HUD, F8 or caption overlap");
    // Right rail at the bottom of this card, including tremor and edge strokes.
    check(px(int(800 + 2.5 * (34 + .202 * (y + h - 207)) + 25)) < panel.x, "Highway overlap");
    // White behind the overlay is the least favourable stage for bright text.
    const auto blend = [&](int value) { return 255 - c.a * (255 - value) / 255; };
    background = luminance({blend(c.r), blend(c.g), blend(c.b)});
}
void inside(Rect r, C c, bool text = false) {
    r = project(r);
    check(boxes && r.x >= panel.x && r.y >= panel.y && r.x + r.w <= panel.x + panel.w &&
              r.y + r.h <= panel.y + panel.h,
          "Mark outside panel");
    auto &ratio = text ? minText : minMark;
    ratio = std::min(ratio, (luminance(c) + .05) / (background + .05));
    check(c.a == 255 && ratio >= (text ? 4.5 : 3.0), "Low contrast on a bright stage");
    for (auto o : labels)
        check(apart(o, r), "Label overlap");
    if (text) {
        for (auto o : marks)
            check(apart(o, r), "Symbol crossing label");
        labels.push_back(r);
    } else
        marks.push_back(r);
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
    if (ay < 166 + 50) {
        ++wireSegments;
        check(c.g == (playerStyle ? cyan : yellow).g, "Wrong owner colour");
    } else
        ++symbols;
}
void txt(const std::string &s, int x, int y, int size, C c, bool center, int maxW, bool heavy = true) {
    const auto [w, h] = measure(s, size, heavy);
    if (w > maxW)
        throw std::runtime_error(s + " too wide " + std::to_string(w) + " > " + std::to_string(maxW));
    const Rect rect{x - (center ? w / 2 : 0), y - h / 2, w, h};
    inside(rect, c, true);
    maxWidth = std::max(w, maxWidth);
    minSize = std::min(minSize, px(size));
    check(minSize >= 15, "Type too small");
}
void small(const std::string &s, int x, int y, int size, C c, bool center, int maxW) {
    txt(s, x, y, size, c, center, maxW, false);
}
} // namespace

#include "../src/ui/improv_cues.h"

namespace {
using namespace battle;
using namespace showduel;
using Mark = ImprovCue::Mark;
using J = rhythm::Judgement;

ImprovCue inspect(const ImprovAttempt &a, int now, const std::optional<ImprovRecovery> &receipt = {}) {
    const auto card = improvCue(a, now, receipt);
    playerStyle = a.plan().owner == Side::Player;
    check(card == improvCue(a, now, receipt), "Unstable cue");
    for (int width : {1600, 1280}) {
        viewport = width;
        labels.clear();
        marks.clear();
        boxes = frames = wireSegments = symbols = 0;
        drawImprovCue(card);
        if (!card.visible()) {
            check(!boxes && labels.empty() && marks.empty(), "Hidden caption drew");
            continue;
        }
        ++drawings;
        check(card.player == playerStyle && card.title == (playerStyle ? "SEU IMPROVISO" : "IMPROVISO DE JÔ"),
              "Wrong owner");
        check(boxes == 1 && labels.size() == 4 && wireSegments == 7, "Missing title or ring");
        check(frames == (card.interrupted ? 0 : 4) && symbols == 2 * (a.hits() + a.misses()),
              "Opportunities or marks");
    }
    return card;
}

ImprovWindow schedule(int level, int round, Arrangement version, bool assist) {
    const int base = 16000 + round * 32000, start = base + 22000;
    // The two cut pickups, defense, four notes of bars 12-13 and following downbeat.
    const std::array<rhythm::Note, 9> notes{{{base + 10000, 0, 0},
                                             {base + 10500, 1, 0},
                                             {base + (level ? 12000 : 11500), 2, 0},
                                             {start, 0, 0},
                                             {start + (level ? 500 : 1500), 1, 0},
                                             {start + 2000, 2, 0},
                                             {start + 3500, 1, 0},
                                             {start + 4000, 0, 0},
                                             {Duel::duration(version) - 500, 1, 0}}};
    const auto planned = planImprov(notes, level, round, version, assist);
    check(planned && planned->endMs == start + 4000, "No phrase in the expected round");
    return *planned;
}

void interruption(const ImprovWindow &p) {
    const int t = p.notes.front().t;
    ImprovAttempt cut(p);
    check(cut.cut({p.defender, p.armAt + 2500, CutCost::Release}), "Successful cut");
    for (int ms : {p.armAt + 2500, p.previewAt, t - 1, t + 1600, p.endMs})
        check(!inspect(cut, ms).visible(), "Cut notice outside its slot");
    auto card = inspect(cut, t);
    check(card.interrupted && card.detail == "Sem bônus de desempenho." && inspect(cut, t + 1599) == card,
          "Blocked phrase has a bonus or pending attacks");
    check(card.instruction.starts_with(card.player ? "Jô cortou" : "Você cortou"), "Wrong defender");
    ImprovAttempt missed(p);
    check(missed.cut({p.defender, p.armAt + 2500, CutCost::Spend}), "Missed cut");
    (void)missed.advance(t, 80);
    check(inspect(missed, t).visible() && !inspect(missed, t).interrupted, "Missed cut cancelled the phrase");
    (void)missed.advance(t + 1, 0);
    check(!inspect(missed, t + 1).visible() && !inspect(missed, p.endMs).visible(),
          "Elimination kept the card");
    ImprovAttempt silent(p);
    (void)silent.advance(t + p.window + 1, 70);
    check(inspect(silent, silent.time()).marks[0] == Mark::Miss, "Unplayed note was hidden");
    check(silent.cancel() && !inspect(silent, silent.time()).visible(), "Cancelled cue");
}

void phrase(const ImprovWindow &p, int mask, int hp) {
    const int start = p.notes.front().t;
    ImprovAttempt a(p);
    for (int ms : {p.armAt, p.previewAt, start - 1}) {
        (void)a.advance(ms, 55);
        check(!inspect(a, ms).visible(), "Premature request during cut, shield or warning");
    }
    (void)a.advance(start, 55);
    auto card = inspect(a, start);
    check(card.instruction.starts_with("Faltam 3 acertos"), "Opening target");
    a.pause();
    check(!inspect(a, start).visible(), "Pause");
    a.resume();
    check(inspect(a, start) == card && !improvCue(a, start + 1).visible(), "Resume or stale clock");
    std::array<Mark, 4> expected{};
    int count = 0;
    constexpr J grades[] = {J::Good, J::Perfect, J::Assisted, J::Good};
    for (int i = 0; i < 4; ++i) {
        const int stamp = p.notes[i].t, at = stamp + 30;
        const bool good = (mask & (1 << i)) != 0;
        const std::array batch{GroupResult{p.owner, stamp, at, good ? grades[i] : J::Wrong, false}};
        check(!a.advance(at, 55, batch), "Early receipt");
        expected[i] = good ? Mark::Hit : Mark::Miss;
        count += good;
        card = inspect(a, at);
        check(card.visible() && card.hits == count && card.marks == expected, "Opportunity order");
        if (i + 1 - count >= 2) {
            check(card.instruction.find("fora de alcance") != std::string::npos &&
                      card.detail.find('+') == std::string::npos,
                  "Impossible goal");
        } else {
            check(card.detail.starts_with("No fim") && card.detail.find("+6") != std::string::npos &&
                      card.detail.find("+10") != std::string::npos,
                  "Closing rule");
            if (count < 3)
                check(card.instruction.find(std::to_string(3 - count) + " acerto") != std::string::npos,
                      "Missing number of remaining hits");
            else if (i < 3)
                check(card.instruction == "Falta 1 para o bônus máximo.", "Fourth opportunity");
            else
                check(card.instruction.ends_with("Aguarde o fim."), "Unconfirmed recovery");
        }
    }
    (void)a.advance(p.endMs - 1, 55);
    check(inspect(a, p.endMs - 1) == card, "Effect before boundary");
    const auto receipt = a.advance(p.endMs, hp);
    card = inspect(a, p.endMs, receipt);
    if (!hp) {
        check(!card.visible() && !receipt, "No resurrection");
        return;
    }
    check(card.visible() && card.marks == expected && !a.advance(p.endMs + 1, hp), "Terminal state");
    check(inspect(a, p.endMs + 1599, receipt) == card && !inspect(a, p.endMs + 1600, receipt).visible(),
          "Receipt duration");
    if (count < 3) {
        check(!receipt && card.instruction == "Frase encerrada sem bônus.", "Insufficient performance");
        return;
    }
    const int nominal = count == 4 ? 10 : 6;
    check(receipt && !improvCue(a, p.endMs).visible(), "Receipt required");
    const int gain = std::min(nominal, 100 - hp);
    check(card.instruction == (gain ? "Desempenho   +" + std::to_string(gain) : "Desempenho já em 100."),
          "Actual gain");
    check(card.detail.starts_with("Bônus de " + std::to_string(nominal) + " ") &&
              (card.detail.find("teto de 100") != std::string::npos) == (gain < nominal),
          "Nominal bonus or cap");
    auto other = *receipt;
    other.owner = p.defender;
    check(!improvCue(a, p.endMs, other).visible(), "Wrong player");
    other = *receipt;
    other.at -= 32000;
    check(!improvCue(a, p.endMs, other).visible(), "Previous round");
    other = *receipt;
    other.gain = 11;
    check(!improvCue(a, p.endMs, other).visible(), "Impossible gain");
}
} // namespace

int main() try {
    int plans = 0;
    for (auto version : {Arrangement::Rehearsal, Arrangement::Stage})
        for (int round = 0; round < Duel::rounds(version); ++round)
            for (int level = 0; level < 5; ++level)
                for (bool assist : {false, true}) {
                    const auto p = schedule(level, round, version, assist);
                    ++plans;
                    interruption(p);
                    for (int mask = 0; mask < 16; ++mask)
                        phrase(p, mask, 55);
                    for (int mask : {7, 15})
                        for (int hp : {0, 90, 94, 95, 99, 100})
                            phrase(p, mask, hp);
                }
    check(plans == 60, "Missing level, assistance or arrangement");
    std::cout << plans << " plans, " << checks << " checks, " << drawings << " layouts, " << cache.size()
              << " labels, widest " << maxWidth << " px, min font " << minSize << " px, HUD gap " << minGap
              << " px, contrast " << minText << " text / " << minMark << " marks\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
