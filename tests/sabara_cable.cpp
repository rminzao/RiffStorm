#include "../src/game/sabara_cable.h"
#include "../src/career/betim_recap.h"
#include "../src/career/betim_workshop.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using festival::Record;
using festival::Session;
using tour::sabara::cable::Menu;
using tour::sabara::cable::Page;
using workshop::Action;
using Answer = tour::sabara::cable::Choice;
namespace scene = riffstorm::stage::betim::sabara;
using enum v1::Event;

constexpr std::array<itinerary::Record, 3> chapter{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const itinerary::Plan plan(chapter);
int checks = 0, offers = 0, hidden = 0;

void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}

History table(Amp amp, Exit exit, Route route = Route::Divinopolis) {
    const auto opening =
        Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
            .soundcheck(amp)
            .reply(route == Route::SeteLagoas ? Reply::RehearseWithLia : Reply::PromiseSaturday)
            .duel(Result::Won, route == Route::Divinopolis ? Slot::Sunday : Slot::Saturday)
            .finishOpening()
            .leave(exit);
    return recap::evidence(plan, opening);
}

void preserved(const Menu &menu, const History &origin, const std::optional<Record> &lia) {
    check(menu.history().balance() == origin.balance() &&
              std::ranges::equal(menu.history().events(), origin.events()) &&
              menu.record().has_value() == lia.has_value() &&
              scene::prepare(menu.history(), menu.record()) == scene::prepare(origin, lia),
          "Cable conversation changed the trip, receipt, soundcheck or order");
}

void unavailable(Menu menu) {
    const auto before = menu.history();
    const auto note = menu.record();
    check(menu.finished() && !menu.prompt() && menu.count() == 0 && !menu.choice() && !menu.review() &&
              !menu.choose(0) && !menu.choose(1) && !menu.confirmReturn(true) && !menu.back(),
          "Offered a loan without a repaired cable in Sabara");
    preserved(menu, before, note);
    ++hidden;
}

void exercise(const History &paid, const std::optional<Record> &lia = {}) {
    const auto request = scene::prepare(paid, lia);
    const auto band = paid.visit().value();
    check(request.previous && request.cable &&
              request.cable.role.find("OUTRA BANDA") != std::string_view::npos && band.hasConnector() &&
              !band.owesJo(),
          "Wrong person or missing cable");

    Menu cancel(paid, lia);
    check(cancel.page() == Page::Offer && cancel.count() == 2 && cancel.prompt() == request.cable &&
              !cancel.choose(-1) && !cancel.choose(2) && !cancel.confirmReturn(true) && cancel.back() &&
              cancel.finished() && !cancel.choice(),
          "Closing the request made a decision");
    preserved(cancel, paid, lia);

    for (bool lend : {false, true}) {
        const auto answer = lend ? Answer::Lend : Answer::Keep;
        const int row = lend ? 0 : 1;
        Menu menu{tour::sabara::Menu(paid, lia)};
        check(menu.choose(1 - row) && menu.page() == Page::Review && !menu.choice() && menu.back() &&
                  !menu.review() && menu.choose(row) && menu.review() == answer && menu.choose(0) &&
                  menu.page() == Page::Offer && !menu.choice() && !menu.review(),
              "Withdrawing either answer confirmed a choice");
        check(menu.choose(row) && !menu.confirmReturn(true) && menu.review() == answer && menu.choose(1) &&
                  menu.choice() == answer && !menu.review() && menu.count() == 1 &&
                  menu.page() == (lend ? Page::Lent : Page::Kept) && !menu.choose(1) && !menu.returned() &&
                  !menu.confirmReturn(false),
              "Invalid or repeated cable confirmation");
        preserved(menu, paid, lia);
        if (lend) {
            auto inspection = menu;
            check(inspection.confirmReturn(true) && inspection.returned() &&
                      inspection.page() == Page::Returned && !inspection.confirmReturn(true),
                  "Failed to recognize Nina's tape exactly once");
            check(menu.choose(0) && menu.returned() && menu.page() == Page::Returned &&
                      menu.choice() == Answer::Lend && menu.count() == 1 && !menu.confirmReturn(true) &&
                      !menu.choose(1),
                  "The explicit inspection row failed to identify the returned cable");
            preserved(menu, paid, lia);
        } else {
            check(!menu.confirmReturn(true) && !menu.returned(), "A refusal became a loan");
        }
        check(menu.choose(0) && menu.finished() && menu.choice() == answer && !menu.back() &&
                  !menu.confirmReturn(true) && menu.returned() == lend,
              "Exit changed the decision");
        preserved(menu, paid, lia);
    }
    Menu quit(paid, lia);
    check(quit.choose(0) && quit.choose(1) && !quit.choose(1) && !quit.confirmReturn(false) &&
              quit.page() == Page::Lent && !quit.returned() && quit.back() && quit.finished() &&
              !quit.choose(0) && !quit.confirmReturn(true) && quit.choice() == Answer::Lend &&
              !quit.returned(),
          "Closing a loan invented a return");
    preserved(quit, paid, lia);
    ++offers;
}

