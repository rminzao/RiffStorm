#include "../src/game/betim_table.h"
#include "../src/game/betim_departure.h"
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
using itinerary::Record;
using tableKey = tour::table::Command;
using tableMenu = tour::table::Controller;
using workshop::Action;
using workshop::Block;
using enum itinerary::Transport;
using enum v1::Event;

// Witnesses for the legal v1 bounds found by sete_sensitivity. No synthetic
// cash injection, ticket estimates or second sweep of the audience grid.
constexpr std::array<Record, 4> lowest{
    {{Decision, int(Choice::Promote)}, {Garage, 25}, {Upgrade, upgradeCost}, {Club, 0}}};
constexpr std::array<Record, 3> highest{{{Decision, int(Choice::Rehearse)}, {Garage, 100}, {Club, 100}}};

struct City {
    Action action;
    tableKey command;
    Route route;
};
constexpr std::array cities{City{Action::Divinopolis, tableKey::Divinopolis, Route::Divinopolis},
                            City{Action::SeteLagoas, tableKey::SeteLagoas, Route::SeteLagoas},
                            City{Action::BeloHorizonte, tableKey::BeloHorizonte, Route::BeloHorizonte}};

struct Range {
    Cents low = (std::numeric_limits<Cents>::max)(), high = 0;
    void include(Cents value) {
        low = std::min(low, value);
        high = std::max(high, value);
    }
    bool operator==(const Range &) const = default;
};
struct Study {
    std::array<Range, 3> road{}, both{};
    int comparisons{}, purchases{}, blocked{}, lateHelp{};
};

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void press(tableMenu &menu, tableKey key) {
    for (int i = 0; i < menu.count(); ++i)
        if (menu.command(i) == key && menu.choose(i))
            return;
    throw std::runtime_error("Missing menu command");
}

