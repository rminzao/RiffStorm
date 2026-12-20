// Offline probes of the real draw calls, with the fonts and palette from ui.h.
#include "../src/rhythm/session.h"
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

enum C { black, cyan };
C alpha(C c, int opacity) {
    check(c == black && opacity >= 230, "Logo shining through");
    return c;
}
struct Rect {
    int x, y, w, h;
    bool overlaps(Rect other) const {
        return x < other.x + other.w && other.x < x + w && y < other.y + other.h && other.y < y + h;
    }
    bool contains(Rect other) const {
        return x <= other.x && y <= other.y && x + w >= other.x + other.w && y + h >= other.y + other.h;
    }
    Rect scaled() const {
        auto px = [](int n) { return (n * 4 + 2) / 5; };
        return {px(x), px(y), px(x + w) - px(x), px(y + h) - px(y)};
    }
};
Rect strip{};
int boxes = 0, maxWidth = 0, maxHeight = 0;
std::string label;
void box(int x, int y, int w, int h, C c) {
    strip = {x, y, w, h};
    check(++boxes == 1 && c == black && Rect{1272, 95, 310, 52}.contains(strip), "Outside lower logo strip");
    constexpr Rect other[] = {
        {1010, 14, 246, 64},   // Garage recording
        {464, 12, 672, 174},   // Duel HUD
        {1170, 166, 412, 160}, // Cut, steal or repair card
        {1226, 474, 356, 84},  // Career caption
        {510, 22, 580, 80},    // Practice
        {310, 207, 980, 693},  // Highway and physical labels
        {235, 809, 1130, 56}   // Standard toast
    };
    for (auto area : other)
        check(!strip.overlaps(area) && !strip.scaled().overlaps(area.scaled()), "HUD collision");
}
void txt(const std::string &s, int x, int y, int size, C tint, bool center, int limit) {
    check(boxes == 1 && label.empty() && center && tint == cyan, "Wrong notice style");
    const auto [w, h] = measure(s, size, true);
    Rect text{x - w / 2, y - h / 2, w, h};
    check(w <= limit && strip.contains(text) && strip.scaled().contains(text.scaled()), "Clipped stage name");
    maxWidth = std::max(maxWidth, w);
    maxHeight = std::max(maxHeight, h);
    label = s;
}
} // namespace

#include "../src/ui/stage_notice.h"

namespace {
void inspect(const show::StageNotice &card, std::uint64_t now, const rhythm::Session &game,
             const std::string &expected = {}) {
    boxes = 0;
    label.clear();
    card.draw(now, game.generation());
    ++drawings;
    check(label == expected && boxes == int(!expected.empty()), "Stale or missing F8 notice");
}
} // namespace

int main() try {
    show::StageNotice card;
    rhythm::Session game;
    game.reset({{2000, 0, 0}}, 2);
    // Session time can be frozen during pause. Only the UI clock expires this hint.
    constexpr auto start = std::uint64_t{1} << 32;
    inspect(card, start, game);
    card.announce(false, start, game.generation());
    inspect(card, start - 1, game);
    inspect(card, start, game, "PALCO ESTÁTICO");
    inspect(card, start + 2299, game, "PALCO ESTÁTICO");
    inspect(card, start + 2300, game);
    card.announce(false, start + 3000, game.generation());
    card.announce(true, start + 3500, game.generation());
    inspect(card, start + 3500, game, "PALCO ANIMADO");
    inspect(card, start + 5300, game, "PALCO ANIMADO");
    inspect(card, start + 5799, game, "PALCO ANIMADO");
    inspect(card, start + 5800, game);
    card.announce(true, start + 6000, game.generation());
    game.reset({{2000, 0, 0}}, 2);
    inspect(card, start + 6001, game);
    card.announce(false, start + 6002, game.generation());
    inspect(card, start + 6002, game, "PALCO ESTÁTICO");
    std::cout << "F8 stage notice: " << drawings << " frames, " << checks << " checks, max " << maxWidth
              << "x" << maxHeight << " px\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
