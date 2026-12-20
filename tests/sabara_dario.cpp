#include "../src/game/sabara_dario.h"
#include "../src/game/sabara_cable.h"
#include "../src/game/sabara_entry.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace career::betim;
using career::booking::Route;
using events::History;
using events::Id;
using tour::sabara::dario::Choice;
using tour::sabara::dario::Menu;
using tour::sabara::dario::Page;
using enum career::v1::Event;
constexpr std::array<career::itinerary::Record, 3> chapter{
    {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const career::itinerary::Plan plan(chapter);
int checks = 0, hidden = 0, reviews = 0;

void check(bool ok, const char *what) {
    ++checks;
    if (!ok)
        throw std::runtime_error(what);
}

History table(Amp amp, Exit exit, Slot slot, Reply reply, Result duel = Result::Won) {
    const auto visit = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                           .soundcheck(amp)
                           .reply(reply)
                           .duel(duel, slot)
                           .finishOpening()
                           .leave(exit);
    return recap::evidence(plan, visit);
}

void preserved(const Menu &m, const History &source) {
    const auto &h = m.history();
    check(h.balance() == source.balance() && std::ranges::equal(h.events(), source.events()) &&
              tour::sabara::entry::project(h) == tour::sabara::entry::project(source),
          "Conversation changed a payment, the festival or the band's decisions");
}

void unavailable(const History &h, bool reviewed = true) {
    Menu m(h, reviewed);
    check(m.finished() && m.page() == Page::Exit && !m.count() && !m.choice() && !m.review() &&
              !m.choose(0) && !m.choose(1) && !m.back(),
          "Unexpected meeting");
    if (reviewed)
        check(!Menu::eligible(h), "Summary advertised an unavailable meeting");
    preserved(m, h);
    ++hidden;
}

void meeting(const History &before) {
    const auto signedDate = before.record({Id::Contract, int(Route::BeloHorizonte)});
    const auto arrived = signedDate.record({Id::Depart});
    const auto paid = arrived.record({Id::Settlement});
    unavailable(signedDate);
    unavailable(arrived);
    unavailable(paid, false);
    const auto receipt = paid.visit()->date()->receipt().value();
    check(Menu::eligible(paid) && receipt.commission == 2800 && receipt.payout() == 25200 &&
              paid.balance() == before.balance() + receipt.payout(),
          "BH settlement missing");
    Menu exit(paid, true);
    check(exit.page() == Page::Offer && exit.count() == 2 && !exit.choose(-1) && !exit.choose(2) &&
              exit.back() && exit.finished() && !exit.choice(),
          "Leaving agreed to a meeting");
    preserved(exit, paid);

    for (int row : {0, 1}) {
        Menu m(paid, true);
        const auto action = row == 0 ? Choice::Listen : Choice::Dismiss;
        check(m.choose(1 - row) && m.page() == Page::Review && m.review() != action && !m.choice() &&
                  m.back() && !m.review() && m.page() == Page::Offer,
              "Back retained a proposal");
        check(m.choose(row) && m.review() == action && !m.choice() && m.count() == 2 && m.choose(0) &&
                  !m.review() && !m.choice() && m.page() == Page::Offer,
              "Review accepted too early");
        preserved(m, paid);
        check(m.choose(row) && m.choose(1) && m.choice() == action && !m.review() && m.count() == 1 &&
                  m.page() == (row == 0 ? Page::Heard : Page::Dismissed) && !m.choose(1),
              "Result was repeated or changed");
        auto close = m;
        check(close.back() && close.finished() && close.choice() == action && m.choose(0) && m.finished() &&
                  m.choice() == action && !m.back() && !m.choose(0) && !m.choose(1),
              "Decision lost on exit");
        preserved(m, paid);
        preserved(close, paid);

        // Any subsequent favour or cable request still belongs to the host.
        const auto band = paid.visit().value();
        const tour::sabara::Menu favor(m.history());
        const tour::sabara::cable::Menu cable(m.history());
        check(favor.finished() == !band.owesJo() && cable.finished() == !band.hasConnector() &&
                  !cable.choice() && !cable.returned(),
              "Meeting settled a favor or handled a cable");
        const auto replay = m.history().record({Id::Settlement});
        check(replay.visit()->date()->receipt() == receipt && replay.balance() == paid.balance() &&
                  std::ranges::equal(replay.events(), paid.events()),
              "Dario was paid twice");
        ++reviews;
    }
}
} // namespace

int main() {
    try {
        unavailable(History(plan));
        const auto local = table(Amp::Own, Exit::Radio, Slot::Sunday, Reply::PromiseSaturday);
        const auto door = table(Amp::Own, Exit::SkipRadio, Slot::Saturday, Reply::RehearseWithLia);
        unavailable(local);
        unavailable(local.record({Id::DeclineDario}));
        unavailable(local.record({Id::Contract, int(Route::Decline)}));
        for (auto route : {Route::Divinopolis, Route::SeteLagoas}) {
            const auto date = (route == Route::Divinopolis ? local : door).record({Id::Contract, int(route)});
            const auto arrival = date.record({Id::Depart});
            unavailable(date);
            unavailable(arrival);
            if (route == Route::Divinopolis)
                unavailable(arrival.record({Id::Settlement}));
            else
                for (int count : {0, 32, 133})
                    unavailable(arrival.record({Id::Settlement, count}));
        }
        meeting(local);
        meeting(door);
        meeting(table(Amp::Jo, Exit::Radio, Slot::Saturday, Reply::PromiseSaturday));
        meeting(table(Amp::Jo, Exit::LoadGear, Slot::Sunday, Reply::PromiseSaturday)
                    .record({Id::Pedal})
                    .record({Id::Connector}));
        meeting(table(Amp::Own, Exit::SkipRadio, Slot::Sunday, Reply::PromiseSaturday, Result::Lost));
        std::cout << "Dario OK: " << reviews << " decisions, " << hidden << " hidden, " << checks
                  << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
