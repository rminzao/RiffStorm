// Record the actual 1600 x 900 overlay calls without opening SDL or playing audio.
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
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
int checks = 0, frames = 0;
void check(bool ok, const char *why) {
    ++checks;
    if (!ok)
        throw std::runtime_error(why);
}

struct Rect {
    int x, y, w, h;
    bool contains(Rect r) const { return x <= r.x && y <= r.y && r.x + r.w <= x + w && r.y + r.h <= y + h; }
    bool overlaps(Rect r) const { return x < r.x + r.w && r.x < x + w && y < r.y + r.h && r.y < y + h; }
};
enum C { black, cyan, white, yellow };
C alpha(C color, int) {
    return color;
}
struct Label {
    Rect bounds;
    std::string text;
    C tint;
};
std::vector<Rect> boxes;
std::vector<Label> labels;

void box(int x, int y, int w, int h, C) {
    boxes.push_back({x, y, w, h});
}

void txt(const std::string &text, int x, int y, int size, C tint, bool centered, int limit,
         bool heavy = true) {
    check(centered && !text.empty(), "Centered text");
    int w = limit, h = size;
#ifdef _WIN32
    // Match the two-times GDI raster size and padding from ui.h::makeLabel.
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, nullptr, 0);
    check(count > 1, "Invalid UTF-8");
    std::wstring word(count, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, word.data(), count);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-2 * size, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE extent{};
    const bool measured = font && old && GetTextExtentPoint32W(dc, word.c_str(), count - 1, &extent);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    check(measured, "GDI metrics");
    w = (extent.cx + size + 1) / 2;
    h = (extent.cy + 5) / 2;
#else
    (void)heavy;
#endif
    check(w <= limit, "Text compressed");
    const Rect line{x - w / 2, y - h / 2, w, h};
    for (const auto &other : labels)
        check(!line.overlaps(other.bounds), "Two labels overlap");
    labels.push_back({line, text, tint});
}

void small(const std::string &text, int x, int y, int size, C tint, bool centered, int limit) {
    txt(text, x, y, size, tint, centered, limit, false);
}
} // namespace

#include "../src/ui/betim_cues.h"

