// UI contract only. Instrument the chapter's real draw calls without a window.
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
int checks = 0, drawings = 0, selectedY = -1;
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

struct Label {
    std::string text;
    int x, y, w, h;
};
std::vector<Label> labels;
enum C { black, white, dim, cyan, yellow };
bool pad = false;
constexpr int menuArt = 0;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int x, int y, int w, int h, C) {
    check(x >= 0 && y >= 0 && x + w <= 1600 && y + h <= 900, "Panel outside canvas");
}
void tape(int x, int y, int w, int h) {
    box(x, y, w, h, yellow);
}
void txt(const std::string &s, int x, int y, int size, C, bool centered, int limit, bool heavy = true) {
    const auto [w, h] = measure(s, size, heavy);
    if (w > limit)
        throw std::runtime_error(s + " too wide: " + std::to_string(w) + " > " + std::to_string(limit));
    x -= centered ? w / 2 : 0;
    y -= h / 2;
    for (const auto &other : labels)
        if (x < other.x + other.w && other.x < x + w && y < other.y + other.h && other.y < y + h)
            throw std::runtime_error("Text overlap: " + s + " / " + other.text);
    labels.push_back({s, x, y, w, h});
}
void small(const std::string &s, int x, int y, int size, C c, bool centered, int limit) {
    txt(s, x, y, size, c, centered, limit, false);
}
void chip(int x, int y, int w, int h, const std::string &s, bool active, int size) {
    check(x == 96 && (y == 577 || y == 668) && w == 758 && h == 76, "Button geometry");
    txt(s, x + w / 2, y + h / 2, size, white, true, w - 12);
    check(labels.back().h < h, "Button height");
    if (active)
        selectedY = y;
}
} // namespace

#include "../src/ui/garage_tape.h"
#include "../src/career/betim_recap.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using career::betim::events::History;
using career::betim::events::Id;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;

using betimui::garageTapeCut;
using betimui::Panel;
using tour::garage::Controller;
using tour::garage::Cut;
using tour::setlist::Catalog;
using Key = betimui::Command;
const std::array<std::string, 2> available{"Betim", "Asfalto"};
const std::array<std::string, 2> duplicate{"Asfalto", "Asfalto"};

Panel inspect(const Controller &room, Catalog catalog, int cursor, int count) {
    const auto history = room.history();
    const auto phase = room.phase();
    const auto p = betimui::garageTapePanel(room, catalog, cursor);
    check(p.count() == count, "Wrong number of options");
    if (!count) {
        labels.clear();
        betimui::draw(p, 0);
        check(!p.visible && labels.empty() && p.hit(96, 577) == Panel::noHit, "Hidden card was clickable");
        return p;
    }
    const auto story = riffstorm::stage::betim::tape::prepare(history);
    check(p.place.starts_with("CONTAGEM") && p.title.starts_with("ASFALTO") && p.context == story.terms &&
              p.detail.find("sem envio") != p.detail.npos && p.detail.find("pendente") != p.detail.npos &&
              p.notice.find("carreira salva") != p.notice.npos,
          "Wrong location, payment or approval");
    check(p.cash == betimui::money(history.balance()) &&
              p.guitar.starts_with(history.visit()->journey().chapter().guitar == 2 ? "Guitarra 02"
                                                                                    : "Guitarra 01"),
          "Wrong band card");
    if (count == 1) {
        check(p.command(0) == Key::Back && p.command(1) == Key::None &&
                  p.buttons[0].text == "SAIR DO ENSAIO" && p.buttons[1].text.empty() &&
                  p.amp == "ENSAIO INDISPONÍVEL",
              "Unplayable cut remained clickable");
    } else {
        const auto line = story.take(garageTapeCut(p.move(cursor, 0)));
        check(p.speech == line.speech && p.continuation == line.continuation && p.role.starts_with("NINA"),
              "Cursor and dialogue differ");
        check(p.command(0) == Key::Skip && p.command(1) == Key::Skip &&
                  p.buttons[0].text.starts_with("CURTA SEM SOLO") && p.buttons[0].text.ends_with("37 S") &&
                  p.buttons[1].text.starts_with("INTEGRAL COM SOLO") &&
                  p.buttons[1].text.ends_with("1 MIN 13 S"),
              "Short and full order or timing");
    }
    check(p.command(Panel::back) == Key::Back, "Footer");
    check(p.hit(95, 773) == Panel::back && p.move(0, -1) == count - 1 && p.move(count - 1, 1) == 0,
          "Back and navigation");
    check(p.hit(96, 577) == 0 && p.hit(853, 652) == 0 && p.hit(96, 653) == Panel::noHit &&
              p.hit(96, 668) == (count == 1 ? Panel::noHit : 1) && p.hit(96, 744) == Panel::noHit,
          "Click boundaries");
    for (bool controller : {false, true}) {
        pad = controller;
        selectedY = -1;
        labels.clear();
        betimui::draw(p, cursor, controller ? 2 : 0);
        ++drawings;
        check(selectedY == (cursor == 1 && count == 2 ? 668 : 577), "Selected button");
        check(labels.at(2).text == p.title && labels.at(3).text == p.role && labels.at(4).text == p.speech,
              "Dialogue order");
        std::size_t index = 5;
        for (const auto *text : {&p.continuation, &p.context, &p.detail, &p.notice})
            if (!text->empty())
                check(labels.at(index++).text == *text, "Quote or terms missing");
        for (int row = 0; row < count; ++row)
            check(labels.at(labels.size() - 2 - count + row).text == p.buttons[row].text &&
                      !p.buttons[row].text.empty(),
                  "Option label");
        check(labels.back().text.find(controller ? "X para" : "Enter para") != std::string::npos,
              "Input prompt");
    }

    check(room.phase() == phase && room.history().balance() == history.balance() &&
              std::ranges::equal(room.history().events(), history.events()),
          "Panel committed a take");
    return p;
}

