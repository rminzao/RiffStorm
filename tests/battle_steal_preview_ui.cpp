// Offline probes of the real draw calls, with the fonts and palette from ui.h.
#include "../src/battle/charge_transfer.h"
#include <cmath>
#include <array>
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
double background = 0, minText = 100;
int boxes = 0;
std::vector<std::string> textRows;
void box(int x, int y, int w, int h, C c) {
    check(++boxes == 1 && x > 1136 && y > 147 && x + w <= 1582 && y + h < 474,
          "Logo, song, highway or caption overlap");
    panel = {x, y, w, h};
    // White behind the overlay is the least favourable stage for bright text.
    const auto blend = [&](int value) { return 255 - c.a * (255 - value) / 255; };
    background = luminance({blend(c.r), blend(c.g), blend(c.b)});
}
void inside(Rect r, C c) {
    check(boxes && r.x >= panel.x && r.y >= panel.y && r.x + r.w <= panel.x + panel.w &&
              r.y + r.h <= panel.y + panel.h,
          "Mark outside panel");
    minText = std::min(minText, (luminance(c) + .05) / (background + .05));
    check(c.a == 255 && minText >= 4.5, "Low contrast on a bright stage");
    for (const auto &o : labels)
        check(r.x + r.w <= o.x || r.y + r.h <= o.y || o.x + o.w <= r.x || o.y + o.h <= r.y, "Text collision");
}
void txt(const std::string &s, int x, int y, int size, C c, bool center, int maxW, bool heavy = true) {
    const auto [w, h] = measure(s, size, heavy);
    if (w > maxW)
        throw std::runtime_error(s + " too wide " + std::to_string(w) + " > " + std::to_string(maxW));
    const Rect rect{x - (center ? w / 2 : 0), y - h / 2, w, h};
    inside(rect, c);
    textRows.push_back(s);
    labels.push_back(rect);
}
void small(const std::string &s, int x, int y, int size, C c, bool center, int maxW) {
    txt(s, x, y, size, c, center, maxW, false);
}
} // namespace

#include "../src/ui/steal_preview.h"

namespace {
using namespace battle;
using showduel::StealCue;
using showduel::stealPreviewCue;
void layout(const StealCue &cue) {
    boxes = 0;
    labels.clear();
    textRows.clear();
    showduel::drawStealCue(cue);
    if (!cue.visible()) {
        check(boxes == 0 && textRows.empty(), "Hidden offer drawn");
        return;
    }
    ++drawings;
    check(boxes == 1 && labels.size() == 8 && textRows[0] == cue.title && textRows[1] == cue.detail,
          "Panel layout");
    for (int i = 0; i < 2; ++i)
        check(textRows[2 + 3 * i] == (i ? "JÔ" : "VOCÊ") &&
                  textRows[3 + 3 * i] ==
                      std::to_string(cue.balances[i]) + " / " + std::to_string(Duel::maxCharges) &&
                  textRows[4 + 3 * i] == cue.change[i],
              "Charge row mismatch");
}
void hidden(const StealCue &cue) {
    check(cue == StealCue{}, "Stale card");
    layout(cue);
}

Duel opening(int level, int round, int turns, int human, int rival, bool allowReverse) {
    Duel duel({level, 100, true}, {level, 100, allowReverse}, turns);
    const int base = Duel::introMs + round * Duel::roundMs;
    int index = 0;
    // Resolve actual charging groups. Four in sequence grant one charge,
    // the complete phrase grants two, and an empty phrase grants none.
    for (int bar = 0; bar < 4; ++bar)
        for (int offset : {0, 250, 500, 750, 1500, 1750}) {
            if ((offset == 250 && level == 0) || (offset == 750 && level < 3) ||
                (offset == 1750 && level < 4))
                continue;
            for (auto side : {Side::Player, Side::Rival}) {
                const int count = side == Side::Player ? human : rival;
                if (count == 2 || (count == 1 && index < 4))
                    check(duel.judge(side, base + bar * 2000 + offset, rhythm::Judgement::Good),
                          "Charging group");
            }
            ++index;
        }
    check(duel.advance(base + Duel::armAt - 1), "Before selection");
    hidden(stealPreviewCue(duel, true));
    check(duel.advance(base + Duel::armAt) && duel.view(Side::Player).charges == human &&
              duel.view(Side::Rival).charges == rival,
          "Charging total");
    return duel;
}

void exercise(int level, int round, int turns, int human, int rival) {
    auto duel = opening(level, round, turns, human, rival, true);
    const auto a = duel.view(Side::Player), b = duel.view(Side::Rival);
    hidden(stealPreviewCue(duel, false));
    const auto cue = stealPreviewCue(duel, true);
    if (!(round % 2)) {
        hidden(cue);
        return;
    }
    check(cue.visible() && cue.balances == std::array{human, rival} && cue.detail == "Armar custa 1 carga.",
          "Preview balance or cost");
    check(cue.title == (human ? "ROUBO DE CARGA" : "ROUBO INDISPONÍVEL") &&
              cue.change[0] == (human == 0   ? "Falta 1 carga"
                                : human == 1 ? "Sobram 0 cargas"
                                             : "Sobra 1 carga"),
          "Wrong player balance");
    check(cue.change[1] == (!rival  ? "Sem carga livre"
                            : human ? "1 carga em risco"
                                    : "Sem risco agora"),
          "Wrong amount at risk");
    layout(cue);
    const auto disabled = opening(level, round, turns, human, rival, false);
    check(cue == stealPreviewCue(disabled, true) && a == duel.view(Side::Player) &&
              b == duel.view(Side::Rival),
          "Selection leaked defence or spent a charge");
    duel.pause();
    hidden(stealPreviewCue(duel, true));
    duel.resume();
    const int closes = Duel::introMs + round * Duel::roundMs + Duel::guardAt;
    check(duel.advance(closes - 1) && stealPreviewCue(duel, true) == cue, "Early close");
    if (human) {
        auto committed = duel;
        check(committed.attack(Side::Player, Power::Riff), "Arm");
        hidden(stealPreviewCue(committed, true));
    }
    auto failed = duel;
    check(failed.fail(Side::Rival), "End");
    hidden(stealPreviewCue(failed, true));
    check(duel.advance(closes), "Close");
    hidden(stealPreviewCue(duel, true));
    check(duel.advance(duel.end()), "Finish");
    hidden(stealPreviewCue(duel, true));
}
} // namespace
int main() {
    try {
        for (int level = 0; level < rhythm::levels; ++level)
            for (int turns : {2, 4})
                for (int round = 0; round < turns; ++round)
                    for (int human = 0; human <= Duel::maxCharges; ++human)
                        for (int rival = 0; rival <= Duel::maxCharges; ++rival)
                            exercise(level, round, turns, human, rival);
        std::cout << "Steal preview UI OK: " << drawings << " layouts, " << cache.size() << " metrics, "
                  << minText << " contrast, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}