// At the equipment page, lock in the available offers, fare and item price.
// Check that prediction against the real signature and departure controls.
// No concert receipts or projections of audience revenue enter this budget.
void compare(const Plan &plan, const workshop::Board &before, Cents cost, const History &after,
             Study &study) {
    const auto remaining = before.balance - cost;
    const auto updated = workshop::preview(after);
    const auto band = after.visit().value();
    check(remaining == updated.balance && remaining == after.balance(), "Wrong spendable cash");
    for (std::size_t i = 0; i < cities.size(); ++i) {
        const auto city = cities[i];
        const auto offer = before.get(city.action);
        const auto actual = updated.get(city.action);
        check(offer.block == actual.block && offer.terms == actual.terms && offer.block != Block::Cash &&
                  offer.available() == band.canChoose(city.route),
              "Equipment changed access or travel terms");
        if (!offer.available())
            continue;
        const auto predicted = remaining - offer.terms.travel;
        check(predicted >= 0 && offer.cost == 0 &&
                  offer.terms.travel == (city.route == Route::BeloHorizonte ? 0 : 8'000),
              "Included a guarantee, Dario commission or second ride from Contagem");

        auto menu = tableMenu::resume(plan, after);
        for (auto key : {tableKey::Pool, tableKey::Offers, city.command, tableKey::Review, tableKey::Sign})
            press(menu, key);
        tour::departure::Controller travel(menu.history());
        check(travel.balance() == remaining && travel.route() == city.route &&
                  travel.afterTravel() == predicted && travel.history().events().back().delta == 0,
              "Signature changed the budget");
        check(travel.choose(0) && travel.choose(1) && travel.page() == tour::departure::Page::Arrived &&
                  travel.balance() == predicted && travel.afterTravel() == predicted &&
                  travel.history().events().back().delta == -offer.terms.travel &&
                  !travel.visit().date()->receipt() && travel.visit().owesJo() == band.owesJo(),
              "The actual trip disagreed with the pre-purchase budget");
        study.road[i].include(predicted);
        if (band.hasPedal() && band.hasConnector())
            study.both[i].include(predicted);
        ++study.comparisons;

        if (city.route == Route::Divinopolis && band.owesJo()) {
            const auto helped = travel.history().record({Id::Reunion});
            const auto later = workshop::preview(helped);
            check(!helped.visit()->owesJo() && helped.visit()->benchOpen() && helped.balance() == predicted &&
                      later.get(Action::Pedal).block == Block::Closed &&
                      later.get(Action::Connector).block == Block::Closed,
                  "Later help reopened Betim or refunded travel");
            ++study.lateHelp;
        }
    }
}

// Walk both orderings of the two distinct purchases. A blocked option has
// no price to reserve and no Buy row. Never treat it as a free upgrade.
void pieces(const Plan &plan, const History &current, Study &study) {
    for (auto key : {tableKey::Pedal, tableKey::Connector}) {
        auto menu = tableMenu::resume(plan, current);
        press(menu, tableKey::Bench);
        press(menu, tableKey::Guitar);
        press(menu, key);
        const auto before = menu.board();
        const auto option = menu.focus().value();
        const bool pedal = key == tableKey::Pedal;
        const auto band = menu.visit();
        const bool owned = pedal ? band.hasPedal() : band.hasConnector();
        check(std::ranges::equal(current.events(), menu.history().events()), "Browsing bought an item");
        if (!option.available()) {
            const auto reason = owned                           ? Block::Owned
                                : pedal && !band.hasBlueprint() ? Block::Blueprint
                                : band.owesJo()                 ? Block::Favor
                                                                : Block::None;
            check(option.block == reason && menu.count() == 1 && !menu.choose(1) &&
                      menu.board().balance == current.balance(),
                  "Unexpected budget block or free purchase");
            study.blocked += reason == Block::Favor;
            continue;
        }
        check(!owned && !band.owesJo() && option.cost == (pedal ? 9'000 : 2'500),
              "Wrong equipment price or unavailable workshop");
        press(menu, tableKey::Buy);
        check(menu.history().events().size() == current.events().size() + 1 &&
                  menu.history().events().back().delta == -option.cost &&
                  menu.visit().hasPedal() == (band.hasPedal() || pedal) &&
                  menu.visit().hasConnector() == (band.hasConnector() || !pedal),
              "Unexpected equipment debit");
        ++study.purchases;
        compare(plan, before, option.cost, menu.history(), study);
        pieces(plan, menu.history(), study);
    }
}

void table(const Plan &plan, const Visit &visit, Study &study) {
    const tableMenu menu(plan, visit);
    compare(plan, menu.board(), 0, menu.history(), study);
    pieces(plan, menu.history(), study);
}

void opening(const Plan &plan, Slot slot, Study &study) {
    const auto answer = slot == Slot::Sunday ? Reply::PromiseSaturday : Reply::RehearseWithLia;
    const auto play = [&](itinerary::Transport ride, Amp amp) {
        return Visit(plan.choose(ride)).soundcheck(amp).reply(answer).duel(Result::Won, slot).finishOpening();
    };
    const auto own = play(Van, Amp::Own).leave(Exit::SkipRadio);
    const auto loan = play(LeaveWithBeto, Amp::Jo);
    // Two mutually exclusive exits from the very same completed opening.
    const auto pending = loan.leave(Exit::Radio);
    const auto helped = loan.leave(Exit::LoadGear);
    check(pending.owesJo() && !helped.owesJo() && !pending.benchOpen() && helped.benchOpen() &&
              pending.balance() == helped.balance() && pending.reputation() == helped.reputation() + 3 &&
              pending.balance() - own.balance() == 6'000 && pending.referral() == helped.referral(),
          "Helping Jo cost money or changed the referral");
    for (const auto &visit : {own, pending, helped}) {
        check(visit.canChoose(Route::Divinopolis) == (slot == Slot::Sunday) &&
                  visit.canChoose(Route::SeteLagoas) == (slot == Slot::Saturday) &&
                  visit.canChoose(Route::BeloHorizonte),
              "Expected one referral and Dario before buying");
        table(plan, visit, study);
    }
}

void study() {
    const Plan low(lowest), high(highest);
    check(low.balance() == 357 && high.balance() == 725, "The starting witnesses changed");
    Study totals;
    for (const auto &plan : {low, high}) {
        opening(plan, Slot::Sunday, totals);
        opening(plan, Slot::Saturday, totals);
        // Without a blueprint only the connector may reduce the BH budget.
        const auto lost = Visit(plan.choose(Van))
                              .soundcheck(Amp::Own)
                              .reply(Reply::PromiseSaturday)
                              .duel(Result::Lost, Slot::Sunday)
                              .finishOpening()
                              .leave(Exit::SkipRadio);
        check(lost.canChoose(Route::BeloHorizonte) && !lost.canChoose(Route::Divinopolis) &&
                  !lost.canChoose(Route::SeteLagoas),
              "Loss created an extra road");
        table(plan, lost, totals);
    }
    check(totals.road == std::array{Range{32'200, 86'500}, Range{46'200, 100'500}, Range{40'200, 108'500}} &&
              totals.both == std::array{Range{32'200, 75'000}, Range{46'200, 89'000}, Range{40'200, 97'000}},
          "Wrong post-travel cash envelope");
    check(totals.comparisons == 92 && totals.purchases == 34 && totals.blocked == 8 && totals.lateHelp == 2,
          "Missing an order, referral or favor state");
    std::cout << totals.purchases << " purchases, " << totals.comparisons << " departures, " << totals.blocked
              << " favor blocks, " << totals.lateHelp << " festival setups. "
              << "With both items (cents): Div " << totals.both[0].low << ".." << totals.both[0].high
              << ", Sete " << totals.both[1].low << ".." << totals.both[1].high << ", BH "
              << totals.both[2].low << ".." << totals.both[2].high << ".\n";
}
} // namespace

int main() try { study(); } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
