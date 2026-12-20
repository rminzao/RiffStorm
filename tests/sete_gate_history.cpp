#include "../src/career/sete_gate.h"
#include "../src/career/betim_recap.h"
#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using sete::Gate;
using enum sete::Source;
using enum sete::Kind;
using enum v1::Event;
constexpr std::array<itinerary::Record, 3> promotion{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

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
    throw std::runtime_error("Accepted a conflicting, premature or out-of-town settlement");
}

History atTable(const itinerary::Plan &plan, Slot opening) {
    const auto visit = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(Reply::RehearseWithLia)
                           .duel(Result::Won, opening)
                           .finishOpening()
                           .leave(Exit::Radio);
    return recap::evidence(plan, visit);
}

Gate count(int payers, bool inviteGuests = true) {
    Gate gate;
    for (int n = 0; n < payers; ++n)
        gate = gate.record({n + 1, n % 2 == 0 ? Advance : Door, Paid});
    if (inviteGuests) {
        for (int n = payers; n < 200; ++n)
            gate = gate.record({n + 1, n % 2 == 0 ? Door : Advance, Courtesy});
    }
    return gate.batch(gate.stubs());
}

// Only this fixture models a completed performance. History receives the
// explicit integer count (including zero), never a projected payout.
History settleForTest(const History &trip, const Gate &gate) {
    const auto tally = gate.tally();
    const auto paid = trip.record({Id::Settlement, tally.payers});
    const auto receipt = paid.visit()->date()->receipt().value();
    check(receipt.route == Route::SeteLagoas && receipt.payers == tally.payers &&
              receipt.payout() == tally.payout && receipt.result() == tally.result &&
              receipt.commission == 0 && receipt.travel == 8'000,
          "Gate and career disagree about gross, travel, commission or revenue");
    return paid;
}

void same(const History &actual, const History &expected) {
    check(actual.balance() == expected.balance() && std::ranges::equal(actual.events(), expected.events()) &&
              actual.visit()->date() == expected.visit()->date(),
          "Replaying changed a confirmed receipt");
}

void exercise(const itinerary::Plan &plan, const History &trip, int payers, int conflicting,
              booking::Cents expected) {
    const auto gate = count(payers);
    check(gate.tally().courtesies == 200 - payers && gate.tally().remaining == 0 &&
              !trip.visit()->date()->receipt() && trip.balance() == 94'000,
          "Need one fare, no advance and a full house including guests");
    const auto paid = settleForTest(trip, gate);
    const auto rows = paid.events();
    check(rows.size() == trip.events().size() + 1 &&
              rows.back().command == events::Command{Id::Settlement, payers} &&
              rows.back().delta == payers * 250 && rows.back().balance == expected &&
              paid.balance() == expected && paid.visit()->owesJo() &&
              paid.visit()->reputation() == trip.visit()->reputation(),
          "Wrong receipt, lost zero count, debt or radio");
    const auto reopened = History(plan).resume(rows);
    same(settleForTest(reopened, gate), paid);
    same(reopened.record({Id::Depart}), paid);

    const auto other = count(conflicting);
    const auto competing = settleForTest(trip, other);
    reject([&] { (void)settleForTest(reopened, other); });
    reject([&] { (void)reopened.resume(competing.events().last(1)); });
    reject([&] { (void)reopened.record({Id::Settlement}); });
    same(reopened, paid);

    // The trial history stores the count only. A second gate with the
    // same count but fewer guests cannot change the accepted cash.
    same(settleForTest(reopened, count(payers, false)), paid);
}

void run() {
    const itinerary::Plan plan(promotion);
    const auto table = atTable(plan, Slot::Saturday);
    const auto contract = table.record({Id::Contract, int(Route::SeteLagoas)});
    const auto trip = contract.record({Id::Depart});
    const auto bh = table.record({Id::Contract, int(Route::BeloHorizonte)}).record({Id::Depart});
    const auto div =
        atTable(plan, Slot::Sunday).record({Id::Contract, int(Route::Divinopolis)}).record({Id::Depart});
    const auto declined = table.record({Id::Contract, int(Route::Decline)});
    for (const auto *wrong : {&table, &contract, &bh, &div, &declined}) {
        reject([&] { (void)settleForTest(*wrong, Gate{}); });
        reject([&] { (void)settleForTest(*wrong, count(133)); });
    }
    reject([&] { (void)trip.record({Id::Settlement}); });

    exercise(plan, trip, 0, 32, 94'000);
    exercise(plan, trip, 32, 0, 102'000);
    exercise(plan, trip, 132, 133, 127'000);
    exercise(plan, trip, 133, 132, 127'250);
    exercise(plan, trip, 200, 133, 144'000);

    const auto fixed = bh.record({Id::Settlement});
    check(settleForTest(trip, count(132)).balance() == fixed.balance() - 200 &&
              settleForTest(trip, count(133)).balance() == fixed.balance() + 50,
          "The break above Dario's net guarantee lost the half real");
    check(!trip.visit()->date()->receipt() && trip.balance() == 94'000, "A test mutated the shared arrival");
}
} // namespace

int main() {
    try {
        run();
        std::cout
            << "Sete history OK: 0, 32, 132, 133, 200 paid, 5 replay conflicts and 10 invalid arrivals\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
