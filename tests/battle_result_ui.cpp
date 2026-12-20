// Result geometry with the game's fonts. No surface, game state or sound.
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
enum C { white, black, red, yellow, cyan, dim };
constexpr C paint[] = {red, white, yellow, cyan, dim};
constexpr float skyline = 207, hitY = 754;
bool pad = false;
int frames = 0, canvas = 1600, gap = 1600, maxReason = 0;
void check(bool ok, const char *message) {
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
void outline(double, double, double, double, C) {
}
void box(double, double, double, double, C) {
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

std::vector<Field> fields;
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
    check(rect.left >= px(358) && rect.top >= px(97) && rect.right <= px(1242) && rect.bottom <= px(787),
          "Outside panel");
    for (const auto &field : fields)
        check(!rect.touches(field.r), "Text overlap");
    if (y == 565) {
        check(x == 800 && size == 22 && limit == 760, "Wrong reason slot");
        maxReason = std::max(maxReason, w);
    }
    if (y == 610)
        gap = std::min(gap, px(660) - rect.bottom);
    fields.push_back({rect, color, text});
}
void small(const string &s, int x, int y, int size, C c, bool center, int limit) {
    txt(s, x, y, size, c, center, limit, false);
}
void chip(int x, int y, int w, int h, const string &s, bool selected, int size) {
    check(x == (selected ? 417 : 818) && y == 660 && w == 365 && h == 72, "Changed result controls");
    const auto r = project(x, y, w, h);
    for (const auto &f : fields)
        check(!r.touches(f.r), "Control obscured");
    txt(s, x + w / 2, y + h / 2, size, selected ? black : white, true, w - 12);
}
} // namespace
#include "../src/ui/duel_hud.h"

namespace {
bool has(const string &s, C color) {
    return std::ranges::any_of(fields, [&](const auto &f) { return f.text == s && f.ink == color; });
}
void inspect(bool career, bool won, bool tied, int hp, int other, int left, int right, int p, int q, bool out,
             const char *expected, int decisive = 0) {
    ++frames;
    fields.clear();
    showduel::drawDuelResult(won, tied, hp, other, left, right, p, q, career, out);
    check(has(tied ? "EMPATE" : won ? "VOCÊ VENCEU" : "JÔ VENCEU", black), "Outcome");
    check(has(expected, decisive ? yellow : white), "Wrong explanation");
    check(has("ATAQUES COMPLETOS", decisive == 1 ? yellow : white) &&
              has("PERFEITOS", decisive == 2 ? yellow : white),
          "Wrong highlighted criterion");
    check(has(string(pad ? "X    " : "ENTER    ") + (career && !tied ? "CONTINUAR" : "REVANCHE"), black) &&
              has(string(pad ? "CÍRCULO    " : "ESC    ") + (career ? "SAIR DO ENSAIO" : "SETLIST"), white),
          "Wrong destinations");
}
} // namespace
int main() try {
    for (int size : {1600, 1280}) {
        canvas = size;
        for (bool controller : {false, true}) {
            pad = controller;
            for (bool career : {false, true}) {
                inspect(career, false, false, 0, 72, 44, 14, 42, 4, true, "Seu desempenho chegou a zero");
                inspect(career, true, false, 53, 0, 11, 22, 9, 6, true, "O desempenho de Jô chegou a zero");
                inspect(career, false, true, 0, 0, 17, 9, 10, 5, true, "Os dois zeraram o desempenho");
                // Reproduced when a stray eliminated the player on a pending extra pick.
                inspect(career, false, false, 2, 100, 100, 98, 96, 92, true, "Seu desempenho chegou a zero");
                inspect(career, false, false, 2, 2, 101, 100, 96, 95, true, "Seu desempenho chegou a zero");
                inspect(career, false, false, 2, 100, 100, 98, 96, 92, false, "Desempenho final");
                inspect(career, true, false, 100, 100, 100, 99, 84, 86, false,
                        "Desempate por ataques completos", 1);
                inspect(career, false, false, 100, 100, 100, 100, 79, 80, false,
                        "Desempate por ataques perfeitos", 2);
                inspect(career, false, true, 100, 100, 89, 89, 75, 75, false,
                        "Mesmo desempenho, ataques completos e perfeitos");
            }
        }
    }
    std::cout << frames << " result panels, " << widths.size() << " GDI metrics, reason <= " << maxReason
              << " px, controls clear by " << gap << " px\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
