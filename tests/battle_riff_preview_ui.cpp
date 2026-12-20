// Exercise the actual duel banner and its GDI fonts without SDL or audio.
#include "../src/battle/riff_preview.h"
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
int checks = 0, frames = 0, previews = 0, canvas = 1600, counters = 0, minGap = 1600, minKey = 1600;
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
std::vector<Field> measuredLabels, buttons;
void box(double x, double y, double w, double h, C c) {
    if (y == 140 && w == 48 && h == 35)
        buttons.push_back({project(x, y, w, h), c, {}});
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
using Preview = std::optional<RiffPreview>;
constexpr auto player = Side::Player, jo = Side::Rival;
bool visible(const string &text) {
    return std::ranges::any_of(measuredLabels, [&](const auto &field) { return field.text == text; });
}
void frame(const Duel &d, const Preview &preview, bool show = false) {
    ++frames;
    const auto before = d.view(player);
    const auto other = d.view(jo);
    const auto t = d.time();
    measuredLabels.clear();
    buttons.clear();
    counters = 0;
    showduel::drawDuelHud(d, Power::Riff, 100, 55, true, true, true, true, false, true, preview);
    check(before == d.view(player) && other == d.view(jo) && t == d.time(), "Banner wrote game state");
    check(visible("VOCÊ") && visible("JÔ") && visible("100") && visible("55"), "Missing meters");
    if (!show) {
        check(buttons.empty() && !visible("VOCÊ RESPONDE") && !visible("PAUSA NO TRÊS"), "Premature keys");
        return;
    }
    ++previews;
    check(preview && buttons.size() == 4 && visible("CHAMADA") && !counters && visible("DESAFIO DE RIFF") &&
              visible(to_string((preview->startsAt - t + 999) / 1000) + " s"),
          "Missing call or premature response");
    const bool mine = before.target == player;
    check(visible(mine ? "VOCÊ RESPONDE" : "JÔ RESPONDE") &&
              !visible(mine ? "JÔ RESPONDE" : "VOCÊ RESPONDE") && !visible("ALVO   VOCÊ") &&
              !visible("ALVO   JÔ") && visible("PAUSA NO TRÊS") == preview->restOnThree,
          "Wrong target or rest");
    constexpr const char *keys[]{"L2", "L1", "R1", "R2", "X"};
    for (const auto &field : measuredLabels)
        check(field.text.find('+') == string::npos && field.text.find("BÔNUS") == string::npos,
              "Unconfirmed reward");
    for (size_t i = 0; i < 4; ++i) {
        const auto &b = buttons[i];
        const int lane = preview->notes[i].l;
        const string expected = pad ? keys[lane] : string(1, "ASDFG"[lane]);
        check(b.ink == paint[lane], "Wrong key colour");
        minKey = std::min(minKey, b.r.right - b.r.left);
        if (i)
            minGap = std::min(minGap, b.r.left - buttons[i - 1].r.right);
        int matches = 0;
        for (const auto &label : measuredLabels)
            if (label.r.touches(b.r)) {
                check(label.text == expected && label.ink == black && label.r.left >= b.r.left &&
                          label.r.right <= b.r.right && label.r.top >= b.r.top &&
                          label.r.bottom <= b.r.bottom,
                      "Wrong button or clipped label");
                ++matches;
            }
        check(matches == 1 && b.r.bottom < px(skyline) && b.r.right < px(1170), "Card collision");
    }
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

rhythm::Chart chart(int level, int round) {
    constexpr int shapes[][4] = {{0, 1, 2, 0}, {0, 2, 3, 1}, {1, 3, 4, 2}};
    const int times[] = {0, level ? 500 : 1500, 2000, 3500};
    rhythm::Chart result;
    for (int start : {34000, 38000})
        for (int i = 0; i < 4; ++i) {
            const int lane = shapes[std::min(level, 2)][i];
            result.push_back(
                {start + 32000 * round + times[i], round ? rhythm::rules[level].lanes - 1 - lane : lane, 0});
        }
    return result;
}

void roundTrip(int level, int round, int hits) {
    const int base = 16000 + round * 32000;
    const auto version = round < 2 ? Arrangement::Rehearsal : Arrangement::Stage;
    const auto notes = chart(level, round);
    const RiffPlans plans(notes, level, version);
    auto d = armed(level, round, Power::Riff);
    const Side defender = round % 2 ? jo : player;
    check(d.advance(base + 10000) && !riffPreview(d, plans), "Exposed defence");
    frame(d, riffPreview(d, plans));
    check(counters == 3 && visible(round % 2 ? "JÔ DEFENDE" : "DEFENDA"), "Missing shield");
    const int guard[] = {level ? 12000 : 11500, 12500, 13500};
    for (int i = 0; i < hits; ++i)
        check(d.judge(defender, base + guard[i], J::Perfect), "Guard step");
    check(d.advance(base + 17999) && !riffPreview(d, plans), "Leaked early riff");
    frame(d, riffPreview(d, plans));
    if (hits == 3)
        check(visible(round % 2 ? "JÔ DEVOLVEU" : "VOCÊ DEVOLVEU"), "Return announcement changed");
    check(d.advance(base + 18000), "Start call");
    const auto call = riffPreview(d, plans);
    if (hits == 2) {
        check(!call, "Blocked riff");
        frame(d, call);
        return;
    }
    check(call && call->target == (hits == 3 ? (round % 2 ? player : jo) : defender) && call->restOnThree,
          "Post-guard recipient");
    frame(d, call, true);
    frame(d, std::nullopt);
    check(visible(call->target == player ? "ALVO   VOCÊ" : "ALVO   JÔ"), "Old layout lost");
    auto stale = *call;
    stale.target = call->target == player ? jo : player;
    frame(d, stale);
    stale = *call;
    stale.startsAt += 32000;
    stale.endsAt += 32000;
    frame(d, stale);
    d.pause();
    check(!riffPreview(d, plans), "Paused input");
    frame(d, call);
    d.resume();
    check(d.advance(base + 21999), "End call");
    frame(d, riffPreview(d, plans), true);
    check(d.advance(base + 22000) && !riffPreview(d, plans), "Call over answer");
    frame(d, call);
    check(counters == 4 && visible(call->target == player ? "RESPONDA" : "JÔ RESPONDE") &&
              visible(call->target == player ? "ACERTE 3 DE 4" : "3 ACERTOS EM 4"),
          "Response progress lost");
    check(d.advance(base + 26000), "End response");
    frame(d, call);
}

void altered() {
    auto notes = chart(2, 0);
    notes.insert(notes.begin(), {33500, 0, 6000});
    const RiffPlans plans(notes, 2, Arrangement::Rehearsal);
    auto d = armed(2, 0, Power::Riff);
    check(d.advance(34000), "Call with hold");
    const auto phrase = riffPreview(d, plans);
    check(phrase && !phrase->restOnThree, "Fake rest");
    frame(d, phrase, true);
    auto extra = armed(2, 0, Power::Difficulty);
    check(extra.advance(34000), "Extra pick");
    frame(extra, phrase);
    check(visible("PALHETADA EXTRA"), "Stale preview hid extra pick");
    notes.back().l = 0;
    check(!riffPreview(d, RiffPlans(notes, 2, Arrangement::Rehearsal)), "Unrelated chart edit");
}
} // namespace

int main() try {
    for (int size : {1600, 1280}) {
        canvas = size;
        for (bool controller : {false, true}) {
            pad = controller;
            for (int level = 0; level < 5; ++level)
                for (int round = 0; round < 4; ++round)
                    for (int defended : {0, 2, 3})
                        roundTrip(level, round, defended);
            altered();
        }
    }
    std::cout << frames << " GDI frames, " << previews << " calls, " << checks << " checks, min key "
              << minKey << " px, gap " << minGap << " px\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
