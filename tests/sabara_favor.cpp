#include "../src/game/sabara_favor.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using riffstorm::stage::betim::sabara::Favor;
using tour::sabara::Menu;
using tour::sabara::Page;

int checks = 0;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
    ++checks;
}

void unchanged(const Menu &menu, const History &base) {
    check(std::ranges::equal(menu.history().events(), base.events()) &&
              menu.history().balance() == base.balance(),
          "Navigation changed the ledger or cash");
}

void inspect(Menu &menu, Page expected, int count) {
    const auto before = menu.history();
    const auto frame = menu.scene();
    check(menu.page() == expected && menu.count() == count && menu.finished() == !count,
          "Unexpected page or number of available actions");
    for (int row : {-1, count, count + 1})
        check(!menu.choose(row) && menu.page() == expected && menu.scene() == frame,
              "An unavailable row changed the conversation");
    unchanged(menu, before);
}

void closed(const History &history, Favor expected) {
    Menu menu(history);
    inspect(menu, Page::Exit, 0);
    check(!menu.back() && !menu.scene().help() && menu.scene().status == expected,
          "Offered a favor outside Sabara or after it was paid");
    unchanged(menu, history);
}

void pending(const History &paid) {
    const auto amount = paid.balance();
    const auto date = paid.visit()->date();
    Menu delay(paid);
    inspect(delay, Page::Offer, 2);
    check(delay.scene().status == Favor::Pending && delay.scene().help() && !delay.record(),
          "Missing help action for a settled trip");
    check(delay.choose(1), "Could not defer");
    inspect(delay, Page::Exit, 0);
    unchanged(delay, paid);

    Menu leave(paid);
    check(leave.back() && leave.finished() && !leave.back(), "Could not exit the offer");
    unchanged(leave, paid);

    Menu menu(delay.history());
    const auto offer = menu.scene();
    for (bool physicalBack : {false, true}) {
        check(menu.choose(0), "Could not review");
        inspect(menu, Page::Review, 2);
        unchanged(menu, paid);
        check(physicalBack ? menu.back() : menu.choose(0), "Could not go back from review");
        inspect(menu, Page::Offer, 2);
        check(menu.scene() == offer, "Going back changed the offer");
        unchanged(menu, paid);
    }
    check(menu.choose(0) && menu.choose(1), "Explicit confirmation failed");
    inspect(menu, Page::Done, 1);
    const auto &after = menu.history();
    const auto events = after.events();
    const auto before = paid.events().size();
    const auto &help = events.back();
    check(menu.scene().status == Favor::PaidSabara && !menu.scene().help() && !after.visit()->owesJo() &&
              after.visit()->benchOpen(),
          "Confirmed help did not open the bench");
    check(events.size() == before + 1 && std::ranges::equal(events.first(before), paid.events()) &&
              help.command == events::Command{Id::Reunion} && help.ordinal == std::int64_t(before + 1) &&
              help.delta == 0 && help.balance == amount && after.balance() == amount &&
              after.visit()->date() == date,
          "Expected exactly one unpaid Reunion after settlement");
    check(!menu.choose(1) && menu.choose(0) && menu.finished() && !menu.back(),
          "A repeated confirmation advanced or reopened the encounter");
    unchanged(menu, paid.record({Id::Reunion}));
    closed(menu.history(), Favor::PaidSabara);
    check(paid.visit()->owesJo() && !paid.visit()->benchOpen(), "Changed the caller's original trip");
}
} // namespace

int main() try {
    constexpr std::array<itinerary::Record, 3> chapter{
        {{v1::Event::Decision, int(Choice::Promote)}, {v1::Event::Garage, 80}, {v1::Event::Club, 90}}};
    const itinerary::Plan plan(chapter);
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(Amp::Jo)
                             .reply(Reply::RehearseWithLia)
                             .duel(Result::Won, Slot::Saturday)
                             .finishOpening();
    const auto table = recap::evidence(plan, opening.leave(Exit::Radio));
    const auto date = table.record({Id::Contract, int(Route::SeteLagoas)});
    const auto trip = date.record({Id::Depart});
    const auto tape = table.record({Id::Contract, int(Route::Decline)});
    for (const auto &before : {History(plan), table, date, trip})
        closed(before, Favor::BeforeShow);
    closed(tape, Favor::TapePending);
    closed(tape.record({Id::Reunion}), Favor::TapePending);
    for (int payers : {0, 32, 133, 200}) {
        const auto paid = trip.record({Id::Settlement, payers});
        check(paid.balance() == 94'000 + 250 * payers, "Unexpected starting receipt");
        pending(paid);
    }
    std::cout << "Sabara favor: " << checks << " checks, 4 settlements, no double help.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}