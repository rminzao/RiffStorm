#include "../src/game/contract_visit.h"
#include "../src/career/betim_recap.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <type_traits>

namespace {
using namespace career;
using namespace career::betim;
using events::History;
using events::Id;
using tour::setlist::Phase;
using tour::settlement::Outcome;
using tour::settlement::Page;
using Contract = tour::contract::Visit;
using enum booking::Route;
using enum v1::Event;

static_assert(std::is_move_constructible_v<Contract> && !std::is_copy_constructible_v<Contract>);
const std::array<std::string, 2> catalog{"Asfalto", "Betim"};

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
    throw std::runtime_error("Invalid show or attempt accepted");
}

History signedDate(booking::Route city) {
    constexpr std::array<itinerary::Record, 3> facts{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(facts);
    const auto band = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                          .soundcheck(Amp::Jo)
                          .reply(Reply::RehearseWithLia)
                          .duel(Result::Won, city == Divinopolis ? Slot::Sunday : Slot::Saturday)
                          .finishOpening()
                          .leave(Exit::Radio);
    return recap::evidence(plan, band).record({Id::Contract, int(city)});
}

void original(const Contract &show, const History &trip) {
    check(show.history().balance() == trip.balance() &&
              std::ranges::equal(show.history().events(), trip.events()) &&
              !show.history().visit()->date()->receipt() &&
              show.history().visit()->owesJo() == trip.visit()->owesJo(),
          "Show paid early or changed the trip");
}

void ready(const Contract &show, const History &trip, std::size_t position) {
    check(!show.current() && show.set().phase() == Phase::Ready && show.set().played() == position &&
              !show.set().proof() && !show.hasSettlement(),
          "Expected the same unpaid track again");
    original(show, trip);
}

void playBH() {
    const auto date = signedDate(BeloHorizonte);
    reject([&] { (void)Contract(date); });
    reject([] { (void)Contract(signedDate(Decline)); });
    const auto trip = date.record({Id::Depart});
    reject([&] { (void)Contract(trip, {}, sete::Gate{}); });
    std::optional<Contract> first;
    first.emplace(trip);
    const std::array<std::string, 1> missing{"Asfalto"};
    reject([&] { (void)first->start(missing); });
    ready(*first, trip, 0);

    const auto lost = first->start(catalog);
    first->audioFailed(lost);
    reject([&] { first->audioFailed(lost); });
    ready(*first, trip, 0);
    const auto token = first->start(catalog);
    auto moved = std::move(first);
    auto &show = moved.value();
    check(token == show.current() && token->id == "Asfalto" && token->index == 0,
          "Moving the host lost a live attempt");
    reject([&] { (void)show.start(catalog); });
    reject([&] { show.report({lost, lost->id, Outcome::Completed}, catalog); });
    reject([&] { show.report({token, "Betim", Outcome::Completed}, catalog); });
    reject([&] { show.report({token, token->id, Outcome::Practice}, catalog); });
    check(show.current() == token && !show.hasSettlement(), "Invalid report displaced playback");
    show.report({token, token->id, Outcome::Completed}, catalog);
    reject([&] { show.report({token, token->id, Outcome::Completed}, catalog); });
    ready(show, trip, 1);

    const auto next = show.start(catalog);
    check(next->id == "Betim" && next->index == 1 && next->route == BeloHorizonte, "Wrong second track");
    reject([&] { (void)show.restart(missing); });
    ready(show, trip, 1);
    const auto interrupted = show.start(catalog);
    const auto retry = show.restart(catalog);
    check(retry != interrupted && retry == show.current() && retry->id == next->id &&
              retry->index == next->index,
          "Restart switched songs or reused a token");
    reject([&] { show.audioFailed(interrupted); });
    reject([&] { show.report({interrupted, interrupted->id, Outcome::Completed}, catalog); });
    show.report({retry, retry->id, Outcome::Failed}, catalog);
    ready(show, trip, 1);
    const auto last = show.start(catalog);
    show.report({last, last->id, Outcome::Completed}, catalog);
    const Contract &view = show;
    check(view.hasSettlement() && view.set().proof() && !view.current() &&
              view.set().phase() == Phase::Complete && view.set().played() == 2 &&
              view.settlement().page() == Page::Review && view.settlement().receipt().payout() == 25'200,
          "Last track did not produce exactly one review");
    original(view, trip);
    reject([&] { show.report({last, last->id, Outcome::Completed}, catalog); });
    reject([&] { (void)show.restart(catalog); });
    reject([&] { (void)show.start(catalog); });
    check(show.settlement().choose(1) && !show.settlement().choose(1) &&
              show.history().balance() == 127'200 &&
              show.history().events().size() == trip.events().size() + 1 &&
              view.settlement().page() == Page::Paid,
          "Repeated or missing BH payment");
    const tour::settlement::Controller reopened(trip, *view.set().proof());
    check(reopened.page() == Page::Paid && reopened.balance() == show.history().balance(),
          "The show and review used independent proofs");
    reject([&] { (void)Contract(show.history()); });
    check(show.exit() && !show.exit() && show.history().balance() == 127'200,
          "Closing the receipt lost its payment");
}

void otherRoutes() {
    const auto gateTrip = signedDate(SeteLagoas).record({Id::Depart});
    reject([&] { (void)Contract(gateTrip); });
    auto sold = sete::Gate{}.record({100, sete::Source::Door, sete::Kind::Paid});
    Contract gate(gateTrip, {}, sold);
    sold = sold.record({101, sete::Source::Advance, sete::Kind::Paid});
    const auto concert = gate.start(catalog);
    gate.report({concert, concert->id, Outcome::Completed}, catalog);
    check(gate.settlement().tally()->payers == 1 && gate.settlement().receipt().payout() == 250 &&
              sold.tally().payers == 2 && gate.settlement().choose(0),
          "A caller replaced the initial gate snapshot");
    original(gate, gateTrip);

    const auto festivalTrip = signedDate(Divinopolis).record({Id::Depart});
    const auto lia = festival::Session(festivalTrip).choose(festival::Choice::ExtraLia);
    const auto jo = festival::Session(festivalTrip).choose(festival::Choice::HelpJo);
    reject([&] { (void)Contract(festivalTrip); });
    reject([&] { (void)Contract(festivalTrip, jo.record()); });
    reject([&] { (void)Contract(jo.history(), lia.record()); });
    reject([&] { (void)Contract(gateTrip, lia.record(), sold); });
    Contract fest(lia.history(), lia.record());
    const auto stage = fest.start(catalog);
    reject([&] { fest.report({concert, concert->id, Outcome::Completed}, catalog); });
    fest.report({stage, stage->id, Outcome::Completed}, catalog);
    check(fest.settlement().festival()->liaEncorePossible() && fest.settlement().choose(1) &&
              festival::Session::resume(fest.history(), fest.record().value()).liaEncorePossible(),
          "Festival lost the afternoon across the receipt");
    Contract left(jo.history(), jo.record());
    const auto live = left.start(catalog);
    left.report({live, live->id, Outcome::Abandoned}, catalog);
    check(!left.hasSettlement() && left.set().phase() == Phase::Exited && !left.current(),
          "Abandoned set could collect");
    original(left, jo.history());
}
} // namespace

int main() {
    try {
        playBH();
        otherRoutes();
        std::cout << "Contract visit OK: move, restart, audio failure, stale reports, single proof, gate and "
                     "festival memory\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
