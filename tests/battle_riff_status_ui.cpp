// Exercise the actual duel banner and its GDI fonts without SDL or audio.
#include "../src/battle/groups.h"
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
int titleWidth = 0, lineWidth = 0, gap = 1600;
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
void box(double x, double y, double w, double h, C) {
    if (y == 151 && w == 18 && h == 14) {
        check(x == 983 + 36 * filled, "Out-of-order hit");
        ++filled;
    }
}
void outline(double x, double y, double w, double h, C) {
    if (y == 148 && w == 24 && h == 20) {
        check(x == 980 + 36 * counters && y + h < skyline, "Progress position");
        ++counters;
    }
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
    if (x == 949 && y == 111)
        titleWidth = std::max(titleWidth, w);
    if (x == 815 && y == 158) {
        lineWidth = std::max(lineWidth, w);
        gap = std::min(gap, px(980) - rect.right);
        check(gap > 0 && px(size) >= 15, "Unreadable instructions or overlapping counters");
    }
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
using Status = std::optional<RiffResponse>;
constexpr RiffResponse stale{RiffGoal::Met, false};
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

void banner(const Duel &d, Status response, const char *title, const char *line, int progress) {
    const auto before = d.view(player), rival = d.view(jo);
    const auto time = d.time();
    ++frames;
    counters = filled = 0;
    measuredLabels.clear();
    showduel::drawDuelHud(d, Power::Riff, 100, 54, true, true, true, true, false, true, std::nullopt,
                          false, response);
    check(before == d.view(player) && rival == d.view(jo) && time == d.time(), "HUD changed the outcome");
    check(visible("VOCÊ") && visible("JÔ") && visible("100") && visible("54"), "Lost players or HP");
    for (const auto &field : measuredLabels)
        check(field.text.find('+') == string::npos && field.text.find("BÔNUS") == string::npos,
              "Award announced before settlement");
    if (title)
        check(visible(title), "Missing phase or goal");
    else
        check(!visible("DESAFIO DE RIFF"), "Stale riff title");
    if (line)
        check(visible(line), "Missing state-specific instruction");
    if (progress < 0) {
        check(counters == 0 && filled == 0 && !visible("META ATINGIDA"), "Response leaked");
        return;
    }
    check(visible("DESAFIO DE RIFF") && visible(before.target == player ? "ALVO   VOCÊ" : "ALVO   JÔ") &&
              visible(to_string((before.endsAt - time + 999) / 1000) + " s"),
          "Lost title, recipient or countdown");
    check(filled == progress && filled == before.replyHits && counters == 4, "Premature or missing hit");
}

void response(int level, int round, bool assist) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const int start = base + Duel::impactEnd;
    const int end = base + Duel::replyEnd;
    auto ready = armed(level, round, Power::Riff);
    if (round % 2) {
        auto rival = ready;
        check(rival.advance(start), "Rival response");
        banner(rival, stale, "JÔ RESPONDE", "3 ACERTOS EM 4", 0);
        for (int at : {level ? 12000 : 11500, 12500, 13500})
            check(ready.judge(jo, base + at, J::Perfect), "Reversal");
    }
    check(ready.advance(start - 1) && ready.view(player).target == player, "Wrong target");
    banner(ready, stale, "CHAMADA", "ALVO   VOCÊ", -1);

    const rhythm::Chart notes{{start, 0, 0}, {start + (level ? 500 : 1500), 1, 0},
                              {start + 2000, 2, 0}, {start + 3500, 0, 0}};
    for (int mask : {0, 3, 7, 11, 12, 15}) {
        auto d = ready;
        rhythm::Session music;
        music.reset(notes, level, 0, false, assist);
        music.observe(true);
        Groups groups(d, notes, notes);
        auto step = [&](int t, rhythm::Keys keys = {}) {
            music.step(t, keys);
            groups.consume(player, music.events);
            check(groups.advance(t), "Clock");
            return riffResponse(d, music);
        };
        int completed = 0, misses = 0;
        const auto checkStatus = [&](Status s, bool pending = false) {
            check(bool(s) && !d.view(player).bonus, "Missing observer or premature reward");
            if (completed >= 3)
                banner(d, s, "META ATINGIDA", completed == 4 ? "4 DE 4" : "3 DE 4", completed);
            else if (misses >= 2)
                banner(d, s, "META PERDIDA", "NOTAS VALEM PONTOS", completed);
            else if (pending)
                banner(d, s, "TOQUE PENDENTE", "META   3 DE 4", completed);
            else if (s->restOnThree)
                banner(d, s, "TRÊS VAZIO", "META   3 DE 4", completed);
            else
                banner(d, s, "RESPONDA", "ACERTE 3 DE 4", completed);
        };
        checkStatus(step(start));
        for (int i = 0; i < 4; ++i) {
            const auto &note = notes[i];
            const int early = note.t - music.window();
            if (i == 3 || (i == 1 && !level)) {
                const auto rest = step(early - 1);
                check(rest && rest->restOnThree, "Missing third-beat rest");
                checkStatus(rest);
                const auto playable = step(early);
                check(playable && !playable->restOnThree, "Asked to wait inside the window");
                checkStatus(playable);
            }
            if (mask & (1 << i)) {
                rhythm::Keys keys{};
                keys[note.l] = true;
                if (i) {
                    checkStatus(step(early, keys), true);
                    step(early + 1);
                }
                ++completed;
                checkStatus(step(note.t, i ? rhythm::Keys{} : keys));
                if (i == 0)
                    step(note.t + 1);
            } else {
                checkStatus(step(note.t + music.window()));
                ++misses;
                checkStatus(step(note.t + music.window() + 1));
            }
        }
        const auto last = step(end - 1);
        checkStatus(last);
        banner(d, std::nullopt, "RESPONDA", "ACERTE 3 DE 4", completed);
        d.pause();
        banner(d, last, nullptr, nullptr, -1);
        d.resume();
        check(!step(end), "Status outlived the response");
        banner(d, last, nullptr, nullptr, -1);
    }
}
} // namespace

int main() try {
    for (int width : {1600, 1280})
        for (bool controller : {false, true}) {
            canvas = width;
            pad = controller;
            for (int level = 0; level < 5; ++level)
                for (int round = 0; round < 4; ++round)
                    for (bool assist : {false, true})
                        response(level, round, assist);
            auto extra = armed(2, 1, Power::Difficulty);
            check(extra.advance(68000), "Extra pick");
            banner(extra, stale, "PALHETADA EXTRA", "O RIFF DE JÔ GANHOU UMA NOTA", -1);
        }
    std::cout << frames << " frames, " << checks << " checks, widths " << titleWidth << "/200, "
              << lineWidth << "/276, min gap " << gap << " px\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
