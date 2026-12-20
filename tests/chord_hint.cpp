// Offline probes of the real draw calls, with the fonts and palette from ui.h.
#include "../src/rhythm/session.h"
#include <algorithm>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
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
std::map<std::tuple<std::string, int>, Extent> cache;
Extent measure(const std::string &s, int size) {
    const auto key = std::tuple{s, size};
    if (auto found = cache.find(key); found != cache.end())
        return found->second;
    Extent result{0, size};
#ifdef _WIN32
    const auto n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, nullptr, 0);
    check(n > 1, "Invalid label");
    std::wstring wide(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, wide.data(), n);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-size * 2, 0, 0, 0, 400, TRUE, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, L"Impact");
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

enum C { black, white, red, cyan, yellow, green };
C ink = black;
int boxes = 0, maxWidth = 0, maxHeight = 0;
std::string label;
C alpha(C c, int opacity) {
    check(c == black && opacity == 215, "Changed feedback background");
    return c;
}
void box(int x, int y, int w, int h, C c) {
    check(++boxes == 1 && c == black && x == 14 && y == 533 && w == 278 && h == 54, "Changed feedback slot");
    for (int width : {1600, 1280}) {
        auto px = [&](int a) { return (a * width + 800) / 1600; };
        check(px(y) > px(253) && px(y + h) < px(608) && px(x + w) < px(310),
              "Overlaps stage points, score, highway or upper HUD");
    }
}
void txt(const std::string &s, int x, int y, int size, C tint, bool center, int limit) {
    check(boxes == 1 && label.empty() && x == 153 && y == 560 && size == 32 && center && limit == 256,
          "Changed feedback style");
    label = s;
    ink = tint;
    if (s.starts_with("ACORDE ")) {
        const auto [w, h] = measure(s, size);
        maxWidth = std::max(maxWidth, w);
        maxHeight = std::max(maxHeight, h);
        for (int width : {1600, 1280}) {
            auto px = [&](int a) { return (a * width + 800) / 1600; };
            check(px(w) <= px(limit) && px(y - h / 2) >= px(533) && px(y + (h + 1) / 2) <= px(587),
                  "Chord text clipped");
        }
    }
}
} // namespace

#include "../src/ui/chord_hint.h"

namespace {
using rhythm::Session;
using J = rhythm::Judgement;

void inspect(const Session &s, int t, const std::string &original, C color, const std::string &expected,
             C expectedInk) {
    label.clear();
    boxes = 0;
    const auto before = std::tuple{s.state, s.held, s.last, s.combo, s.score, s.hp, s.events};
    highwayui::drawHitFeedback(s, t, original, color);
    check(label == expected && boxes == int(!expected.empty()) && (!boxes || ink == expectedInk),
          "Wrong chord count or hidden judgement");
    check(before == std::tie(s.state, s.held, s.last, s.combo, s.score, s.hp, s.events),
          "Feedback changed gameplay");
    ++drawings;
}

void progress(int level, bool practice, bool assist, bool mirror) {
    constexpr int t = 37999;
    Session s;
    const int lanes = rhythm::rules[level].lanes;
    for (int count = 2; count <= lanes; ++count) {
        rhythm::Chart notes;
        for (int lane = 0; lane < count; ++lane)
            notes.push_back({t, lane, 0});
        s.reset(notes, level, 0, practice, assist);
        if (mirror)
            s.mirror(34000, 38000, 1);
        rhythm::Keys keys{};
        int now = t;
        for (int lane = 0; lane < count; ++lane, now += 5) {
            const int physical = s.button(lane, t);
            check(physical == (mirror ? lanes - 1 - lane : lane), "Changed input mapping");
            keys[physical] = true;
            check(s.step(now, keys).last == J::Perfect, "Lost finger");
            const bool done = lane + 1 == count;
            inspect(s, now, "PERFEITO!", yellow,
                    done ? "PERFEITO!" : "ACORDE " + std::to_string(lane + 1) + "/" + std::to_string(count),
                    done ? yellow : white);
        }
        inspect(s, s.last + 469, "PERFEITO!", yellow, "PERFEITO!", yellow);
        inspect(s, s.last + 470, "PERFEITO!", yellow, {}, black);
    }

    s.reset({{t, 0, 0}, {t, 1, 0}}, level, 0, practice, assist);
    const auto edge = t + s.window();
    const auto original = assist ? "QUASE!" : "BOA!";
    const auto tint = assist ? green : cyan;
    check(s.step(edge, {true}).last == (assist ? J::Assisted : J::Good), "Late first finger");
    inspect(s, edge - 1, original, tint, {}, black);
    inspect(s, edge, original, tint, "ACORDE 1/2", white);
    const int end = edge + rhythm::chordGraceMs;
    inspect(s, end, original, tint, "ACORDE 1/2", white);
    auto passed = s;
    check(passed.step(end + 1, {true}).last == J::Passed, "No expiry");
    inspect(passed, end + 1, "PASSOU", red, "PASSOU", red);
    check(s.step(end, {true, true}).last == (assist ? J::Assisted : J::Good), "Grace lost");
    inspect(s, end, original, tint, original, tint);
}

void priority() {
    Session s;
    s.reset({{1000, 0, 0}, {1000, 1, 0}, {1100, 2, 0}}, 0);
    check(s.step(1000, {true}).last == J::Perfect, "Partial pick");
    inspect(s, 1000, "PERFEITO!", yellow, "ACORDE 1/2", white);
    for (auto msg : {"ERROU!", "SEGURE!", "PASSOU", "PERDEU A EXTRA"})
        inspect(s, 1000, msg, red, msg, red);
    inspect(s, 1000, "EXTRA PERFEITA!", yellow, "EXTRA PERFEITA!", yellow);
    inspect(s, 1000, "ACERTOU A EXTRA!", cyan, "ACERTOU A EXTRA!", cyan);
    check(s.step(1100, {true, false, true}).last == J::Perfect, "Second group");
    inspect(s, 1100, "PERFEITO!", yellow, "PERFEITO!", yellow);
    s.reset({{1000, 0, 0}, {1000, 1, 0}}, 2);
    check(s.step(1000, {true, false, true}).last == J::Wrong, "Stray button");
    inspect(s, 1000, "ERROU!", red, "ERROU!", red);
}
} // namespace

int main() try {
    for (int level = 0; level < rhythm::levels; ++level)
        for (bool practice : {false, true})
            for (bool assist : {false, true})
                for (bool mirror : {false, true})
                    progress(level, practice, assist, mirror);
    priority();
    std::cout << "Chord hint: " << drawings << " draws, " << checks << " checks, " << cache.size()
              << " labels, " << maxWidth << "x" << maxHeight << " max in 256x54\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