void exercise(const Plan &plan, Amp amp, Slot slot) {
    const auto visit = Visit(plan.choose(Transport::LeaveWithBeto))
                           .soundcheck(amp)
                           .reply(Reply::PromiseSaturday)
                           .duel(Result::Won, slot)
                           .finishOpening()
                           .leave(Exit::Radio);
    const auto history = recap::evidence(plan, visit).record({Id::Contract, int(Route::Decline)});
    Controller room(history);
    for (int cursor : {0, 1, 2, -1}) {
        const auto missing = inspect(room, {}, cursor, 1);
        const auto ambiguous = inspect(room, duplicate, cursor, 1);
        check(missing.speech.find("indisponível") != missing.speech.npos &&
                  ambiguous.speech.find("mais de uma") != ambiguous.speech.npos,
              "Missing versus duplicated ID");
        inspect(room, Catalog(available).first(1), cursor, 1);
        inspect(room, available, cursor, 2);
    }
    for (int index : {0, 1}) {
        const auto p = inspect(room, Catalog(available).last(1), index, 2);
        const auto cut = garageTapeCut(p.hit(96, 577 + index * 91));
        const auto attempt = room.start(cut, available);
        check(attempt->cut == (index ? Cut::LongFullSolo : Cut::ShortNoLongSolo) &&
                  attempt->music.id == "Asfalto",
              "Click selected another track");
        inspect(room, available, index, 0);
        room.cancel(attempt);
        inspect(room, available, index, 2);
        const auto next = room.start(cut, available);
        rhythm::Session game;
        game.reset({{1000, 0, 0}}, 2);
        room.bind(next, game);
        game.step(1000, {true});
        const int duration = tour::arrangement::milliseconds(tour::garage::bounds(cut).outputFrames());
        check(room.report(next, "Asfalto", game, duration, duration, false), "Completed rehearsal");
        inspect(room, available, index, 0);
        check(room.back(), "Switch cut");
    }
    const auto retry = room.start(Cut::ShortNoLongSolo, available);
    rhythm::Session game;
    rhythm::Chart misses;
    for (int ms = 1000; ms < 4000; ms += 200)
        misses.push_back({ms, 0, 0});
    game.reset(misses, 2);
    room.bind(retry, game);
    game.step(5000, {});
    check(game.failed && room.report(retry, "Asfalto", game, 5000, 36866, true), "Failed rehearsal");
    inspect(room, available, 0, 0);
    check(room.back() && room.back(), "Exit menu");
    inspect(room, available, 1, 0);
    check(std::ranges::equal(history.events(), room.history().events()), "Rehearsal saved");
}
} // namespace
int main() {
    try {
        constexpr std::array<Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        constexpr std::array<Record, 3> second{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        check(garageTapeCut(-1) == Cut::Other && garageTapeCut(2) == Cut::Other, "Invalid row");
        for (const auto &plan : {Plan(first), Plan(second)})
            for (auto amp : {Amp::Jo, Amp::Own})
                for (auto slot : {Slot::Saturday, Slot::Sunday})
                    exercise(plan, amp, slot);
        std::cout << "Garage tape UI OK: " << drawings << " layouts, " << cache.size() << " labels, "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}