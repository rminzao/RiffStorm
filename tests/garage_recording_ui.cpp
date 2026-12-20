// Offline probes of the real draw calls, with the fonts and palette from ui.h.
#include "../src/game/garage_take.h"
#include "../src/career/betim_recap.h"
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
constexpr C white{255, 241, 208}, black{12, 11, 12}, cyan{0, 232, 248};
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

Rect panel{};
int boxes = 0, edge = 0;
std::vector<std::string> labels;
std::array<Extent, 2> maximum{};
double background = 0, contrast = 100;

void box(int x, int y, int w, int h, C c) {
    check(++boxes == 1 && x >= 0 && y >= 0 && x + w <= 1600 && y + h <= 900, "Card outside window");
    panel = {x, y, w, h};
    // The full moving sprite envelopes in palco.h. The remaining bounds
    // cover the song stack, stage score, microphone, highway and live HUD.
    constexpr Rect occupied[] = {{611, 22, 378, 378},  {72, 137, 545, 551},   {1053, 123, 531, 537},
                                 {1272, 12, 310, 135}, {18, 14, 428, 239},    {14, 533, 278, 54},
                                 {10, 608, 286, 266},  {1294, 574, 291, 303}, {310, 207, 980, 693},
                                 {555, 424, 490, 73},  {1170, 166, 412, 160}, {1226, 474, 356, 84}};
    for (const Rect &r : occupied)
        check(x + w <= r.x || y + h <= r.y || r.x + r.w <= x || r.y + r.h <= y, "Overlap with stage or HUD");
    const auto blend = [&](int v) { return 255 - c.a * (255 - v) / 255; };
    background = luminance({blend(c.r), blend(c.g), blend(c.b)});
    edge = y;
}
void txt(const std::string &s, int x, int y, int size, C c, bool centered, int limit, bool heavy = true) {
    const auto row = labels.size();
    check(boxes == 1 && row < 2 && centered && heavy == (row == 0), "Wrong label placement");
    const Extent e = measure(s, size, heavy);
    const int left = x - e.w / 2, top = y - e.h / 2;
    check(e.w <= limit && left >= panel.x && left + e.w <= panel.x + panel.w && top >= edge &&
              top + e.h <= panel.y + panel.h,
          "Text collision or scaled label");
    edge = top + e.h;
    contrast = std::min(contrast, (luminance(c) + .05) / (background + .05));
    check(c.a == 255 && contrast >= 4.5, "Unreadable against stage light");
    maximum[row].w = std::max(maximum[row].w, e.w);
    maximum[row].h = std::max(maximum[row].h, e.h);
    labels.push_back(s);
}
void small(const std::string &s, int x, int y, int size, C c, bool centered, int limit) {
    txt(s, x, y, size, c, centered, limit, false);
}
} // namespace

#include "../src/ui/garage_recording.h"

