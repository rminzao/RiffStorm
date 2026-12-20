#include "../src/career/contract_memory.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using festival::Session;
using itinerary::Plan;
using memory::Contract;
using sete::Gate;
using enum sete::Source;
using enum sete::Kind;

int checks = 0;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
    ++checks;
}
void reject(auto action) {
    try {
        action();
    } catch (const std::invalid_argument &) {
        ++checks;
        return;
    }
    throw std::runtime_error("Accepted mismatched contract evidence");
}

// Stand-ins for the three existing import roles. No ID generation or SQL.
migration::Report source() {
    migration::Report owner;
    owner.careerId = "01234567-89ab-4def-8012-3456789abcd1";
    owner.bandId = "01234567-89ab-4def-a012-3456789abcd2";
    owner.musicianId = "01234567-89ab-4def-b012-3456789abcd3";
    owner.events = {
        {v1::Event::Decision, int(Choice::Promote)}, {v1::Event::Garage, 80}, {v1::Event::Club, 90}};
    owner.chapter = Plan(owner.events).chapter();
    owner.cashCents = owner.chapter.cash * 100;
    return owner;
}

History arrival(const migration::Report &owner, Route route, bool refuseManager = false) {
    const Plan plan(owner.events);
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(Amp::Jo)
                             .reply(Reply::RehearseWithLia)
                             .duel(Result::Won, route == Route::Divinopolis ? Slot::Sunday : Slot::Saturday)
                             .finishOpening()
                             .leave(Exit::Radio);
    auto table = recap::evidence(plan, opening);
    if (refuseManager)
        table = table.record({Id::DeclineDario});
    return table.record({Id::Contract, int(route)}).record({Id::Depart});
}

void provenance(const migration::Report &owner) {
    const auto trip = arrival(owner, Route::SeteLagoas);
    const auto proof = Contract::capture(owner, trip, {}, Gate{});
    const auto alternate = arrival(owner, Route::SeteLagoas, true);
    check(alternate.balance() == trip.balance(), "Need a trip with the same fare");
    reject([&] { (void)proof.restore(owner, alternate); });
    const auto before = History(Plan(owner.events)).resume(trip.events().first(trip.events().size() - 1));
    reject([&] { (void)Contract::capture(owner, before); });
    reject([&] { (void)proof.restore(owner, before); });
    reject([&] { (void)Contract::capture(owner, History(Plan(owner.events))); });
    auto other = owner;
    other.slot = 2;
    reject([&] { (void)proof.restore(other, trip); });
    for (const auto field :
         {&migration::Report::careerId, &migration::Report::bandId, &migration::Report::musicianId}) {
        other = owner;
        (other.*field).back() = 'f';
        check(Contract::capture(other, trip, {}, Gate{}) != proof, "UUID ignored when the events matched");
        reject([&] { (void)proof.restore(other, trip); });
        (other.*field).clear();
        reject([&] { (void)Contract::capture(other, trip); });
    }
    other = owner;
    other.bandId = owner.musicianId;
    reject([&] { (void)Contract::capture(other, trip); });
    other = owner;
    other.slot = 3;
    reject([&] { (void)Contract::capture(other, trip); });
    other = owner;
    ++other.cashCents;
    reject([&] { (void)Contract::capture(other, trip); });
    other = owner;
    other.events = {
        {v1::Event::Decision, int(Choice::Rehearse)}, {v1::Event::Garage, 81}, {v1::Event::Club, 80}};
    other.chapter = Plan(other.events).chapter();
    const auto different = arrival(other, Route::SeteLagoas);
    check(other.chapter.cash == owner.chapter.cash && std::ranges::equal(trip.events(), different.events()),
          "Expected indistinguishable v2 rows on these two v1 origins");
    reject([&] { (void)Contract::capture(owner, different); });
    reject([&] { (void)proof.restore(owner, different); });
    reject([&] { (void)proof.restore(other, different); });
}

