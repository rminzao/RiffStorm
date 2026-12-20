#include "../src/game/contract_settlement.h"
#include "../src/career/betim_recap.h"
#include <algorithm>
#include <array>
#include <barrier>
#include <iostream>
#include <thread>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using sete::Gate;
using tour::settlement::Command;
using tour::settlement::Controller;
using tour::settlement::Outcome;
using tour::settlement::Page;
using tour::settlement::Proof;
using enum v1::Event;
using enum festival::Choice;

constexpr std::array<itinerary::Record, 3> promotion{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
constexpr std::array<itinerary::Record, 3> other{
    {{Decision, int(Choice::Rehearse)}, {Garage, 81}, {Club, 80}}};

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void reject(auto work) {
    try {
        work();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Invalid settlement accepted");
}

void same(const History &actual, const History &expected) {
    check(actual.balance() == expected.balance() && actual.visit()->date() == expected.visit()->date() &&
              actual.visit()->owesJo() == expected.visit()->owesJo() &&
              std::ranges::equal(actual.events(), expected.events()),
          "Changed a confirmed history");
}

History contract(Route route, Exit exit = Exit::Radio) {
    const itinerary::Plan plan(promotion);
    const bool festivalDate = route == Route::Divinopolis;
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(Amp::Jo)
                             .reply(festivalDate ? Reply::PromiseSaturday : Reply::RehearseWithLia)
                             .duel(Result::Won, festivalDate ? Slot::Sunday : Slot::Saturday)
                             .finishOpening()
                             .leave(exit);
    return recap::evidence(plan, opening).record({Id::Contract, int(route)});
}

Gate tickets(int paid, int first = 1) {
    Gate gate;
    for (int index = 0; index < paid; ++index)
        gate = gate.record(
            {first + index, index % 2 ? sete::Source::Door : sete::Source::Advance, sete::Kind::Paid});
    return gate;
}

History pay(const History &arrived, const Proof &proof, const std::optional<Gate> &gate,
            booking::Cents payout) {
    Controller view(arrived, proof, gate);
    check(view.page() == Page::Review && view.count() == 2 && view.command(0) == Command::Back &&
              view.command(1) == Command::Confirm && !view.choose(-1) && !view.choose(2),
          "Wrong review controls");
    const auto estimate = view.receipt();
    check(view.balance() == arrived.balance() && !view.visit().date()->receipt() &&
              estimate.balance == arrived.balance() + payout && estimate.payout() == payout &&
              estimate.route == view.route() && view.tally().has_value() == gate.has_value(),
          "Review charged, paid early or quoted the wrong show");
    if (gate)
        check(view.tally() == gate->tally() && estimate.payers == gate->tally().payers,
              "Lost a count, including explicit zero");
    else
        check(!estimate.payers, "A fixed fee includes an attendance count");
    same(view.history(), arrived);
    check(view.choose(0) && view.page() == Page::Exit && view.count() == 0 && !view.back() && !view.choose(1),
          "Cannot leave review safely");
    same(view.history(), arrived);

    const auto retained = proof;
    Controller active(arrived, retained, gate);
    check(active.page() == Page::Review && active.choose(1), "Could not confirm show");
    const auto paid = active.history();
    const auto rows = paid.events();
    check(active.page() == Page::Paid && active.count() == 1 && active.command(0) == Command::Done &&
              active.receipt() == estimate && active.visit().date()->receipt() == estimate &&
              active.balance() == estimate.balance && !active.choose(1) &&
              rows.size() == arrived.events().size() + 1 &&
              rows.back().command == events::Command{Id::Settlement, estimate.payers} &&
              rows.back().delta == payout &&
              std::ranges::equal(rows.first(rows.size() - 1), arrived.events()),
          "Payment was duplicated, lost or rewrote the trip");
    check(active.choose(0) && active.page() == Page::Exit, "Cannot close accepted payment");
    same(active.history(), paid);

    // The host may recover either the old screen or the newly accepted
    // history. Both must reconstruct the same receipt with this proof.
    for (const auto *source : {&arrived, &paid}) {
        Controller again(*source, proof, gate);
        check(again.page() == Page::Paid && !again.choose(1) && again.receipt() == estimate,
              "Recovery reopened a completed show");
        same(again.history(), paid);
    }
    reject([&] { (void)Proof(paid, Outcome::Completed); });
    reject([&] { (void)Controller(paid, Proof(arrived, Outcome::Completed), gate); });
    return paid;
}

void ineligible() {
    const auto signedDate = contract(Route::SeteLagoas);
    const auto arrival = signedDate.record({Id::Depart});
    const itinerary::Plan plan(promotion);
    for (std::size_t n = 0; n <= signedDate.events().size(); ++n) {
        const auto prefix = History(plan).resume(signedDate.events().first(n));
        reject([&] { (void)Proof(prefix, Outcome::Completed); });
    }
    reject([&] { (void)Proof(contract(Route::Decline), Outcome::Completed); });
    for (auto outcome : {Outcome::Failed, Outcome::Abandoned, Outcome::Practice, Outcome(77)})
        reject([&] { (void)Proof(arrival, outcome); });
    const Proof proof(arrival, Outcome::Completed);
    reject([&] { (void)Controller(arrival, proof); });
    reject([&] { (void)Controller(signedDate, proof, Gate{}); });
    reject([&] { (void)Controller(contract(Route::BeloHorizonte).record({Id::Depart}), proof); });
    const auto otherExit = contract(Route::SeteLagoas, Exit::LoadGear).record({Id::Depart});
    reject([&] { (void)Controller(otherExit, proof, Gate{}); });
    const auto otherOrigin = History(itinerary::Plan(other)).resume(arrival.events());
    check(otherOrigin.balance() == arrival.balance() &&
              std::ranges::equal(otherOrigin.events(), arrival.events()),
          "Need equal-cash histories for the identity guard");
    reject([&] { (void)Controller(otherOrigin, proof, Gate{}); });

    // A second profile with ALL the same milestones and events remains
    // indistinguishable in History. The host must scope each proof by identity.
    const auto twin = History(itinerary::Plan(promotion)).resume(arrival.events());
    const Controller sharedFacts(twin, proof, Gate{});
    check(sharedFacts.page() == Page::Review, "Identical trip snapshot rejected");
}

void fixedShows() {
    const auto bh = contract(Route::BeloHorizonte).record({Id::Depart});
    const Proof dario(bh, Outcome::Completed);
    reject([&] { (void)Controller(bh, dario, Gate{}); });
    const auto paid = pay(bh, dario, std::nullopt, 25'200);
    const auto receipt = paid.visit()->date()->receipt().value();
    check(receipt.gross == 28'000 && receipt.commission == 2'800 && receipt.travel == 0 &&
              receipt.balance == 127'200,
          "Dario billed twice or BH paid for an imaginary van");

    const auto trip = contract(Route::Divinopolis).record({Id::Depart});
    const auto lia = festival::Session(trip).choose(ExtraLia);
    const auto jo = festival::Session(trip).choose(HelpJo);
    reject([&] { (void)Proof(bh, Outcome::Completed, lia.record()); });
    reject([&] { (void)Proof(trip, Outcome::Completed, jo.record()); });
    reject([&] { (void)Proof(jo.history(), Outcome::Completed, lia.record()); });
    reject([&] {
        (void)Proof(contract(Route::Divinopolis, Exit::LoadGear).record({Id::Depart}), Outcome::Completed,
                    lia.record());
    });

    const Proof extra(trip, Outcome::Completed, lia.record());
    const Proof setup(jo.history(), Outcome::Completed, jo.record());
    reject([&] { (void)Controller(trip, extra, Gate{}); });
    reject([&] { (void)Controller(jo.history(), extra); });
    reject([&] { (void)Controller(trip, setup); });
    const auto rehearsal = pay(trip, extra, std::nullopt, 35'000);
    const auto help = pay(jo.history(), setup, std::nullopt, 35'000);
    const auto sabara = rehearsal.record({Id::Reunion});
    check(rehearsal.visit()->owesJo() && !help.visit()->owesJo() && rehearsal.balance() == 115'000 &&
              help.balance() == sabara.balance(),
          "Lost the favor, date or festival guarantee");
    Controller reopened(sabara, extra);
    check(reopened.page() == Page::Paid && reopened.festival()->liaEncorePossible() &&
              !reopened.visit().owesJo() && reopened.visit().ninaTrustDelta() == 5 &&
              reopened.visit().exitChoice() == Exit::Radio && reopened.visit().liaDebuts(),
          "Lost the afternoon after meeting Jo in Sabara");
    same(reopened.history(), sabara);
    check(Controller(help, setup).festival()->choice() == HelpJo, "Reopened the wrong decision");
    reject([&] { (void)Controller(help, extra); });
    reject([&] { (void)Controller(sabara, setup); });

    const auto free = contract(Route::Divinopolis, Exit::LoadGear).record({Id::Depart});
    const Proof withoutNote(free, Outcome::Completed);
    const auto freeShow = pay(free, withoutNote, std::nullopt, 35'000);
    check(!Controller(freeShow, withoutNote).festival(), "Invented an extra soundcheck without a record");
}

void gateShows() {
    const auto arrived = contract(Route::SeteLagoas).record({Id::Depart});
    for (int n : {0, 32, 132, 133, 200}) {
        const Proof proof(arrived, Outcome::Completed);
        const auto stubs = tickets(n);
        const auto paid = pay(arrived, proof, stubs, 250 * n);
        check(paid.balance() == 94'000 + 250 * n, "Lost a fractional share");
        reject([&] { (void)Controller(paid, proof); });
        reject([&] { (void)Controller(paid, proof, tickets(n == 0 ? 1 : n - 1)); });
        const auto conflicting = arrived.record({Id::Settlement, n == 0 ? 1 : n - 1});
        reject([&] { (void)Controller(conflicting, proof, stubs); });
    }

    // Copy the gate at review, then change the caller's variable. A retry
    // can reorder the same stubs, but it cannot replace even a guest.
    const Proof proof(arrived, Outcome::Completed);
    auto input = tickets(133).record({999, sete::Source::Door, sete::Kind::Courtesy});
    const auto sealed = input;
    Controller screen(arrived, proof, input);
    input = tickets(133, 1000);
    check(screen.choose(1) && screen.tally() == sealed.tally() && screen.balance() == 127'250,
          "The caller changed a reviewed count");
    Gate reverse;
    for (auto it = sealed.stubs().rbegin(); it != sealed.stubs().rend(); ++it)
        reverse = reverse.record(*it);
    same(Controller(arrived, proof, reverse).history(), screen.history());
    reject([&] { (void)Controller(screen.history(), proof, input); });
    const auto changedGuest = tickets(133).record({998, sete::Source::Door, sete::Kind::Courtesy});
    const auto otherDesk = tickets(133).record({999, sete::Source::Advance, sete::Kind::Courtesy});
    reject([&] { (void)Controller(screen.history(), proof, changedGuest); });
    reject([&] { (void)Controller(screen.history(), proof, otherDesk); });
}

void concurrent(const Gate &left, const Gate &right, bool sameTickets) {
    const auto trip = contract(Route::SeteLagoas).record({Id::Depart});
    const Proof proof(trip, Outcome::Completed);
    const Proof copied = proof;
    Controller first(trip, proof, left), second(trip, copied, right);
    std::barrier<> together(2);
    const auto attempt = [&](Controller &view) {
        together.arrive_and_wait();
        try {
            return view.choose(1);
        } catch (const std::invalid_argument &) {
            return false;
        }
    };
    bool confirmed = false;
    std::jthread worker([&] { confirmed = attempt(first); });
    const bool otherConfirmed = attempt(second);
    worker.join();
    check(confirmed || otherConfirmed, "Neither concurrent request received a receipt");
    const auto &winner = confirmed ? first : second;
    const auto &loser = confirmed ? second : first;
    const auto &accepted = confirmed ? left : right;
    const auto &rejected = confirmed ? right : left;
    check(winner.history().events().size() == trip.events().size() + 1 &&
              winner.balance() == trip.balance() + accepted.tally().payout,
          "Concurrent double payment");
    same(Controller(trip, proof, accepted).history(), winner.history());
    if (sameTickets) {
        check(confirmed && otherConfirmed, "Identical retry rejected");
        same(first.history(), second.history());
    } else {
        check(confirmed != otherConfirmed && loser.page() == Page::Review,
              "Two incompatible sessions accepted");
        same(loser.history(), trip);
        reject([&] { (void)Controller(winner.history(), proof, rejected); });
    }
}
} // namespace

int main() {
    try {
        ineligible();
        fixedShows();
        gateShows();
        concurrent(tickets(133), tickets(133), true);
        concurrent(tickets(132), tickets(133), false);
        concurrent(tickets(133), tickets(133, 2), false);
        std::cout
            << "Settlement OK: fixed shows, 5 gate counts, festival order, 3 concurrent confirmations\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
