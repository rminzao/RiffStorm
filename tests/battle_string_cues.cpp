// Offline probes of the real draw calls, with the fonts and palette from ui.h.
#include "../src/battle/string_effect.h"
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
constexpr C paint[] = {{36, 248, 96}, {255, 44, 66}, {255, 207, 8}, {25, 168, 255}, {255, 122, 14}};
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

#include "../src/ui/string_repair_cues.h"

namespace {
using namespace battle;
using J = rhythm::Judgement;
using Cue = showduel::StringRepairCue;
using Mark = Cue::Mark;
using showduel::stringRepairCue;

void layout(const Cue &cue) {
    boxes = frames = wireSegments = symbols = 0;
    labels.clear();
    showduel::drawStringRepairCue(cue);
    if (!cue.visible()) {
        check(!boxes && labels.empty(), "Unwanted cue");
        return;
    }
    ++drawings;
    check(labels.size() == (cue.seconds ? 5u : 4u) && boxes == 1 && frames == 2,
          "Missing text or repair slots");
    check(wireSegments == (cue.restored ? 1 : 4) &&
              symbols == 2 * int(std::count_if(cue.marks.begin(), cue.marks.end(),
                                               [](Mark m) { return m != Mark::Pending; })),
          "Wrong string or pick symbols");
}
void hidden(const Cue &cue) {
    check(cue == Cue{}, "Leaked cue");
    layout(cue);
}

void run(int level, int lane, Side target, Arrangement version, int misses) {
    const int width = rhythm::rules[level].lanes;
    const int gap = level ? 500 : 1500;
    rhythm::Chart notes;
    for (int i = 0; i < Duel::rounds(version); ++i) {
        const int t = Duel::introMs + i * Duel::roundMs + Duel::impactAt;
        notes.push_back({t, (lane + 1) % width, 0});
        notes.push_back({t + gap, (lane + 2) % width, 0});
        notes.push_back({t + 2000, lane, 0});
    }
    StringEffect effect(notes, level, version);
    constexpr std::array names{"VERDE", "VERMELHA", "AMARELA", "AZUL", "LARANJA"};
    const auto other = target == Side::Player ? Side::Rival : Side::Player;
    auto visible = [&](int now, std::string_view title, int hits, int seconds) {
        check(effect.advance(now), "Clock reversed");
        const auto view = effect.view(target);
        const auto cue = stringRepairCue(effect, target, now);
        check(cue.title == title && cue.hits == hits && cue.seconds == seconds, "Status or count");
        check(cue.lane == lane && cue.cord == names[lane] &&
                  cue.target == (target == Side::Player ? "VOCÊ" : "JÔ"),
              "Wrong target or colour");
        check(!cue.detail.empty() && (cue.detail.find("Jô") != cue.detail.npos) == (target == Side::Rival),
              "Wrong musician");
        layout(cue);
        hidden(stringRepairCue(effect, other, now));
        hidden(stringRepairCue(effect, target, now, false));
        check(view == effect.view(target) && cue == stringRepairCue(effect, target, now),
              "Display changed the effect");
        return cue;
    };
    for (int r = 0; r < Duel::rounds(version); ++r) {
        const int base = Duel::introMs + r * Duel::roundMs;
        const int preview = base + Duel::previewAt, start = base + Duel::impactAt,
                  end = base + Duel::impactEnd;
        check(effect.advance(preview - 1), "Advance");
        hidden(stringRepairCue(effect, target, preview - 1));
        check(effect.advance(preview) && effect.preview(target), "Start preview");
        if (target == Side::None) {
            for (int t : {preview, start, end}) {
                check(effect.advance(t), "Blocked clock");
                for (auto side : {Side::Player, Side::Rival})
                    hidden(stringRepairCue(effect, side, t));
            }
            continue;
        }
        visible(preview, "CORDA VAI ROMPER", 0, 4);
        visible(preview + 999, "CORDA VAI ROMPER", 0, 4);
        visible(preview + 1000, "CORDA VAI ROMPER", 0, 3);
        visible(preview + 2000, "CORDA VAI ROMPER", 0, 2);
        hidden(stringRepairCue(effect, target, -1));
        visible(start - 1, "CORDA VAI ROMPER", 0, 1);
        const auto waiting = visible(start, "CORDA ROMPIDA", 0, 4);
        check(waiting.marks == std::array{Mark::Pending, Mark::Pending}, "First pick counted in advance");
        effect.pause();
        check(!effect.advance(end) && stringRepairCue(effect, target, start) == waiting,
              "Paused cue changed");
        effect.resume();
        int hits = 0, last = 0;
        std::array<Mark, 2> marks{};
        for (int i = 0; i < 2; ++i) {
            const int stamp = start + i * gap;
            const bool fail = (misses & (1 << i)) != 0;
            const auto grade = fail ? J::Passed : i ? J::Assisted : J::Good;
            last = stamp + (fail ? rhythm::hitWindow(level, true) + 1 : 40);
            const std::array batch{GroupResult{target, stamp, last, grade, false}};
            check(effect.advance(last, batch), "Resolving an existing attack");
            marks[i] = fail ? Mark::Miss : Mark::Hit;
            hits += int(!fail);
            const auto title = hits == 2      ? "CORDA REPARADA"
                               : hits < i + 1 ? "REPARO INTERROMPIDO"
                                              : "CORDA ROMPIDA";
            const auto cue = visible(last, title, hits, hits == 2 ? 0 : (end - last + 999) / 1000);
            check(cue.marks == marks && cue.restored == (hits == 2), "Misplaced repair mark");
        }
        if (misses) {
            visible(end - 1, "REPARO INTERROMPIDO", hits, 1);
            check(visible(end, "REPARO AUTOMÁTICO", hits, 0).restored, "No automatic recovery");
        }
        const int clear = (misses ? end : last) + Cue::recoveryMs;
        visible(clear - 1, misses ? "REPARO AUTOMÁTICO" : "CORDA REPARADA", hits, 0);
        check(effect.advance(clear), "Recovery clock");
        hidden(stringRepairCue(effect, target, clear));
    }
}
} // namespace

int main() {
    try {
        for (int level = 0; level < rhythm::levels; ++level)
            for (auto version : {battle::Arrangement::Rehearsal, battle::Arrangement::Stage}) {
                run(level, 0, battle::Side::None, version, 0);
                for (int lane = 0; lane < rhythm::rules[level].lanes; ++lane)
                    for (auto side : {battle::Side::Player, battle::Side::Rival})
                        for (int misses = 0; misses < 4; ++misses)
                            run(level, lane, side, version, misses);
            }
        std::cout << "String cues OK: " << drawings << " layouts, " << cache.size()
                  << " metrics, minimum contrast " << minText << " text / " << minMark << " marks, " << checks
                  << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}