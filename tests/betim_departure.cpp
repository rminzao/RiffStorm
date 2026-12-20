#include "../src/game/betim_departure.h"
#include "../src/game/betim_table.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <type_traits>

namespace {
using namespace career;
using namespace career::betim;
using booking::Cents;
using booking::Route;
using events::History;
using events::Id;
using itinerary::Plan;
using itinerary::Record;
using tour::departure::Command;
using tour::departure::Controller;
using tour::departure::Page;
using workshop::Action;
using enum v1::Event;
using enum itinerary::Transport;

static_assert(std::is_same_v<decltype(std::declval<const Controller &>().balance()), std::int64_t>);
static_assert(std::is_same_v<decltype(std::declval<const Controller &>().afterTravel()), std::int64_t>);

constexpr std::array<Record, 4> rehearsal{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
constexpr std::array<Record, 3> promotion{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void reject(const History &saved) {
    try {
        (void)Controller(saved);
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Accepted an unfinished or expired contract");
}

void page(Controller &ui, Page wanted, Command first, Command second = Command::None) {
    const int rows = first == Command::None ? 0 : second == Command::None ? 1 : 2;
    check(ui.page() == wanted && ui.count() == rows && ui.command(0) == first && ui.command(1) == second,
          "Unexpected departure menu");
    check(!ui.choose(-1) && !ui.choose(rows) && ui.page() == wanted, "Accepted an absent departure row");
}

void unchanged(const Controller &ui, const History &saved) {
    check(ui.balance() == saved.balance() && ui.visit().date() == saved.visit()->date() &&
              std::ranges::equal(ui.history().events(), saved.events()),
          "Travel preview modified the ledger");
}

void finished(Controller ui, const History &saved) {
    auto back = ui;
    check(back.back() && ui.choose(0), "Blocked departure exit");
    for (auto *closed : {&back, &ui}) {
        page(*closed, Page::Exit, Command::None);
        check(!closed->back() && !closed->choose(1), "Departed after exit");
        unchanged(*closed, saved);
        check(closed->afterTravel() == saved.balance(), "Debited again after leaving menu");
    }
}

void travel(const Plan &plan, const History &saved, Route route, Cents before, Cents cost) {
    const auto table = tour::table::Controller::resume(plan, saved);
    check(table.page() == tour::table::Page::Closed && table.board().selected == route,
          "Lost the signed proposal");
    Controller ui(table.history());
    page(ui, Page::Preview, Command::Review);
    check(ui.route() == route && ui.terms() == booking::quote(route) && ui.terms().travel == cost &&
              ui.balance() == before && ui.afterTravel() == before - cost,
          "Incorrect travel quote or premature commission");
    auto quit = ui;
    check(quit.back() && quit.page() == Page::Exit && !quit.back(), "Cannot defer a signed trip");
    unchanged(quit, saved);

    for (bool button : {true, false}) {
        check(ui.choose(0), "Cannot review trip");
        page(ui, Page::Confirm, Command::Back, Command::Depart);
        check(ui.afterTravel() == before - cost && !ui.visit().date()->departed(), "Preview charged fare");
        Controller reopened(ui.history());
        page(reopened, Page::Preview, Command::Review);
        unchanged(reopened, saved);
        check(button ? ui.choose(0) : ui.back(), "Cannot cancel confirmation");
        page(ui, Page::Preview, Command::Review);
        unchanged(ui, saved);
    }

    check(ui.choose(0) && ui.choose(1), "Cannot confirm departure");
    page(ui, Page::Arrived, Command::Done);
    const auto arrived = ui.history();
    const auto rows = arrived.events();
    check(rows.size() == saved.events().size() + 1 &&
              std::ranges::equal(rows.first(rows.size() - 1), saved.events()) &&
              rows.back().command == events::Command{Id::Depart} && rows.back().delta == -cost &&
              rows.back().balance == before - cost,
          "Departure must append exactly one trip");
    check(ui.balance() == before - cost && ui.afterTravel() == before - cost &&
              ui.visit().date()->departed() && !ui.visit().date()->receipt() &&
              ui.visit().owesJo() == saved.visit()->owesJo() &&
              ui.visit().hasPedal() == saved.visit()->hasPedal(),
          "Departure settled a date or changed the workshop");
    check(!ui.choose(1), "Accepted a double confirmation");
    unchanged(ui, arrived);
    finished(ui, arrived);

    // Simulate a lost acknowledgement, then reopen from a fresh chapter.
    const auto replay = History(plan).resume(rows).record({Id::Depart});
    Controller resumed(replay);
    page(resumed, Page::Arrived, Command::Done);
    unchanged(resumed, arrived);
    check(resumed.route() == route && resumed.afterTravel() == before - cost,
          "Restoring the trip charged another fare");
    finished(resumed, arrived);

    // Past the arrival screen the controller must not reopen a trip, even
    // when the next event moves no money or would round to whole reais.
    if (route == Route::SeteLagoas) {
        const auto paid = arrived.record({Id::Settlement, 133});
        check(paid.balance() == before - cost + 33'250, "Invalid fractional receipt fixture");
        reject(paid);
        reject(arrived.record({Id::Settlement, 0}));
    } else {
        reject(arrived.record({Id::Settlement}));
    }
}

void run() {
    const Plan first(rehearsal);
    const auto sunday = Visit(first.choose(Van))
                            .soundcheck(Amp::Own)
                            .reply(Reply::PromiseSaturday)
                            .duel(Result::Won, Slot::Sunday)
                            .finishOpening()
                            .leave(Exit::SkipRadio);
    const auto pedal = workshop::confirm(recap::evidence(first, sunday), Action::Pedal);
    const auto local = workshop::confirm(pedal, Action::DeclineDario);
    const auto festival = workshop::confirm(local, Action::Divinopolis);
    for (std::size_t n = 0; n < festival.events().size(); ++n)
        reject(History(first).resume(festival.events().first(n)));
    travel(first, festival, Route::Divinopolis, 69'900, 8'000);

    const Plan second(promotion);
    const auto saturday = Visit(second.choose(LeaveWithBeto))
                              .soundcheck(Amp::Jo)
                              .reply(Reply::RehearseWithLia)
                              .duel(Result::Won, Slot::Saturday)
                              .finishOpening()
                              .leave(Exit::Radio);
    const auto table = recap::evidence(second, saturday);
    travel(second, workshop::confirm(table, Action::SeteLagoas), Route::SeteLagoas, 102'000, 8'000);
    travel(second, workshop::confirm(table, Action::BeloHorizonte), Route::BeloHorizonte, 102'000, 0);

    // With the borrowed amp still owed, meeting Jo is a later decision.
    const auto favor = Visit(second.choose(LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(Reply::PromiseSaturday)
                           .duel(Result::Won, Slot::Sunday)
                           .finishOpening()
                           .leave(Exit::Radio);
    const auto date = workshop::confirm(recap::evidence(second, favor), Action::Divinopolis);
    reject(date.record({Id::Depart}).record({Id::Reunion}));

    const auto declined = workshop::confirm(table, Action::DeclineAll);
    Controller noTrip(declined);
    page(noTrip, Page::Declined, Command::Done);
    check(noTrip.route() == Route::Decline && noTrip.terms() == booking::Terms{} &&
              noTrip.balance() == 102'000 && noTrip.afterTravel() == noTrip.balance() &&
              !noTrip.visit().date()->departed() && noTrip.visit().owesJo(),
          "A refused offer became a free trip");
    finished(noTrip, declined);
    Controller again(History(second).resume(declined.events()));
    page(again, Page::Declined, Command::Done);
    unchanged(again, declined);
    reject(declined.record({Id::Reunion}));
}
} // namespace

int main() {
    try {
        run();
        std::cout << "Departure OK: 3 signed dates, 2 fares, 1 free trip, 1 refusal, replay and late-event "
                     "guards\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
