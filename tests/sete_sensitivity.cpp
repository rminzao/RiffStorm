#include "../src/game/betim_table.h"
#include "../src/game/betim_departure.h"
#include "../src/career/sete_gate.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>

namespace {
using namespace career;
using namespace career::betim;
using booking::Cents;
using booking::Route;
using events::History;
using events::Id;
using itinerary::Plan;
using tour::sete::Preview;
using workshop::Action;
using enum itinerary::Transport;
using enum v1::Event;
namespace table = tour::table;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

struct Range {
    Cents low = (std::numeric_limits<Cents>::max)(), high = (std::numeric_limits<Cents>::lowest)();
    void include(Cents value) {
        low = std::min(low, value);
        high = std::max(high, value);
    }
    friend std::ostream &operator<<(std::ostream &out, const Range &range) {
        return out << range.low << ".." << range.high;
    }
};

struct Study {
    int origins{}, beto{}, jo{}, radio{}, debt{}, paths{}, refused{}, garage{}, samples{};
    Range reputation, table, road, final;
};

// A stress grid of explicitly labelled test inputs, not a prediction.
// Fill the remaining seats with test guests so even a full house can pay zero.
using Grid = std::array<sete::Tally, 201>;
Grid admissions() {
    Grid result{};
    std::array<sete::Stub, 200> house{};
    for (int i = 0; i < 200; ++i)
        house[i] = {i + 1, i % 2 ? sete::Source::Advance : sete::Source::Door, sete::Kind::Courtesy};
    for (int n = 0; n <= 200; ++n) {
        if (n)
            house[n - 1].kind = sete::Kind::Paid;
        const auto counted = sete::Gate{}.batch(house).tally();
        check(counted.payers == n && counted.courtesies == 200 - n && !counted.remaining &&
                  counted.breakEven == 32 && counted.payout == 250 * n && counted.result == 250 * n - 8'000,
              "A courtesy earned money or no longer occupied a seat");
        result[n] = counted;
    }
    check(result[32].courtesies == 168 && result[133].courtesies == 67, "Wrong occupancy limits");
    return result;
}

// Use the current menu, including the shortcut when declining Dario leaves
// no other city. This is a choice before signing, not a cancellation policy.
void garage(const Plan &plan, const History &offer, Study &s) {
    auto desk = table::Controller::resume(plan, offer);
    auto press = [&](table::Command key) {
        for (int i = 0; i < desk.count(); ++i)
            if (desk.command(i) == key)
                return desk.choose(i);
        return false;
    };
    using enum table::Command;
    check(press(Pool), "Cannot reach offers");
    if (desk.command(1) == Refusals)
        check(press(Refusals), "Cannot review refusals");
    check(press(RefuseAll) && press(DeclineAll), "Garage path unavailable before signing");
    const tour::departure::Controller home(desk.history());
    const auto date = home.visit().date().value();
    const auto band = offer.visit().value();
    check(home.page() == tour::departure::Page::Declined && home.route() == Route::Decline &&
              !date.departed() && !date.receipt() && home.balance() == offer.balance() &&
              home.visit().owesJo() == band.owesJo() &&
              home.visit().ninaTrustDelta() == band.ninaTrustDelta() &&
              home.visit().reputation() == band.reputation() && home.visit().hasPedal() == band.hasPedal() &&
              home.visit().hasConnector() == band.hasConnector(),
          "The tape triggered a show, changed equipment, paid debt or cost cash");
    ++s.garage;
}

void sweep(const Grid &grid, const History &offer, bool refused, Study &s) {
    auto risk = Preview::open(offer).value();
    const auto before = offer.balance();
    const auto signedDate = workshop::confirm(offer, Action::SeteLagoas);
    const auto trip = signedDate.record({Id::Depart});
    check(signedDate.balance() == before && trip.balance() == before - 8'000 &&
              !trip.visit()->date()->receipt() && !signedDate.visit()->canChoose(Route::Decline) &&
              trip.record({Id::Depart}).balance() == trip.balance(),
          "Charged twice or paid before playing");
    s.table.include(before);
    s.road.include(trip.balance());
    if (!refused) {
        const auto bh =
            workshop::confirm(offer, Action::BeloHorizonte).record({Id::Depart}).record({Id::Settlement});
        check(bh.balance() == before + 25'200 && bh.visit()->date()->receipt()->commission == 2'800,
              "Wrong comparison after commission");
    }
    int loss = 0, even = 0, gain = 0, above = 0;
    for (const auto &gate : grid) {
        const int n = gate.payers;
        check(risk.set(n), "The simulator rejected a legal test count");
        const auto shown = risk.projection();
        const auto paid = trip.record({Id::Settlement, n});
        const auto receipt = paid.visit()->date()->receipt().value();
        const auto retry = paid.record({Id::Depart}).record({Id::Settlement, n});
        check(shown.before == before && shown.result == gate.result &&
                  shown.balance == before + gate.result && shown.balance == paid.balance() &&
                  receipt.commission == 0 && receipt.payout() == gate.payout &&
                  receipt.result() == gate.result && receipt.payers == n &&
                  paid.events().back().delta == gate.payout &&
                  std::ranges::equal(paid.events(), retry.events()),
              "Lost cents or repeated a journey or payment");
        check(shown.bhAvailable == !refused && shown.vsBH == gate.result - 25'200 && shown.breakEven == 32 &&
                  (n < 133 ? shown.vsBH < 0 : shown.vsBH > 0) && (n != 132 || shown.vsBH == -200) &&
                  (n != 133 || shown.vsBH == 50),
              "Wrong BH benchmark or restored an unavailable manager");
        loss += gate.result < 0;
        even += gate.result == 0;
        gain += gate.result > 0;
        above += shown.vsBH > 0;
        s.final.include(paid.balance());
        ++s.samples;
    }
    check(loss == 32 && even == 1 && gain == 168 && above == 68 && !offer.visit()->date() &&
              offer.balance() == before,
          "Wrong risk intervals or a hypothetical count modified the offer");
    ++s.paths;
    s.refused += refused;
}

void equipment(const Plan &plan, const History &opening, const Grid &grid, Study &s) {
    const auto band = opening.visit().value();
    const auto offers = workshop::preview(opening);
    const bool beto = offers.get(Action::SeteLagoas).available();
    const bool saturday = band.slot() == Slot::Saturday;
    const bool radio = band.exitChoice() == Exit::Radio;
    check(beto == (saturday && band.answer() == Reply::RehearseWithLia) &&
              beto == Preview::open(opening).has_value() &&
              band.reputation() == plan.chapter().reputation + (saturday ? 8 : 3) + (radio ? 3 : 0),
          "Changed Saturday referral or reputation");
    ++s.origins;
    s.jo += offers.get(Action::Divinopolis).available();
    if (beto) {
        ++s.beto;
        s.radio += radio;
        s.debt += band.owesJo();
        s.reputation.include(band.reputation());
        check(band.ninaTrustDelta() == 0 && band.hasBlueprint(), "Trust or project changed Beto's referral");
    }
    for (bool pedal : {false, true})
        for (bool cable : {false, true}) {
            if ((pedal && !offers.get(Action::Pedal).available()) ||
                (cable && !offers.get(Action::Connector).available()))
                continue;
            auto gear = opening;
            if (pedal)
                gear = workshop::confirm(gear, Action::Pedal);
            if (cable)
                gear = workshop::confirm(gear, Action::Connector);
            const auto expected = Cents{plan.balance()} * 100 -
                                  (band.journey().transport()->route == Van ? 6'000 : 0) +
                                  (saturday ? 36'000 : 22'000) - (pedal ? 9'000 : 0) - (cable ? 2'500 : 0);
            for (bool refuse : {false, true}) {
                const auto offer = refuse ? workshop::confirm(gear, Action::DeclineDario) : gear;
                const auto now = offer.visit().value();
                check(offer.balance() == expected && now.reputation() == band.reputation() &&
                          now.ninaTrustDelta() == band.ninaTrustDelta() &&
                          now.canChoose(Route::BeloHorizonte) == !refuse &&
                          now.canChoose(Route::SeteLagoas) == beto && now.hasPedal() == pedal &&
                          now.hasConnector() == cable,
                      "Manager decision or equipment changed unrelated terms");
                garage(plan, offer, s);
                if (beto)
                    sweep(grid, offer, refuse, s);
            }
        }
}

void study(const Plan &plan, const Grid &grid, const char *label) {
    Study s;
    for (auto ride : {Van, LeaveWithBeto})
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (ride == Van && amp == Amp::Jo)
                continue;
            const auto ready = Visit(plan.choose(ride)).soundcheck(amp);
            for (auto answer : {Reply::PromiseSaturday, Reply::RehearseWithLia})
                for (int branch = 0; branch < 3; ++branch) {
                    const auto show = ready.reply(answer)
                                          .duel(branch ? Result::Won : Result::Lost,
                                                branch == 2 ? Slot::Saturday : Slot::Sunday)
                                          .finishOpening();
                    for (auto exit : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio})
                        equipment(plan, recap::evidence(plan, show.leave(exit)), grid, s);
                }
        }
    const Cents start = Cents{plan.balance()} * 100;
    check(s.origins == 36 && s.beto == 6 && s.jo == 12 && s.radio == 3 && s.debt == 1 && s.paths == 42 &&
              s.refused == 21 && s.samples == 42 * 201 && s.garage == 212,
          "Missing an origin, equipment set, manager decision or route home");
    check(s.table.low == start + 18'500 && s.table.high == start + 36'000 &&
              s.road.low == s.table.low - 8'000 && s.road.high == s.table.high - 8'000 &&
              s.final.low == s.road.low && s.final.high == s.table.high + 42'000,
          "Unexpected cash envelope across equipment choices");
    std::cout << label << " v1=" << start << " reputation=" << s.reputation << " table=" << s.table
              << " after_departure=" << s.road << " final=" << s.final << " cents\n";
}

