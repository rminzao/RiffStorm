#include "../src/game/sete_preview.h"
#include "../src/career/betim_recap.h"
#include "../src/career/sete_gate.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using tour::sete::Preview;
using enum v1::Event;

constexpr std::array<itinerary::Record, 3> ads{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

History opening(const itinerary::Plan &plan, Reply answer = Reply::RehearseWithLia,
                Result result = Result::Won, Slot slot = Slot::Saturday, Exit exit = Exit::LoadGear) {
    const auto stage = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(answer)
                           .duel(result, slot)
                           .finishOpening()
                           .leave(exit);
    return recap::evidence(plan, stage);
}

void eligibility(const itinerary::Plan &plan, const History &table) {
    for (std::size_t n = 0; n < table.events().size(); ++n)
        check(!Preview::open(History(plan).resume(table.events().first(n))),
              "Offered a quote before the player left Betim");
    check(!Preview::open(opening(plan, Reply::PromiseSaturday)) &&
              !Preview::open(opening(plan, Reply::RehearseWithLia, Result::Lost, Slot::Sunday)) &&
              !Preview::open(opening(plan, Reply::PromiseSaturday, Result::Won, Slot::Sunday)),
          "Ignored a broken promise, a loss or Jo's referral");
    check(Preview::open(opening(plan, Reply::RehearseWithLia, Result::Won, Slot::Saturday, Exit::Radio))
              .has_value(),
          "An amp debt incorrectly blocked Beto's referral");
    for (auto route : {Route::SeteLagoas, Route::BeloHorizonte, Route::Decline}) {
        const auto decided = table.record({Id::Contract, int(route)});
        check(!Preview::open(decided), "Reopened a signed or declined offer");
        if (route == Route::SeteLagoas) {
            const auto onRoad = decided.record({Id::Depart});
            check(!Preview::open(onRoad) && !Preview::open(onRoad.record({Id::Settlement, 133})),
                  "Offered a second trip or treated real receipts as predictions");
        }
    }
}

void navigation(const History &table) {
    auto preview = Preview::open(table).value();
    const auto initial = preview.projection();
    check(initial.payers == 0 && initial.capacity == 200 && initial.breakEven == 32 &&
              initial.before == 102'000 && initial.travel == 8'000 && initial.perPayer == 250 &&
              initial.payout == 0 && initial.result == -8'000 && initial.balance == 94'000 &&
              initial.bhResult == 25'200 && initial.bhAvailable,
          "Invented sales or incorrect starting cash");
    check(!preview.adjust(-1) && !preview.jump(-1) && !preview.set(-1) && !preview.set(201),
          "Crossed a gate boundary");
    for (int bad : {(std::numeric_limits<int>::min)(), -2, 0, 2, (std::numeric_limits<int>::max)()})
        check(!preview.adjust(bad) && !preview.jump(bad), "Invalid direction accepted");
    check(preview.projection() == initial, "Rejected input changed the projection");

    constexpr std::array points{0, 32, 132, 133, 200};
    constexpr std::array results{-8000, 0, 25'000, 25'250, 42'000};
    for (std::size_t i = 1; i < points.size(); ++i) {
        check(preview.jump(1), "Missing forward landmark");
        const auto state = preview.projection();
        check(state.payers == points[i] && state.result == results[i] && state.vsBH == results[i] - 25'200 &&
                  state.balance == state.before + state.result,
              "Incorrect landmark or Dario comparison");
    }
    check(!preview.adjust(1) && !preview.jump(1), "Sold beyond capacity");
    for (int n : {133, 132, 32, 0})
        check(preview.jump(-1) && preview.projection().payers == n, "Missing reverse landmark");
    check(preview.set(130) && preview.adjust(1) && preview.projection().payers == 131 && preview.jump(1) &&
              preview.projection().payers == 132 && preview.adjust(-1) && preview.jump(-1) &&
              preview.projection().payers == 32,
          "Mixed increments and jumps failed");

    check(preview.set(133) && preview.projection().balance == 127'250 && preview.projection().vsBH == 50,
          "Lost the fifty cent advantage");
    check(Preview::open(table)->projection() == initial && !preview.visit().date() &&
              preview.visit().balance() == table.balance(),
          "Persisted an assumption or signed a date");
}

void compareGate(const History &offer, booking::Cents expectedCash, bool bhAvailable) {
    const auto original = offer;
    auto risk = Preview::open(offer).value();
    sete::Gate gate;
    constexpr std::array landmarks{0, 32, 132, 133, 200};
    for (int n = 0; n <= 200; ++n) {
        if (n > 0) {
            check(risk.adjust(1), "Could not inspect the next hypothesis");
            gate = gate.record({n, n % 2 ? sete::Source::Advance : sete::Source::Door, sete::Kind::Paid});
        }
        const auto shown = risk.projection();
        const auto counted = gate.tally();
        check(shown.payers == n && shown.payers == counted.payers &&
                  shown.capacity == counted.remaining + counted.payers &&
                  shown.breakEven == counted.breakEven && shown.payout == counted.payout &&
                  shown.result == counted.result && shown.before == expectedCash &&
                  shown.balance == expectedCash + counted.result,
              "Hypothetical total diverged from the checked stubs");
        check(shown.bhAvailable == bhAvailable && shown.vsBH == counted.result - shown.bhResult &&
                  shown.bhResult == 25'200 && risk.visit().canChoose(Route::BeloHorizonte) == bhAvailable,
              "Comparing BH reinstated Dario or forgot the benchmark");

        // A jump from any arbitrary count must land strictly on the next
        // marker, including the two adjacent values around the BH guarantee.
        auto ahead = risk;
        const auto next = std::ranges::upper_bound(landmarks, n);
        check(ahead.jump(1) == (next != landmarks.end()) &&
                  ahead.projection().payers == (next == landmarks.end() ? n : *next),
              "Skipped a forward landmark");
        auto behind = risk;
        const auto here = std::ranges::lower_bound(landmarks, n);
        check(behind.jump(-1) == (here != landmarks.begin()) &&
                  behind.projection().payers == (here == landmarks.begin() ? n : *(here - 1)),
              "Skipped a reverse landmark");
        check(risk.projection() == shown && !risk.visit().date() &&
                  risk.visit().balance() == original.balance() && !offer.visit()->date() &&
                  offer.visit()->canChoose(Route::SeteLagoas) &&
                  std::ranges::equal(original.events(), offer.events()),
              "Inspecting a price became a choice or modified the trip");
    }
}

void purchasesAndRefusals(const History &table) {
    for (bool pedal : {false, true}) {
        for (bool connector : {false, true}) {
            const auto expected = table.balance() - (pedal ? 9'000 : 0) - (connector ? 2'500 : 0);
            for (bool decline : {false, true}) {
                auto offer = table;
                if (pedal)
                    offer = offer.record({Id::Pedal});
                if (decline)
                    offer = offer.record({Id::DeclineDario});
                if (connector)
                    offer = offer.record({Id::Connector});
                compareGate(offer, expected, !decline);
                check(offer.visit()->hasPedal() == pedal && offer.visit()->hasConnector() == connector &&
                          offer.visit()->canChoose(Route::BeloHorizonte) == !decline &&
                          offer.balance() == expected,
                      "Preview changed a purchase or manager refusal");
            }
        }
    }
}

} // namespace

int main() {
    try {
        const itinerary::Plan plan(ads);
        const auto table = opening(plan);
        eligibility(plan, table);
        navigation(table);
        purchasesAndRefusals(table);
        std::cout << "Sete preview OK: Beto only, 5 landmarks, 1608 gate comparisons, 3216 jumps\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