namespace {
using namespace riffstorm::stage::betim;
using betimui::highwayCue;
using betimui::HighwayCue;

Rect rect(betimui::CueBox b) {
    return {b.x, b.y, b.w, b.h};
}

void layout() {
    const auto bounds = rect(HighwayCue::bounds);
    check(Rect{0, 0, 1600, 900}.contains(bounds), "Off screen");
    // Reserve the whole bounds of each independent HUD region, including
    // the lower corner gauge and the optional Showman / microphone strip.
    constexpr std::array<Rect, 7> reserved{{{18, 14, 428, 239},
                                            {464, 12, 672, 174},
                                            {1272, 12, 310, 135},
                                            {10, 533, 286, 341},
                                            {1294, 574, 291, 303},
                                            {555, 424, 490, 73},
                                            {0, 700, 1600, 200}}};
    for (auto r : reserved)
        check(!bounds.overlaps(r), "Over a HUD element");
    // Right edge of the five-lane highway at the lowest y covered by this cue.
    const float edge = 800 + 2.5f * (34 + .202f * (bounds.y + bounds.h - 207));
    check(bounds.x > edge + 100, "Too close to a note or its glow");
}

void inspect(HighwayCue cue) {
    boxes.clear();
    labels.clear();
    betimui::drawCue(cue);
    if (!cue.visible()) {
        check(boxes.empty() && labels.empty(), "Hidden overlay drew something");
        return;
    }
    ++frames;
    const Rect panel = rect(HighwayCue::bounds);
    check(!boxes.empty() && boxes.front().contains(panel), "Missing backing");
    for (const auto &boxBounds : boxes)
        check(panel.contains(boxBounds), "Bar outside panel");
    for (const auto &label : labels)
        check(panel.contains(label.bounds), "Caption outside panel");
    if (cue.activeBeat == -1) {
        check(boxes.size() == 1 && labels.size() == 2 && labels[0].text == "NO CANTO DO PALCO" &&
                  labels[1].text == "Lia solta o ar e baixa os ombros.",
              "Wrong tail caption");
        return;
    }
    check(labels.size() == 5 && labels.front().text == "NINA   /   CONTAGEM", "Count title");
    check(boxes.size() == (cue.underline ? 3u : 2u), "Unexpected motion");
    constexpr std::array expected{"1", "2", "VAZIO", "4"};
    for (int i = 0; i < 4; ++i) {
        const auto &line = labels[i + 1];
        const Rect cell = rect(HighwayCue::beatBox(i));
        check(line.text == expected[i] && cell.contains(line.bounds), "Missing beat or suppressed rest");
        const bool current = i == cue.activeBeat;
        check((line.tint == black) == current && boxes[1].contains(cell) == current, "Wrong highlight");
    }
}

void hidden(const Sequence &s) {
    for (bool moving : {false, true}) {
        auto cue = highwayCue(s, moving);
        check(!cue.visible(), "Unexpected caption outside career windows");
        inspect(cue);
    }
}

Sequence careerTake() {
    Sequence s({Mode::Career});
    hidden(s);
    check(s.skip() && s.choose(Reply::InviteLia) && s.skip(), "Set up backstage");
    hidden(s);
    check(s.start(), "Start rehearsal");
    return s;
}

void countIn() {
    auto s = careerTake();
    for (int ms : {0, 249, 499, 500, 999, 1000, 1250, 1499, 1500, 1999}) {
        check(s.track(ms), "Count clock");
        const auto still = highwayCue(s, false), moving = highwayCue(s, true);
        check(still.activeBeat == ms / 500 && moving.activeBeat == still.activeBeat && !still.underline,
              "Beat boundary or disabled motion");
        check(moving.underline == (ms % 500) * 80 / 500, "Motion must use the song clock");
        inspect(still);
        inspect(moving);
        s.pause(true);
        check(!s.track(ms + 500) && highwayCue(s, true) == moving && highwayCue(s, false) == still,
              "Count changed on pause");
        s.pause(false);
    }
    for (int ms :
         {2000, 16000, 26000, 34000, 38000, 58000, 66000, 70000, 79880, 79999, 80000, 81999, 82000}) {
        check(s.track(ms), "Clock outside captions");
        hidden(s); // At 80 s a result is required for a reaction.
    }
}

void endings() {
    for (auto result : {Result::Win, Result::Loss, Result::Tie}) {
        auto s = careerTake();
        check(s.track(79999), "Last attack");
        hidden(s);
        check(s.track(80000, result), "Main result");
        for (int ms : {80000, 81000, 81999}) {
            check(s.track(ms), "Tail clock");
            if (result == Result::Tie) {
                hidden(s);
                continue;
            }
            const auto cue = highwayCue(s, true);
            check(cue.visible() && cue.activeBeat == -1 && highwayCue(s, false) == cue,
                  "Missing Lia reaction");
            inspect(cue);
            s.pause(true);
            check(!s.track(82000) && highwayCue(s, true) == cue, "Early end during pause");
            s.pause(false);
        }
        check(s.track(82000), "End at 82 seconds");
        hidden(s);
        for (int ms : {22000, 79999}) {
            auto eliminated = careerTake();
            check(eliminated.track(ms, result) && !eliminated.playing(), "Cut to results");
            hidden(eliminated);
            check(!eliminated.track(80000, result), "Reopened a closed visit");
            hidden(eliminated);
        }
    }
}

void otherModes() {
    Sequence freeTake({});
    Sequence rematch({Mode::Rematch, Arrival::Van, 1, false, Saturday::Jo});
    check(rematch.skip() && rematch.start(), "Start rematch");
    for (auto *s : {&freeTake, &rematch}) {
        for (int ms : {0, 1000, 1999, 2000, 79999}) {
            check(s->track(ms), "Other mode clock");
            hidden(*s);
        }
        check(s->track(80000, Result::Win), "Other mode result");
        hidden(*s);
    }
}
} // namespace

int main() {
    try {
        layout();
        countIn();
        endings();
        otherModes();
        std::cout << "Betim cues OK: " << frames << " overlays, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