void festivalRoute() {
    const auto paidLoan = table(Amp::Jo, Exit::LoadGear);
    const auto repaired = workshop::confirm(paidLoan, Action::Connector);
    const auto signedDate = workshop::confirm(repaired, Action::Divinopolis);
    const auto arrival = signedDate.record({Id::Depart});
    const auto lia = Session(arrival).choose(festival::Choice::ExtraLia).record();
    unavailable(Menu(History(plan)));
    unavailable(Menu(repaired));
    unavailable(Menu(signedDate));
    unavailable(Menu(arrival, lia));
    const auto pendingTape = workshop::confirm(repaired, Action::DeclineAll);
    check(bool(scene::prepare(pendingTape).cable), "Tape path should only remind Nina about the cable");
    unavailable(Menu(pendingTape));

    const auto paid = arrival.record({Id::Settlement});
    exercise(paid, lia);
    // A request is not proof of a rehearsal. Recover only facts actually known.
    exercise(paid);
    const auto own = workshop::confirm(table(Amp::Own, Exit::SkipRadio), Action::Connector);
    const auto other = workshop::confirm(own, Action::Divinopolis).record({Id::Depart});
    check(arrival.balance() == other.balance(), "Expected equal-cost journeys");
    bool refused = false;
    try {
        (void)Menu(paid, Session(other).choose(festival::Choice::ExtraLia).record());
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    check(refused, "A foreign soundcheck replaced the actual journey");
}

void laterHelp() {
    const auto waiting = table(Amp::Jo, Exit::Radio);
    check(workshop::preview(waiting).get(Action::Connector).block == workshop::Block::Favor,
          "Repair available before helping Jo");
    const auto arrival = workshop::confirm(waiting, Action::Divinopolis).record({Id::Depart});
    const auto setup = Session(arrival).choose(festival::Choice::HelpJo);
    unavailable(Menu(setup.history().record({Id::Settlement}), setup.record()));

    const auto lia = Session(arrival).choose(festival::Choice::ExtraLia).record();
    tour::sabara::Menu jo(arrival.record({Id::Settlement}), lia);
    unavailable(Menu(jo));
    check(jo.choose(0), "Missing favor review");
    unavailable(Menu(jo));
    check(jo.choose(1) && !jo.history().visit()->owesJo(), "Cannot repay the favor");
    unavailable(Menu(jo));
    check(jo.choose(0) && jo.finished() && !jo.history().visit()->hasConnector(),
          "Helping later invented a Betim repair");
    unavailable(Menu(jo));
}

void otherCities() {
    for (const auto route : {Route::BeloHorizonte, Route::SeteLagoas}) {
        const auto opening = table(Amp::Own, Exit::Radio, route);
        const auto pedal = workshop::confirm(opening, Action::Pedal);
        for (bool repair : {false, true}) {
            const auto equipment = repair ? workshop::confirm(pedal, Action::Connector) : pedal;
            const auto arrival = equipment.record({Id::Contract, int(route)}).record({Id::Depart});
            // Explicit zero only in this synthetic completed Sete fixture.
            const auto paid = route == Route::SeteLagoas ? arrival.record({Id::Settlement, 0})
                                                         : arrival.record({Id::Settlement});
            if (repair)
                exercise(paid);
            else
                unavailable(Menu(paid));
        }
    }
}
} // namespace

int main() try {
    festivalRoute();
    laterHelp();
    otherCities();
    std::cout << offers << " eligible visits, " << hidden << " unavailable, " << checks
              << " checks. No financial or history changes.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
