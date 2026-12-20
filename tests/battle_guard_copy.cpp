// Exercise the actual duel banner and its GDI fonts without SDL or audio.
#include "../src/battle/guard_preview.h"
#include "../src/battle/cues.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <map>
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
using std::clamp;
using std::string;
using std::to_string;
enum C { white, black, red, yellow, cyan, dim, green, blue, orange };
constexpr C paint[] = {green, red, yellow, blue, orange};
constexpr float skyline = 207, hitY = 754;
bool pad = false;
int checks = 0, frames = 0, canvas = 1600, counters = 0, filled = 0;
void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}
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
void tape(double, double, double, double) {
}
void oval(double, double, double, double, C) {
}
void chip(int, int, int, int, const string &, bool, int) {
}
struct Rect {
    int left, top, right, bottom;
    bool touches(Rect r) const {
        return left < r.right && right > r.left && top < r.bottom && bottom > r.top;
    }
};
int px(double x) {
    return int(std::lround(x * canvas / 1600));
}
Rect project(double x, double y, double w, double h) {
    return {px(x), px(y), px(x + w), px(y + h)};
}
struct Field {
    Rect r;
    C ink;
    string text;
};
std::vector<Field> measuredLabels;
void box(double, double y, double w, double h, C) {
    if (y == 151 && w == 18 && h == 14)
        ++filled;
}
void outline(double, double y, double w, double h, C) {
    if (y == 148 && w == 24 && h == 20)
        ++counters;
}

struct Size {
    int w, h;
};
std::map<std::tuple<string, int, bool>, Size> widths;
Size measure(const string &text, int size, bool heavy) {
    auto key = std::tuple{text, size, heavy};
    if (auto found = widths.find(key); found != widths.end())
        return found->second;
    Size result{0, size};
#ifdef _WIN32
    const auto n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, nullptr, 0);
    if (n <= 1)
        throw std::runtime_error("Invalid UTF-8");
    std::wstring word(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, word.data(), n);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-2 * size, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE extent{};
    const bool measured = font && old && GetTextExtentPoint32W(dc, word.c_str(), n - 1, &extent);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    if (!measured)
        throw std::runtime_error("GDI measurement failed");
    result = {int((extent.cx + size + 1) / 2), int((extent.cy + 5) / 2)};
#endif
    widths.emplace(key, result);
    return result;
}

void txt(const string &text, int x, int y, int size, C color, bool centered, int limit = 1600,
         bool heavy = true) {
    auto [w, h] = measure(text, size, heavy);
    if (w > limit)
        throw std::runtime_error("Overlong label: " + text + " " + to_string(w) + " > " + to_string(limit));
    auto rect = project(x - (centered ? w * .5 : 0), y - h * .5, w, h);
    check(rect.left >= px(464) && rect.top >= px(12) && rect.right <= px(1136) && rect.bottom <= px(186),
          "Outside banner");
    for (const auto &field : measuredLabels)
        check(!rect.touches(field.r), "Text overlap");
    measuredLabels.push_back({rect, color, text});
}
void small(const string &text, int x, int y, int size, C c, bool centered, int limit) {
    txt(text, x, y, size, c, centered, limit, false);
}
} // namespace

#include "../src/ui/duel_hud.h"