void festivalEvidence(const migration::Report &owner) {
    const auto trip = arrival(owner, Route::Divinopolis);
    const auto lia = Session(trip).choose(festival::Choice::ExtraLia);
    const auto jo = Session(trip).choose(festival::Choice::HelpJo);
    const auto late = trip.record({Id::Settlement}).record({Id::Reunion});
    const auto early = jo.history().record({Id::Settlement});
    const auto without = Contract::capture(owner, trip);
    const auto soundcheck = Contract::capture(owner, trip, lia.record());
    const auto setup = Contract::capture(owner, jo.history(), jo.record());
    check(without != soundcheck && soundcheck != setup && !without.restore(owner, late).afternoon,
          "Inferred an unconfirmed afternoon");
    const auto restored = soundcheck.restore(owner, late);
    check(!restored.gate && Session::resume(late, restored.afternoon.value()).liaEncorePossible() &&
              soundcheck == Contract::capture(owner, late, restored.afternoon),
          "Lost Lia's decision after the later reunion");
    const auto joAgain = setup.restore(owner, early);
    check(Session::resume(early, joAgain.afternoon.value()).choice() == festival::Choice::HelpJo &&
              setup == Contract::capture(owner, early, joAgain.afternoon),
          "Could not recover the early reunion");
    reject([&] { (void)Contract::capture(owner, trip, jo.record()); });
    reject([&] { (void)setup.restore(owner, trip); });
    reject([&] { (void)soundcheck.restore(owner, early); });
    reject([&] { (void)setup.restore(owner, late); });
    reject([&] { (void)Contract::capture(owner, trip, lia.record(), Gate{}); });
    reject([&] { (void)Contract::capture(owner, arrival(owner, Route::Divinopolis, true), lia.record()); });
    const auto bh = arrival(owner, Route::BeloHorizonte);
    reject([&] { (void)Contract::capture(owner, bh, lia.record()); });
    reject([&] { (void)Contract::capture(owner, bh, {}, Gate{}); });
    const auto fixedFee = Contract::capture(owner, bh).restore(owner, bh.record({Id::Settlement}));
    check(!fixedFee.afternoon && !fixedFee.gate, "Invented evidence for a fixed fee");
}

void stubs(const migration::Report &owner) {
    const auto trip = arrival(owner, Route::SeteLagoas);
    const auto zero = trip.record({Id::Settlement, 0});
    const auto missing = Contract::capture(owner, trip);
    const auto counted = Contract::capture(owner, trip, {}, Gate{});
    const auto complimentary = Contract::capture(owner, trip, {}, Gate{}.record({14, Door, Courtesy}));
    check(missing != counted && counted != complimentary && !missing.restore(owner, zero).gate,
          "Zero payers were mistaken for evidence of an empty house");
    const auto empty = counted.restore(owner, zero);
    check(empty.gate && empty.gate->stubs().empty() && !empty.afternoon &&
              complimentary.restore(owner, zero).gate->tally().courtesies == 1,
          "Lost the confirmed empty or complimentary-only gate");
    const std::array<sete::Stub, 3> sorted{
        {{12, Advance, Paid}, {14, Door, Courtesy}, {9'000'000'001, Door, Paid}}};
    const auto proof = Contract::capture(owner, trip, {}, Gate{}.batch(sorted));
    const auto paid = trip.record({Id::Settlement, 2});
    const auto again = proof.restore(owner, paid);
    check(std::ranges::equal(again.gate->stubs(), sorted) && again.gate->tally().payers == 2,
          "Stub details or 64-bit ID changed");
    auto permuted = sorted;
    do {
        const auto retry = Gate{}.batch(permuted).record(permuted.front());
        check(proof == Contract::capture(owner, paid, {}, retry),
              "Stub order or an exact retry changed evidence");
    } while (std::ranges::next_permutation(permuted, {}, &sete::Stub::id).found);
    for (auto index : {0, 1, 2}) {
        auto different = sorted;
        ++different[index].id;
        check(proof != Contract::capture(owner, paid, {}, Gate{}.batch(different)),
              "Changed stub ID accepted");
        different = sorted;
        different[index].source = different[index].source == Door ? Advance : Door;
        check(proof != Contract::capture(owner, paid, {}, Gate{}.batch(different)),
              "Changed issuing desk accepted");
    }
    auto swapped = sorted;
    std::swap(swapped[1].kind, swapped[2].kind);
    check(proof != Contract::capture(owner, paid, {}, Gate{}.batch(swapped)),
          "Changed paid and guest identities accepted");
    reject([&] { (void)proof.restore(owner, zero); });
    reject([&] { (void)counted.restore(owner, paid); });
    reject([&] { (void)Contract::capture(owner, paid, {}, Gate{}); });
    check(!trip.visit()->date()->receipt() && paid.balance() == trip.balance() + 500,
          "A read created a new receipt or changed cash");
}
} // namespace

int main() try {
    const auto owner = source();
    provenance(owner);
    festivalEvidence(owner);
    stubs(owner);
    std::cout << "Contract memory: " << checks << " checks, 3 cities, 6 stub permutations.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}