#include "../src/game/workshop_budget.h"
#include "../src/game/betim_departure.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using tour::workshop::budget;
using tour::workshop::Road;
using workshop::Action;
using workshop::Block;
using workshop::Board;
using workshop::confirm;
using workshop::preview;
using enum v1::Event;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

constexpr std::array<itinerary::Record, 4> chapter{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, upgradeCost}, {Club, 90}}};

History table(Slot slot, Reply answer, Result duel = Result::Won, bool owesJo = false) {
    const itinerary::Plan plan(chapter);
    const auto ride = owesJo ? itinerary::Transport::LeaveWithBeto : itinerary::Transport::Van;
    const auto visit = Visit(plan.choose(ride))
                           .soundcheck(owesJo ? Amp::Jo : Amp::Own)
                           .reply(answer)
                           .duel(duel, slot)
                           .finishOpening()
                           .leave(Exit::Radio);
    return recap::evidence(plan, visit);
}

int quotes = 0, roads = 0;
History buy(const History &before, Action item, std::optional<Route> expectedReferral, bool bh) {
    const auto board = preview(before);
    const auto prediction = budget(board, item);
    check(prediction && !board.selected && prediction->bh.has_value() == bh &&
              prediction->referral.has_value() == expectedReferral.has_value(),
          "Missing piece or unexpected offer");
    if (expectedReferral)
        check(prediction->referral->route == *expectedReferral, "Referral changed");
    if (bh)
        check(prediction->bh == Road{Route::BeloHorizonte, 0, prediction->afterPurchase},
              "Free travel was mistaken for a missing contract or an advance");
    auto shuffled = board;
    std::ranges::reverse(shuffled.options);
    check(budget(shuffled, item) == prediction && budget(board, item) == prediction &&
              !before.visit()->date(),
          "Preview depended on row order or confirmed an offer");
    const auto after = confirm(before, item);
    check(after.balance() == prediction->afterPurchase &&
              after.balance() == before.balance() - board.get(item).cost &&
              after.events().size() == before.events().size() + 1 && !budget(preview(after), item) &&
              budget(board, item) == prediction,
          "Existing equipment was offered twice or the original budget changed");
    ++quotes;
    for (const auto city : {Action::Divinopolis, Action::SeteLagoas, Action::BeloHorizonte}) {
        const auto offer = preview(after).get(city);
        const auto &road = city == Action::BeloHorizonte ? prediction->bh : prediction->referral;
        if (!offer.available()) {
            check(!road || road->route != offer.route, "Projected a blocked or declined offer");
            continue;
        }
        const auto signedDate = confirm(after, city);
        tour::departure::Controller trip(signedDate);
        check(road && road->route == trip.route() && road->travel == trip.terms().travel &&
                  road->balance == trip.afterTravel() && trip.balance() == prediction->afterPurchase &&
                  trip.choose(0) && trip.choose(1) && trip.balance() == road->balance &&
                  !trip.visit().date()->receipt(),
              "Projected balance differed from the actual departure");
        ++roads;
    }
    return after;
}

void referrals() {
    const auto festival = table(Slot::Sunday, Reply::PromiseSaturday);
    const auto plan = budget(preview(festival), Action::Pedal).value();
    check(plan.afterPurchase == 69'900 && plan.referral == Road{Route::Divinopolis, 8'000, 61'900} &&
              plan.bh == Road{Route::BeloHorizonte, 0, 69'900},
          "Workshop disagreed with the festival example");
    const auto sete = table(Slot::Saturday, Reply::RehearseWithLia);
    for (const auto &source : {festival, sete}) {
        const auto referral = source.visit()->slot() == Slot::Sunday ? Route::Divinopolis : Route::SeteLagoas;
        for (bool refuse : {false, true}) {
            const auto opening = refuse ? confirm(source, Action::DeclineDario) : source;
            const auto pedal = buy(opening, Action::Pedal, referral, !refuse);
            const auto cable = buy(opening, Action::Connector, referral, !refuse);
            const auto a = buy(pedal, Action::Connector, referral, !refuse);
            const auto b = buy(cable, Action::Pedal, referral, !refuse);
            check(a.balance() == b.balance() && !budget(preview(a), Action::Pedal) &&
                      !budget(preview(b), Action::Connector),
                  "Second purchase reused stale cash");
        }
    }
}

void restrictions() {
    const auto broken = table(Slot::Saturday, Reply::PromiseSaturday);
    (void)buy(broken, Action::Connector, {}, true);
    const auto alone = confirm(broken, Action::DeclineDario);
    (void)buy(alone, Action::Pedal, {}, false);
    const auto lost = table(Slot::Sunday, Reply::RehearseWithLia, Result::Lost);
    check(!budget(preview(lost), Action::Pedal), "Missing blueprint allowed a purchase");
    (void)buy(confirm(lost, Action::DeclineDario), Action::Connector, {}, false);
    const auto debt = table(Slot::Sunday, Reply::PromiseSaturday, Result::Won, true);
    for (auto item : {Action::Pedal, Action::Connector}) {
        check(preview(debt).get(item).block == Block::Favor && !budget(preview(debt), item),
              "A favor block became a free item");
        check(!budget(preview(confirm(broken, Action::BeloHorizonte)), item) &&
                  !budget(preview(confirm(alone, Action::DeclineAll)), item) && !budget(Board{}, item),
              "An empty or closed workshop still quoted a purchase");
    }
    for (auto key : {Action::Divinopolis, Action::SeteLagoas, Action::BeloHorizonte, Action::DeclineDario,
                     Action::DeclineAll, Action(0)})
        check(!budget(preview(broken), key), "Non-equipment action was treated as an item");
}

// Unit boundary for a future low-cash board. Derive both charges from a
// real offer. The current chapter never reaches this small a balance.
void boundary() {
    auto board = preview(table(Slot::Sunday, Reply::PromiseSaturday));
    const auto item = board.get(Action::Pedal);
    const auto fare = board.get(Action::Divinopolis).terms.travel;
    board.balance = item.cost + fare;
    const auto exact = budget(board, item.action).value();
    check(exact.referral == Road{Route::Divinopolis, fare, 0} &&
              exact.bh == Road{Route::BeloHorizonte, 0, fare},
          "Exact fare was unaffordable");
    --board.balance;
    const auto shortByOne = budget(board, item.action).value();
    check(!shortByOne.referral && shortByOne.bh == Road{Route::BeloHorizonte, 0, fare - 1},
          "Projected travel on credit or lost the covered ride");
    board.balance = item.cost - 1;
    check(!budget(board, item.action), "Projected an unaffordable part");
}
} // namespace

int main() try {
    referrals();
    restrictions();
    boundary();
    check(quotes == 19 && roads == 25, "Incomplete workshop comparisons");
    std::cout << quotes << " purchase quotes, " << roads
              << " actual departures, blocked and absent offers, exact fare.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
