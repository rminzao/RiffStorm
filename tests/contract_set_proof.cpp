#include "../src/game/contract_set.h"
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
using tour::setlist::Amplifier;
using tour::setlist::Cut;
using tour::setlist::Phase;
using tour::setlist::Program;
using tour::settlement::Outcome;
using tour::settlement::Page;
using Show = tour::setlist::Controller;
using Desk = tour::settlement::Controller;
using enum v1::Event;

// Synthetic IDs and host reports only. All contracts deliberately share
// one ID to test that a song name cannot identify a city or a live attempt.
const std::array<std::string, 3> catalog{"test-id-1", "test-id-2", "test-id-3"};
const Program bh{Route::BeloHorizonte,
                 Amplifier::House,
                 {{"test-id-1", Cut::ShortNoLongSolo}, {"test-id-2", Cut::ShortNoLongSolo}}};
const Program festivalSet{
    Route::Divinopolis, Amplifier::Band, {{"test-id-1", Cut::Other, true}, {"test-id-3"}}};
const Program seteDate{Route::SeteLagoas, Amplifier::Band, {{"test-id-1", Cut::LongFullSolo}}};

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
    throw std::runtime_error("Accepted a report, proof or receipt from another show");
}

History arrive(Route city) {
    constexpr std::array<itinerary::Record, 3> facts{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(facts);
    const auto stage = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(Reply::RehearseWithLia)
                           .duel(Result::Won, city == Route::Divinopolis ? Slot::Sunday : Slot::Saturday)
                           .finishOpening()
                           .leave(Exit::Radio);
    return recap::evidence(plan, stage).record({Id::Contract, int(city)}).record({Id::Depart});
}

void unfinished(const Show &show, std::size_t position, Phase phase) {
    check(!show.proof() && show.phase() == phase && show.played() == position &&
              !show.history().visit()->date()->receipt(),
          "An unfinished performance earned a receipt");
}

void complete(Show &show) {
    const auto &tracks = show.set().tracks;
    for (std::size_t n = 0; n < tracks.size(); ++n) {
        unfinished(show, n, Phase::Ready);
        const auto token = show.start(catalog);
        show.report({token, tracks[n].id, Outcome::Completed}, catalog);
        reject([&] { show.report({token, tracks[n].id, Outcome::Completed}, catalog); });
    }
    check(show.phase() == Phase::Complete && show.proof() && show.played() == tracks.size(),
          "All songs finished without a show proof");
}

History confirm(Desk &desk, booking::Cents expected) {
    const auto before = desk.history();
    check(desk.page() == Page::Review && !desk.visit().date()->receipt() &&
              desk.receipt().balance == expected && desk.balance() == before.balance(),
          "The last track settled the fee before confirmation");
    check(desk.choose(1) && desk.page() == Page::Paid && !desk.choose(1) && desk.balance() == expected &&
              desk.history().events().size() == before.events().size() + 1 &&
              desk.history().events().back().command.id == Id::Settlement,
          "Missing, premature or repeated settlement");
    return desk.history();
}

void reports() {
    const auto trip = arrive(bh.route);
    Show show(trip, bh);
    Show other(trip, bh);
    Show gate(arrive(seteDate.route), seteDate);
    const auto token = show.start(catalog);
    const auto unrelated = other.start(catalog);
    const auto otherTown = gate.start(catalog);
    const auto imitation = std::make_shared<const tour::setlist::Play>(*token);
    for (const auto &wrong : {unrelated, otherTown, imitation, tour::setlist::Attempt{}})
        reject([&] { show.report({wrong, token->id, Outcome::Completed}, catalog); });
    reject([&] { show.report({token, bh.tracks[1].id, Outcome::Completed}, catalog); });
    reject([&] { show.report({token, token->id, Outcome::Practice}, catalog); });
    reject([&] { show.report({token, token->id, Outcome(91)}, catalog); });
    unfinished(show, 0, Phase::Playing);

    show.report({token, token->id, Outcome::Failed}, catalog);
    unfinished(show, 0, Phase::Ready);
    const auto retry = show.start(catalog);
    check(retry != token && retry->id == token->id, "Reused a failed attempt");
    reject([&] { show.report({token, token->id, Outcome::Completed}, catalog); });
    show.report({retry, retry->id, Outcome::Completed}, catalog);
    unfinished(show, 1, Phase::Ready);

    // Failing the second BH song still leaves only song two to replay.
    const auto second = show.start(catalog);
    reject([&] { show.report({retry, retry->id, Outcome::Completed}, catalog); });
    show.report({second, second->id, Outcome::Failed}, catalog);
    unfinished(show, 1, Phase::Ready);
    const auto last = show.start(catalog);
    check(last->index == 1 && last->id == second->id && last != second, "Wrong BH retry");
    reject([&] { show.report({second, second->id, Outcome::Completed}, catalog); });
    show.report({last, last->id, Outcome::Completed}, catalog);
    reject([&] { show.report({last, last->id, Outcome::Completed}, catalog); });
    check(show.proof() && show.played() == 2 && show.history().balance() == 102'000, "Wrong BH finish");
    const auto proof = show.proof().value();
    reject([&] { (void)Desk(gate.history(), proof, sete::Gate{}); });
    reject([&] { (void)Desk(trip, proof, sete::Gate{}); });
    constexpr std::array<itinerary::Record, 3> alternate{
        {{Decision, int(Choice::Rehearse)}, {Garage, 81}, {Club, 80}}};
    const auto swapped = History(itinerary::Plan(alternate)).resume(trip.events());
    reject([&] { (void)Desk(swapped, proof); });

    Desk desk(trip, proof);
    const auto paid = confirm(desk, 127'200);
    check(desk.receipt().gross == 28'000 && desk.receipt().commission == 2'800 &&
              Desk(paid, *show.proof()).page() == Page::Paid && Desk(trip, proof).page() == Page::Paid,
          "Reading the proof twice created two independent cashier sessions");
    check(!trip.visit()->date()->receipt() && !show.history().visit()->date()->receipt(),
          "Settlement leaked back into the performance");

    other.report({unrelated, unrelated->id, Outcome::Completed}, catalog);
    const auto abandoned = other.start(catalog);
    other.report({abandoned, abandoned->id, Outcome::Abandoned}, catalog);
    unfinished(other, 1, Phase::Exited);
    reject([&] { other.report({abandoned, abandoned->id, Outcome::Completed}, catalog); });
}

void festivalOrders() {
    using enum festival::Choice;
    const auto origin = arrive(festivalSet.route);
    const auto jo = festival::Session(origin).choose(HelpJo);
    const auto lia = festival::Session(origin).choose(ExtraLia);
    reject([&] { (void)Show(origin, festivalSet, jo.record()); });
    reject([&] { (void)Show(jo.history(), festivalSet, lia.record()); });
    reject([&] { (void)Show(arrive(bh.route), bh, lia.record()); });
    Show rehearsal(lia.history(), festivalSet, lia.record());
    Show setup(jo.history(), festivalSet, jo.record());
    complete(rehearsal);
    complete(setup);
    Desk withLia(origin, *rehearsal.proof());
    Desk withJo(jo.history(), *setup.proof());
    check(withLia.festival()->choice() == ExtraLia && withLia.festival()->liaEncorePossible() &&
              withJo.festival()->choice() == HelpJo && !withJo.festival()->liaEncorePossible(),
          "Swapped the use of the festival soundcheck slot");
    const auto paidLater = confirm(withLia, 115'000);
    const auto paidEarlier = confirm(withJo, 115'000);
    check(paidLater.visit()->owesJo() && !paidEarlier.visit()->owesJo(), "Erased the load-out debt");
    const auto sabara = paidLater.record({Id::Reunion});
    reject([&] { (void)Desk(sabara, *setup.proof()); });
    reject([&] { (void)Desk(paidEarlier, *rehearsal.proof()); });
    Desk reopened(sabara, *rehearsal.proof());
    check(reopened.festival()->liaEncorePossible() && !reopened.visit().owesJo(),
          "Forgot the encore after helping Jo later");
}

sete::Gate tickets(int start) {
    sete::Gate gate;
    for (int i = 0; i < 133; ++i)
        gate = gate.record({start + i, i % 2 ? sete::Source::Door : sete::Source::Advance, sete::Kind::Paid});
    return gate;
}

void gateRequired() {
    const auto trip = arrive(seteDate.route);
    Show concert(trip, seteDate);
    complete(concert);
    reject([&] { (void)Desk(trip, *concert.proof()); });
    const auto confirmed = tickets(1);
    Desk desk(trip, *concert.proof(), confirmed);
    auto otherReview = Desk(trip, *concert.proof(), tickets(2));
    const auto paid = confirm(desk, 127'250);
    check(desk.receipt().payers == 133 && desk.receipt().result() == 25'250,
          "Lost half a real at Sete Lagoas");
    reject([&] { (void)otherReview.choose(1); });
    reject([&] { (void)Desk(paid, *concert.proof(), tickets(2)); });
    check(Desk(paid, *concert.proof(), confirmed).page() == Page::Paid,
          "Reopening with identical stubs failed");

    // Explicit empty gate for an independent synthetic scenario.
    Show empty(trip, seteDate);
    complete(empty);
    Desk zero(trip, *empty.proof(), sete::Gate{});
    check(zero.receipt().payers == 0, "Confused an empty gate with a fixed guarantee");
    (void)confirm(zero, 94'000);
    reject([&] { (void)Desk(paid, *empty.proof(), sete::Gate{}); });
}
} // namespace

int main() {
    try {
        reports();
        festivalOrders();
        gateRequired();
        std::cout << "Set proof OK: BH retry, duplicate and foreign attempts, both festival orders, 133 and "
                     "0 paid\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