// Bound the starting cash independently over all legal integer accuracies,
// including low-cash campaigns. Do not use any of these as demand inputs.
void extremes(const Grid &grid) {
    int count = 0;
    Plan low, high;
    for (auto choice : {Choice::Rehearse, Choice::Promote})
        for (int garageScore = 0; garageScore <= 100; ++garageScore)
            for (bool upgrade : {false, true}) {
                std::vector<itinerary::Record> rows{{Decision, int(choice)}, {Garage, garageScore}};
                if (upgrade) {
                    if (!canUpgrade(Plan(rows).chapter()))
                        continue;
                    rows.push_back({Upgrade, upgradeCost});
                }
                rows.push_back({Club, 0});
                for (int clubScore = 0; clubScore <= 100; ++clubScore) {
                    rows.back().value = clubScore;
                    const Plan plan(rows);
                    if (!count || plan.balance() < low.balance())
                        low = plan;
                    if (!count || plan.balance() > high.balance())
                        high = plan;
                    if (garageScore == 80 && clubScore == 90)
                        study(plan, grid,
                              choice == Choice::Rehearse ? (upgrade ? "Rehearse+pickup" : "Rehearse")
                                                         : (upgrade ? "Promote+pickup" : "Promote"));
                    ++count;
                }
            }
    check(count == 33'229 && low.balance() == 357 && high.balance() == 725, "Unexpected v1 cash bounds");
    study(low, grid, "Minimum");
    study(high, grid, "Maximum");
    std::cout
        << count << " v1 origins scanned. Per sample chapter: 36 Betim outcomes, 6 referrals, "
        << "42 Sete paths x 201 payer counts, 212 garage returns. Break-even 32, BH surpassed at 133.\n";
}
} // namespace

int main() try { extremes(admissions()); } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}