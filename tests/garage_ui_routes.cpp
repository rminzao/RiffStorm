#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#include "../src/input/focus.h"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

// Capture focus from the actual career renderer. No SDL window, device or
// audio driver is initialized. Event dispatch itself remains a host test.
namespace {
int checks = 0;
void check(bool ok, const char *what) {
    ++checks;
    if (!ok)
        throw std::runtime_error(what);
}
enum C { black, white, dim, cyan, yellow };
bool pad = false;
constexpr int menuArt = 0;
std::vector<std::string> chipLabels;
int activeChip = -1;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int, int, int, int, C) {
}
void tape(int, int, int, int) {
}
void txt(const std::string &, int, int, int, C, bool, int) {
}
void small(const std::string &, int, int, int, C, bool, int) {
}
void chip(int x, int y, int w, int h, const std::string &label, bool active, int size) {
    const auto index = int(chipLabels.size());
    check(x == 96 && y == 577 + 91 * index && w == 758 && h == 76 && size == 31, "Chip geometry");
    if (active)
        activeChip = index;
    chipLabels.push_back(label);
}
} // namespace

#include "../src/ui/garage_tape.h"
#include "../src/ui/garage_take_result.h"
#include "../src/career/betim_recap.h"

namespace {
using namespace tour::garage;
using betimui::Command;
using betimui::garageTakeResult;
using betimui::garageTapeCut;
using betimui::garageTapePanel;
using betimui::Panel;
using career::betim::events::Id;
const std::array<std::string, 2> catalog{"Asfalto", "Betim"};

History refusal() {
    using namespace career::betim;
    using enum career::v1::Event;
    constexpr std::array<career::itinerary::Record, 3> records{
        {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const career::itinerary::Plan plan(records);
    const auto band = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                          .soundcheck(Amp::Jo)
                          .reply(Reply::PromiseSaturday)
                          .duel(Result::Won, Slot::Saturday)
                          .finishOpening()
                          .leave(Exit::Radio);
    return recap::evidence(plan, band).record({Id::Contract, int(career::booking::Route::Decline)});
}

void preserved(const Controller &room, const History &before) {
    const auto band = room.history().visit().value();
    check(std::ranges::equal(room.history().events(), before.events()) &&
              before.balance() == room.history().balance() &&
              band.date()->route() == career::booking::Route::Decline && !band.date()->receipt() &&
              !band.date()->departed() && band.owesJo() && band.liaWantsWrittenDeal(),
          "Tape invented a gig or changed the balance, debt or promise");
}

void focusEvents() {
    input::Focus focus;
    SDL_Event window{}, click{}, enter{}, button{}, unplug{};
    window.type = SDL_WINDOWEVENT;
    window.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    click.type = SDL_MOUSEBUTTONDOWN;
    click.button.button = SDL_BUTTON_LEFT;
    enter.type = SDL_KEYDOWN;
    enter.key.keysym.sym = SDLK_RETURN;
    button.type = SDL_CONTROLLERBUTTONDOWN;
    button.cbutton.button = SDL_CONTROLLER_BUTTON_A;
    unplug.type = SDL_CONTROLLERDEVICEREMOVED;
    unplug.cdevice.which = 17;
    check(focus.interrupted(window, 17) && focus.suppressed(), "Focus loss ignored");
    focus.nextBatch();
    check(focus.suppressed() && !focus.dispatchCommon(click) && !focus.dispatchCommon(enter) &&
              !focus.dispatchCommon(button),
          "Away still accepts input");
    check(focus.dispatchCommon(unplug) && focus.interrupted(unplug, 17) && !focus.interrupted(unplug, 22),
          "Wrong unplugged controller");
    window.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
    check(!focus.interrupted(window, 17) && !focus.away && focus.suppressed() &&
              !focus.dispatchCommon(click) && !focus.dispatchCommon(enter) && !focus.dispatchCommon(button),
          "Activation click or queued confirmation escaped");
    focus.nextBatch();
    check(!focus.suppressed() && focus.dispatchCommon(click) && focus.dispatchCommon(enter) &&
              focus.dispatchCommon(button),
          "New input batch remained blocked");
}

void drawFocus(const Panel &p, int cursor, int expected) {
    for (bool controller : {false, true}) {
        pad = controller;
        chipLabels.clear();
        activeChip = -1;
        betimui::draw(p, cursor);
        check(int(chipLabels.size()) == p.count() && activeChip == expected, "Unexpected active chip");
    }
}

void unavailable(const History &origin) {
    const std::array<std::string, 2> duplicate{"Asfalto", "Asfalto"};
    Controller room(origin);
    const auto initial = garageTapePanel(room, catalog);
    const int cursor = initial.move(0, 1);
    check(cursor == 1, "Initial selection");
    for (auto ids : {tour::setlist::Catalog{}, tour::setlist::Catalog(duplicate)}) {
        const auto p = garageTapePanel(room, ids, cursor);
        drawFocus(p, cursor, 0);
        check(p.count() == 1 && p.command(cursor) == Command::None &&
                  p.command(p.move(cursor, 0)) == Command::Back &&
                  p.command(p.hit(96, 577)) == Command::Back && p.hit(96, 668) == Panel::noHit,
              "Stale second row played a missing or ambiguous source");
    }
    check(initial.hit(95, 773) == Panel::back && initial.hit(330, 840) == Panel::back &&
              initial.hit(331, 840) == Panel::noHit && initial.hit(330, 841) == Panel::noHit &&
              initial.command(Panel::back) == Command::Back && room.back(),
          "Footer exit");
    check(!garageTapePanel(room, catalog).visible && !garageTakeResult(room, true).visible(),
          "Exited room still visible");
    preserved(room, origin);
}

void route(const History &origin, int row, bool mouse) {
    Controller room(origin);
    const auto first = garageTapePanel(room, catalog);
    drawFocus(first, 0, 0);
    const auto other = first.move(0, 1);
    check(first.move(0, -1) == other && first.move(other, -1) == 0 && first.move(other, 1) == 0,
          "Directional wrap");
    const auto y = 577 + 91 * row;
    const int cursor = mouse ? first.hit(445, y + 37) : first.move(other, row ? 0 : 1);
    check(cursor == row && first.hit(96, y) == row && first.hit(853, y + 75) == row &&
              first.hit(854, y) == Panel::noHit && first.hit(853, y + 76) == Panel::noHit,
          "Click region");
    const auto chosen = garageTapePanel(room, catalog, cursor);
    drawFocus(chosen, cursor, row);
    const auto cut = garageTapeCut(cursor);
    check(chosen.command(cursor) == Command::Skip &&
              cut == (row ? Cut::LongFullSolo : Cut::ShortNoLongSolo) && !room.current() &&
              !garageTakeResult(room, mouse).visible(),
          "Hover started a take or selected another cut");
    const int end = tour::arrangement::milliseconds(bounds(cut).outputFrames());
    rhythm::Session game;
    const rhythm::Chart chart{{1000, 1, 0}};
    auto attempt = room.start(cut, catalog);
    game.reset(chart, 2);
    room.bind(attempt, game);
    drawFocus(garageTapePanel(room, catalog), cursor, -1);
    game.step(1000, {false, true});
    check(!room.report(attempt, "Asfalto", game, end - 1, end, false) &&
              !garageTakeResult(room, true).visible(),
          "Interrupted take shown as complete");
    check(room.report(attempt, "Asfalto", game, end, end, false), "Complete take");
    for (bool controller : {false, true}) {
        const auto text = garageTakeResult(room, controller);
        check(text.line.starts_with("Tomada concluída.") && text.line.find("sem envio") != text.line.npos &&
                  text.line.ends_with(controller ? "Quadrado para repetir." : "R para repetir.") &&
                  text.primary.ends_with("TROCAR VERSÃO") && text.secondary.ends_with("SAIR DO ENSAIO"),
              "Wrong result choices");
    }
    const auto retry = room.repeat(catalog);
    check(retry != attempt && retry->cut == cut, "Retry drift");
    bool rejected = false;
    try {
        room.bind(retry, game);
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    check(rejected && !garageTakeResult(room, false).visible(), "Previous session accepted on retry");
    rhythm::Chart missed;
    for (int t = 1000; t < 4000; t += 200)
        missed.push_back({t, 0, 0});
    game.reset(missed, 2);
    room.bind(retry, game);
    game.step(5000, {});
    check(game.failed && room.report(retry, "Asfalto", game, 5000, end, true) &&
              garageTakeResult(room, false).line.starts_with("Tomada interrompida."),
          "Retry failure");
    check(room.back() && !room.selected() && !room.current() && !garageTakeResult(room, true).visible(),
          "Return to cut selection");
    const auto again = garageTapePanel(room, catalog);
    drawFocus(again, 0, 0);
    const int next = again.hit(100, row ? 577 : 668);
    attempt = room.start(garageTapeCut(next), catalog);
    check(attempt->cut != cut, "Unable to change cut");
    room.cancel(attempt);
    check(room.phase() == Phase::Ready && room.exit() && !room.exit(), "Cancel and exit");
    preserved(room, origin);
}
} // namespace
int main() {
    try {
        const auto origin = refusal();
        focusEvents();
        unavailable(origin);
        for (int row : {0, 1})
            for (bool mouse : {false, true})
                route(origin, row, mouse);
        std::cout << "Garage UI routes OK: " << checks << " checks\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}