namespace {
using namespace battle;
using J = rhythm::Judgement;

constexpr auto player = Side::Player, jo = Side::Rival;
bool visible(const string &text) {
    return std::ranges::any_of(measuredLabels, [&](const auto &field) { return field.text == text; });
}
Duel armed(int level, int round, Power power) {
    constexpr int times[][4] = {{0, 500, 1500, 2000},
                                {0, 250, 500, 1500},
                                {0, 250, 500, 1500},
                                {0, 250, 500, 750},
                                {0, 250, 500, 750}};
    const int base = 16000 + 32000 * round;
    Options settings{level, 0, true};
    Duel d(settings, settings, round < 2 ? 2 : 4);
    for (int dt : times[level])
        for (auto side : {player, jo})
            check(d.judge(side, base + dt, J::Good), "Charge");
    check(d.advance(base + 8000) && d.attack(round % 2 ? player : jo, power), "Arm");
    return d;
}

bool hasQuota() {
    return std::ranges::any_of(measuredLabels,
                               [](auto &field) { return field.text.find("2 DE 3") != string::npos; });
}
void draw(const Duel &d, bool lost, bool cutting = false) {
    measuredLabels.clear();
    counters = filled = 0;
    const auto before = d.view(player);
    showduel::drawDuelHud(d, Power::Shake, 77, 88, true, true, true, true, cutting, true, std::nullopt, lost);
    check(visible("77") && visible("88") && d.view(player) == before, "Changed public score");
    check(!counters || (counters == 3 && filled == before.guardHits), "Lost public guard progress");
    ++frames;
}

void probe(int level, bool assist, Power power) {
    int first = level ? 28000 : 27500;
    const rhythm::Chart notes{{26000, 0, 0}, {26500, 1, 0}, {first, 2, 0}, {28500, 1, 0}, {29500, 0, 0}};
    const GuardPlans plans(notes, level, Arrangement::Rehearsal);
    auto d = armed(level, 0, power);
    std::vector<int> state(notes.size());
    auto lost = [&] { return guardImpossible(d, plans, assist, state); };
    for (int ms : {26000, 26500, 26999}) {
        check(d.advance(ms) && !lost(), "Early loss");
        draw(d, false);
        check(visible("2 DE 3 APÓS A DUPLA") && counters == 3, "Cut and shield mixed");
        draw(d, false, true);
        check(!counters && !visible("DEFENDA") && !hasQuota(), "Reserved cut showed shield");
    }
    check(d.advance(27000), "Guard lead");
    draw(d, false);
    check(visible("DEFENDA") && hasQuota() && counters == 3, "Missing active guard");
    auto clean = d;
    const auto w = rhythm::hitWindow(level, assist);
    check(d.advance(first + w + 1) && d.judge(player, first, J::Passed), "First miss");
    state[2] = 2;
    check(d.advance(28500 + w) && !lost(), "Second window lost its last millisecond");
    draw(d, lost());
    check(visible("DEFENDA") && hasQuota(), "One miss closed shield");
    check(d.advance(28500 + w + 1) && d.judge(player, 28500, J::Passed), "Second miss");
    state[3] = 2;
    check(lost() && !guardPreview(d, plans, nullptr, assist, state), "Shield persisted after two misses");
    draw(d, lost());
    check(visible("SEM BLOQUEIO") && visible("SIGA A MÚSICA") && !visible("DEFENDA") && !hasQuota() &&
              counters == 3 && !filled,
          "Lost shield still prompts");
    d.pause();
    draw(d, true);
    check(!counters && !visible("SEM BLOQUEIO") && !lost(), "Paused loss");
    d.resume();
    check(d.judge(player, 29500, J::Perfect), "Final hit");
    state[4] = 1;
    draw(d, lost());
    check(filled == 1 && visible("SEM BLOQUEIO") && !hasQuota(), "A late hit restored an impossible guard");
    check(d.advance(30000) && !lost(), "Leak into preview");
    draw(d, true);
    check(!visible("SEM BLOQUEIO") && !counters, "Stale guard context");
    clean.setReturn(false);
    check(clean.judge(player, first, J::Good) && clean.judge(player, 28500, J::Good), "Two complete");
    draw(clean, false);
    check(visible("2 ACERTOS") && !hasQuota() && filled == 2, "Block already guaranteed");
    check(clean.judge(player, 29500, J::Good), "Third complete");
    draw(clean, false);
    check(visible("3 ACERTOS") && !hasQuota() && filled == 3, "Three complete");
    check(clean.advance(30000), "Preview");
    draw(clean, false);
    check(visible("VOCÊ BLOQUEOU") && !hasQuota() && !counters, "Block still asked for defence");
}

void privacy() {
    auto d = armed(0, 1, Power::Invert);
    check(d.advance(61000), "Second defence");
    draw(d, true);
    check(visible("JÔ DEFENDE") && !visible("SEM BLOQUEIO") && counters == 3, "Leaked opponent outcome");
    auto own = armed(0, 0, Power::Improv);
    check(own.advance(29000), "Recovery");
    draw(own, true);
    check(!visible("SEM BLOQUEIO") && !counters, "Guard over recovery");
    auto failed = armed(0, 0, Power::Invert);
    check(failed.advance(26500) && failed.settleCut(player, 26500, CutResult::Failed), "Failed cut");
    draw(failed, false);
    check(visible("SÓ BLOQUEIO   /   2 DE 3"), "Cut was mistaken for a lost shield");
    check(failed.advance(29000), "After missed shield");
    draw(failed, true);
    check(visible("SEM BLOQUEIO") && !hasQuota(), "Cut override hid loss");
}
} // namespace
int main() try {
    for (int size : {1600, 1280}) {
        canvas = size;
        for (bool controller : {false, true}) {
            pad = controller;
            for (int level = 0; level < 5; ++level)
                for (bool assist : {false, true})
                    for (auto power : {Power::Invert, Power::Shake, Power::Riff, Power::Difficulty,
                                       Power::Steal, Power::String})
                        probe(level, assist, power);
            privacy();
        }
    }
    std::cout << frames << " guard banners, " << checks << " checks, " << widths.size()
              << " GDI measurements\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
