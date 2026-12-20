#include "../src/game/festival_menu.h"
#include "../src/career/betim_recap.h"
#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using events::History;
using events::Id;
using festival::Session;
using tour::festival::Menu;
using enum festival::Choice;
using enum v1::Event;
using enum itinerary::Transport;

struct Arrival {
    itinerary::Transport ride;
    Amp amp;
    Exit exit;
};
constexpr std::array<Arrival, 6> riders{{{Van, Amp::Own, Exit::SkipRadio},
                                         {Van, Amp::Own, Exit::Radio},
                                         {LeaveWithBeto, Amp::Own, Exit::SkipRadio},
                                         {LeaveWithBeto, Amp::Own, Exit::Radio},
                                         {LeaveWithBeto, Amp::Jo, Exit::LoadGear},
                                         {LeaveWithBeto, Amp::Jo, Exit::Radio}}};

History travel(Arrival guest, Reply reply) {
    constexpr std::array<itinerary::Record, 3> records{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(records);
    const auto visit = Visit(plan.choose(guest.ride))
                           .soundcheck(guest.amp)
                           .reply(reply)
                           .duel(Result::Won, Slot::Sunday)
                           .finishOpening()
                           .leave(guest.exit);
    auto ready = recap::evidence(plan, visit);
    if (guest.exit == Exit::SkipRadio)
        ready = ready.record({Id::Pedal});
    return ready.record({Id::Contract, int(booking::Route::Divinopolis)}).record({Id::Depart});
}

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void same(const History &actual, const History &expected) {
    check(std::ranges::equal(actual.events(), expected.events()) && actual.balance() == expected.balance() &&
              actual.visit()->owesJo() == expected.visit()->owesJo() &&
              actual.visit()->ninaTrustDelta() == expected.visit()->ninaTrustDelta() &&
              actual.visit()->reputation() == expected.visit()->reputation(),
          "Navigation changed history, debt, cash or reputation");
}

void rows(Menu &menu, int count, std::optional<festival::Choice> review = std::nullopt) {
    check(menu.count() == count && menu.finished() == (count == 0) && menu.review() == review,
          "Festival menu disagrees with the expected panel");
    const auto before = menu.session();
    check(!menu.choose(-1) && !menu.choose(count) && menu.count() == count && menu.review() == review &&
              menu.session().choice() == before.choice(),
          "Out-of-range input changed a decision");
    same(menu.session().history(), before.history());
}

void exitResult(Menu menu, bool button) {
    const auto before = menu.session();
    rows(menu, 1);
    check(button ? menu.choose(0) : menu.back(), "Cannot leave a confirmed result");
    rows(menu, 0);
    check(!menu.back() && !menu.choose(1) && menu.session().choice() == before.choice(),
          "Reopened the afternoon through a closed menu");
    same(menu.session().history(), before.history());
}

void decide(const History &trip, int row, festival::Choice choice) {
    const int choices = trip.visit()->owesJo() ? 2 : 1;
    Menu menu{Session(trip)};
    rows(menu, choices);
    for (bool button : {false, true}) {
        check(menu.choose(row), "Cannot open decision review");
        rows(menu, 2, choice);
        check(!menu.session().choice() && !menu.session().liaEncorePossible(),
              "Review already granted a soundcheck");
        same(menu.session().history(), trip);
        check(button ? menu.choose(0) : menu.back(), "Cannot cancel review");
        rows(menu, choices);
        same(menu.session().history(), trip);
    }

    check(menu.choose(row) && menu.choose(1), "Cannot confirm reviewed choice");
    rows(menu, 1);
    const auto &chosen = menu.session();
    check(chosen.choice() == choice && chosen.liaEncorePossible() == (choice == ExtraLia) && !menu.choose(1),
          "Confirmation repeated or lost its result");
    const auto expected = choice == HelpJo ? trip.record({Id::Reunion}) : trip;
    same(chosen.history(), expected);
    const auto note = chosen.record();
    exitResult(menu, true);
    Menu reopened(Session::resume(trip, note));
    check(reopened.session().choice() == choice, "Reopened a different choice");
    same(reopened.session().history(), expected);
    exitResult(reopened, false);

    // A completed show hides the afternoon panel, including when the
    // player subsequently helped Jo in Sabara.
    const auto paid = expected.record({Id::Settlement});
    Menu settled(Session::resume(paid, note));
    rows(settled, 0);
    check(!settled.back(), "Replayed a closed festival after settlement");
    if (paid.visit()->owesJo()) {
        const auto later = paid.record({Id::Reunion});
        Menu sabara(Session::resume(later, note));
        rows(sabara, 0);
        check(sabara.session().liaEncorePossible(), "Confused two cities' setups");
    }
}

void route(const History &trip) {
    Menu deferred{Session(trip)};
    check(deferred.back(), "Cannot leave the initial menu");
    rows(deferred, 0);
    same(deferred.session().history(), trip);
    check(!deferred.session().choice(), "Exiting selected an afternoon");
    const bool debt = trip.visit()->owesJo();
    if (debt) {
        decide(trip, 0, HelpJo);
        // Back from the first row should allow a different choice.
        Menu switched{Session(trip)};
        check(switched.choose(0) && switched.choose(0) && switched.choose(1), "Cannot change review");
        rows(switched, 2, ExtraLia);
        same(switched.session().history(), trip);
    }
    decide(trip, debt ? 1 : 0, ExtraLia);
}
} // namespace

int main() {
    try {
        for (auto reply : {Reply::PromiseSaturday, Reply::RehearseWithLia})
            for (auto rider : riders)
                route(travel(rider, reply));
        std::cout << "Festival menu OK: 12 arrivals, 14 decisions and verified reviews\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
