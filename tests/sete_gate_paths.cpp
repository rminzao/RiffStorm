#include "../src/game/betim_table.h"
#include "../src/game/betim_departure.h"
#include "../src/game/contract_visit.h"
#include <array>
#include <iostream>
#include <type_traits>

namespace {
using namespace career;
using namespace career::betim;
using events::History;
using events::Id;
using sete::Gate;
using Contract = tour::contract::Visit;
using Payment = tour::settlement::Controller;
using Proof = tour::settlement::Proof;
using Key = tour::table::Command;
using Note = std::optional<festival::Record>;
using enum v1::Event;

// A projection and even its paid count must not become a box-office credential.
template <class T>
constexpr bool forecastOnly =
    !std::is_constructible_v<Gate, T> && !std::is_constructible_v<Contract, const History &, Note, T> &&
    !std::is_constructible_v<Payment, const History &, const Proof &, T>;
static_assert(forecastOnly<tour::sete::Preview> && forecastOnly<tour::sete::Projection> && forecastOnly<int>);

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
    throw std::runtime_error("A forecast authorized a show or a payment");
}

void same(const History &left, const History &right) {
    check(left.balance() == right.balance() && left.visit()->date() == right.visit()->date() &&
              std::ranges::equal(left.events(), right.events()),
          "Forecast leaked into the trip");
}

void press(tour::table::Controller &table, Key key) {
    for (int i = 0; i < table.count(); ++i)
        if (table.command(i) == key && table.choose(i))
            return;
    throw std::runtime_error("Missing table action");
}

History path(tour::table::Controller table, int hypothesis, const Gate &checked) {
    const auto before = table.history();
    press(table, Key::Simulate);
    check(table.simulation().set(hypothesis), "Cannot inspect this offer");
    const auto quote = table.simulation().projection();
    check(quote.payers != checked.tally().payers, "Test requires a contradictory count");
    for (auto key : {Key::Back, Key::Review, Key::Back})
        press(table, key);
    same(before, table.history());
    check(!table.board().selected && !table.visit().date(), "Cancelled review signed the date");

    press(table, Key::Review);
    press(table, Key::Sign);
    tour::departure::Controller road(table.history());
    check(road.choose(0) && road.choose(1), "No arrival");
    const auto &arrival = road.history();
    check(arrival.balance() == before.balance() - quote.travel && !road.visit().date()->receipt(),
          "Forecast paid a fare or granted an advance");
    reject([&] { (void)Contract(arrival); }); // Includes the zero forecast.
    Contract show(arrival, {}, checked);
    const std::array<std::string, 1> catalog{"Asfalto"};
    const auto play = show.start(catalog);
    show.report({play, play->id, tour::settlement::Outcome::Completed}, catalog);
    const auto &proof = show.set().proof().value();
    reject([&] { (void)Payment(arrival, proof); });

    // History replays a count, not ticket IDs. A raw event copied from a
    // projection cannot be accepted as a completed payment under this proof.
    const auto forged = arrival.record({Id::Settlement, quote.payers});
    reject([&] { (void)Payment(forged, proof, checked); });
    auto &desk = show.settlement();
    check(desk.tally() == checked.tally() && desk.receipt().payers == 2 &&
              desk.receipt().balance != quote.balance && desk.choose(0) && !desk.choose(1),
          "A cancelled receipt accepted the simulation");
    same(arrival, show.history());

    Payment review(arrival, proof, checked);
    check(review.choose(1) && !review.choose(1) && review.balance() == arrival.balance() + 500 &&
              review.history().events().back().command == events::Command{Id::Settlement, 2},
          "Expected only the two identified paid stubs");
    reject([&] { (void)Payment(forged, proof, checked); });
    same(review.history(), Payment(arrival, proof, checked).history());
    return review.history();
}
} // namespace

int main() try {
    constexpr std::array<itinerary::Record, 3> chapter{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(chapter);
    const auto band = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                          .soundcheck(Amp::Jo)
                          .reply(Reply::RehearseWithLia)
                          .duel(Result::Won, Slot::Saturday)
                          .finishOpening()
                          .leave(Exit::Radio);
    tour::table::Controller offer(plan, band);
    for (auto key : {Key::Pool, Key::Offers, Key::SeteLagoas})
        press(offer, key);

    // Independent, explicit test fixture. No audience generation or actual client input.
    constexpr std::array<sete::Stub, 3> stubs{{{11, sete::Source::Advance, sete::Kind::Paid},
                                               {34, sete::Source::Door, sete::Kind::Courtesy},
                                               {57, sete::Source::Door, sete::Kind::Paid}}};
    const auto gate = Gate{}.batch(stubs);
    const auto low = path(offer, 0, gate);
    const auto high = path(offer, 200, gate);
    same(low, high);
    std::cout << "Sete: forecasts 0 and 200, identical receipt for 2 paid and 1 guest, +500 cents.\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