namespace {
using namespace tour::garage;
using namespace career::betim;
using enum career::v1::Event;
using events::Id;
const std::array<std::string, 1> catalog{"Asfalto"};
struct Snapshot {
    int now, duration;
    bool active;
};
void probe(const Controller &room, const Attempt &take, const rhythm::Session &game, Snapshot audio,
           bool paused, bool expected) {
    const auto phase = room.phase();
    const auto active = room.current();
    const auto generation = game.generation();
    const auto cue = betimui::garageRecording(room, take, game, audio, paused);
    check(cue.visible() == expected, "Wrong rehearsal visibility");
    labels.clear();
    boxes = 0;
    betimui::drawGarageRecording(cue);
    if (expected) {
        ++drawings;
        check(labels.size() == 2 && labels[0] == "ENSAIO   /   CONTAGEM" &&
                  labels[1] == (take->cut == Cut::LongFullSolo ? "COM SOLO" : "CURTA"),
              "Unexpected claim or cut");
    } else
        check(!boxes && labels.empty(), "Hidden card issued draw calls");
    check(room.phase() == phase && room.current() == active && generation == game.generation(),
          "Display mutation");
}
void exercise(const History &home, Cut cut, int level) {
    const auto frameCount = bounds(cut).outputFrames();
    const int end = tour::arrangement::milliseconds(frameCount);
    const int floorMs = int(std::int64_t{frameCount} * 1000 / tour::arrangement::rate);
    const auto other = cut == Cut::LongFullSolo ? Cut::ShortNoLongSolo : Cut::LongFullSolo;
    const int stale = tour::arrangement::milliseconds(bounds(other).outputFrames());
    Controller room(home);
    rhythm::Session game;
    const Snapshot live{1000, end, true};
    probe(room, {}, game, live, false, false);
    const auto take = room.start(cut, catalog);
    game.reset({{1000, 1, 300}}, level);
    // The host only publishes the token after bind succeeds.
    probe(room, {}, game, live, false, false);
    room.bind(take, game);
    probe(room, take, game, {-1, end, true}, false, false);
    probe(room, take, game, {0, end, true}, false, true);
    probe(room, take, game, {0, floorMs, true}, false, true);
    probe(room, take, game, {0, stale, true}, false, false);
    probe(room, take, game, {500, end, false}, false, false);
    probe(room, take, game, live, true, false);
    game.step(1000, {false, true});
    probe(room, take, game, live, false, true);
    game.step(1300, {});
    check(!room.report(take, "Asfalto", game, end - 1, end, true), "Ended early");
    probe(room, take, game, {end - 1, end, true}, false, true);
    probe(room, take, game, {end, end, true}, false, false);
    probe(room, take, game, {end, end, false}, false, false);
    check(room.report(take, "Asfalto", game, end, end, false), "Natural completion");
    probe(room, take, game, live, false, false);
    const auto retry = room.repeat(catalog);
    rhythm::Chart missed;
    for (int t = 1000; t < 9000; t += 400)
        missed.push_back({t, 0, 0});
    game.reset(missed, level);
    room.bind(retry, game);
    probe(room, take, game, live, false, false);
    probe(room, retry, game, live, false, true);
    game.step(11000, {});
    check(game.failed, "Expected elimination");
    probe(room, retry, game, {11000, end, true}, false, false);
    check(room.report(retry, "Asfalto", game, 11000, end, true), "Failed completion");
    probe(room, retry, game, live, false, false);
    check(room.back(), "Return to cut selection");
    const auto pending = room.start(other, catalog);
    game.reset({{1000, 1, 300}}, level, 0, true);
    probe(room, pending, game, {0, stale, true}, false, false);
    room.cancel(pending);
    probe(room, pending, game, {0, stale, true}, false, false);
    check(room.exit(), "Exit rehearsal");
    probe(room, {}, game, live, false, false);
    check(home.balance() == room.history().balance() &&
              std::ranges::equal(home.events(), room.history().events()),
          "Rehearsal affected the route");
}
} // namespace
int main() try {
    constexpr std::array<career::itinerary::Record, 3> records{
        {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const career::itinerary::Plan plan(records);
    const auto band = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                          .soundcheck(Amp::Jo)
                          .reply(Reply::PromiseSaturday)
                          .duel(Result::Won, Slot::Saturday)
                          .finishOpening()
                          .leave(Exit::Radio);
    const auto home =
        recap::evidence(plan, band).record({Id::Contract, int(career::booking::Route::Decline)});
    for (auto cut : {Cut::ShortNoLongSolo, Cut::LongFullSolo})
        for (int level = 0; level < rhythm::levels; ++level)
            exercise(home, cut, level);
    std::cout << "Garage badge: " << checks << " checks, " << drawings << " layouts, max " << maximum[0].w
              << "x" << maximum[0].h << " and " << maximum[1].w << "x" << maximum[1].h << ", contrast "
              << contrast << "\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
