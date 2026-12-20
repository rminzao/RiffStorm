#include "../src/game/betim_table.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using itinerary::Plan;
using itinerary::Record;
using tour::table::Command;
using tour::table::Controller;
using tour::table::Page;
using workshop::Action;
using workshop::Block;
using enum v1::Event;
using enum itinerary::Transport;
constexpr std::array<Record, 4> rehearsal{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
constexpr std::array<Record, 3> promotion{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void rejects(auto operation) {
    try {
        operation();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Invalid opening accepted");
}

void same(const Controller &table, const History &prior) {
    require(std::ranges::equal(table.history().events(), prior.events()) &&
                table.board().balance == prior.balance() && table.visit().balance() == prior.balance(),
            "Navigation changed evidence or moved money");
}

std::array<bool, std::size_t(Page::Exit) + 1> visited{};
void page(const Controller &table, Page expected, Command first, Command second = Command::None) {
    const int count = first == Command::None ? 0 : second == Command::None ? 1 : 2;
    require(table.page() == expected && table.count() == count && table.command(0) == first &&
                table.command(1) == second && table.command(-1) == Command::None &&
                table.command(2) == Command::None,
            "Wrong table options");
    visited[std::size_t(expected)] = true;
}

void choose(Controller &table, int row, Command action) {
    require(table.command(row) == action && table.choose(row), "Cannot select advertised row");
}

void repeat(Controller &table) {
    const auto prior = table.history();
    const auto current = table.page();
    require(table.count() == 1 && !table.choose(1) && table.page() == current,
            "A repeated confirmation made another choice");
    same(table, prior);
}

Visit arrive(const Plan &plan, bool borrow, Reply answer, Result result, Slot slot, Exit leave) {
    return Visit(plan.choose(borrow ? LeaveWithBeto : Van))
        .soundcheck(borrow ? Amp::Jo : Amp::Own)
        .reply(answer)
        .duel(result, slot)
        .finishOpening()
        .leave(leave);
}

void invalid() {
    const Plan source(promotion);
    const Visit arrival(source.choose(LeaveWithBeto));
    rejects([&] { (void)Controller(source, arrival); });
    const auto visit =
        arrive(source, true, Reply::RehearseWithLia, Result::Won, Slot::Saturday, Exit::LoadGear);
    rejects([&] { (void)Controller(source, visit.buy(Item::Connector)); });
    rejects([&] { (void)Controller(Plan(rehearsal), visit); });
    Controller table(source, visit);
    const auto evidence = table.history();
    page(table, Page::Receipt, Command::Bench, Command::Pool);
    require(!table.choose(-1) && !table.choose(2) && !table.focus(), "Invalid row accepted");
    require(table.back(), "Could not exit receipt");
    page(table, Page::Exit, Command::None);
    require(!table.back() && !table.choose(0), "Reentered a closed controller");
    same(table, evidence);
}

void closed(Controller &table, Route route, booking::Cents expected, bool back) {
    page(table, Page::Closed, Command::Done);
    const auto accepted = table.history();
    const auto date = table.visit().date().value();
    require(table.board().selected == route && date.route() == route && !date.departed() && !date.receipt() &&
                date.balance() == expected && table.board().balance == expected &&
                table.focus()->route == route && table.history().events().back().delta == 0,
            "Signing prepaid travel, a commission or the show");
    repeat(table);
    if (back)
        require(table.back(), "Back from closed page failed");
    else
        choose(table, 0, Command::Done);
    page(table, Page::Exit, Command::None);
    same(table, accepted);
}

void shopping() {
    const Plan plan(rehearsal);
    const auto visit =
        arrive(plan, false, Reply::PromiseSaturday, Result::Won, Slot::Sunday, Exit::SkipRadio);
    Controller table(plan, visit);
    const auto initial = table.history();
    require(initial.events().size() == 6 && initial.balance() == 78'900, "Wrong opening evidence");
    choose(table, 0, Command::Bench);
    page(table, Page::Bench, Command::Guitar, Command::Pool);
    choose(table, 0, Command::Guitar);
    page(table, Page::Guitar, Command::Pedal, Command::Connector);
    choose(table, 0, Command::Pedal);
    page(table, Page::Pedal, Command::Back, Command::Buy);
    require(table.focus()->cost == 9'000 && table.focus()->available(), "No pedal quote before purchase");
    choose(table, 0, Command::Back);
    same(table, initial);
    choose(table, 1, Command::Connector);
    page(table, Page::Connector, Command::Back, Command::Buy);
    require(table.focus()->cost == 2'500 && table.focus()->action == Action::Connector,
            "Wrong connector quote");
    require(table.back(), "Back from connector");
    same(table, initial);
    choose(table, 0, Command::Pedal);
    choose(table, 1, Command::Buy);
    page(table, Page::Pedal, Command::Back);
    repeat(table);
    require(table.board().balance == 69'900 && table.visit().hasPedal() &&
                table.focus()->block == Block::Owned && table.history().events().size() == 7,
            "Pedal charge mismatch");
    choose(table, 0, Command::Back);
    choose(table, 1, Command::Connector);
    choose(table, 1, Command::Buy);
    repeat(table);
    require(table.visit().hasConnector() && table.board().balance == 67'400 &&
                table.opening().balance() == 78'900 && !table.opening().hasPedal() &&
                table.history().events().size() == 8,
            "Did not separate receipts and purchases");
    const auto bought = table.history();
    require(table.back() && table.back(), "Return to bench");
    choose(table, 1, Command::Pool);
    require(table.back() && table.page() == Page::Bench && table.back(), "Lost previous page");
    page(table, Page::Receipt, Command::Bench, Command::Pool);
    same(table, bought);
    choose(table, 1, Command::Pool);
    page(table, Page::Pool, Command::Offers, Command::Refusals);
    choose(table, 1, Command::Refusals);
    page(table, Page::Refusals, Command::RefuseDario, Command::RefuseAll);
    choose(table, 0, Command::RefuseDario);
    page(table, Page::RefuseDario, Command::Back, Command::DeclineDario);
    require(table.focus()->action == Action::DeclineDario, "Wrong refusal intent");
    choose(table, 0, Command::Back);
    same(table, bought);
    choose(table, 0, Command::RefuseDario);
    choose(table, 1, Command::DeclineDario);
    page(table, Page::RefusedDario, Command::Offers);
    repeat(table);
    const auto independent = table.history();
    require(!table.board().selected && independent.balance() == 67'400 &&
                !table.board().get(Action::BeloHorizonte).available(),
            "Decline lost funds or signed a date");
    choose(table, 0, Command::Offers);
    page(table, Page::Offers, Command::Divinopolis);
    require(table.back() && table.back(), "Return from refused manager");
    page(table, Page::Pool, Command::Offers, Command::Refusals);
    choose(table, 0, Command::Offers);
    choose(table, 0, Command::Divinopolis);
    page(table, Page::Offer, Command::Review);
    require(table.focus()->minNet == 27'000 && table.focus()->terms.travel == 8'000,
            "Missing festival terms");
    choose(table, 0, Command::Review);
    page(table, Page::Confirm, Command::Back, Command::Sign);
    same(table, independent);
    choose(table, 1, Command::Sign);
    closed(table, Route::Divinopolis, 67'400, false);
}

void noProjection(const Controller &table) {
    try {
        (void)table.simulation();
    } catch (const std::bad_optional_access &) {
        return;
    }
    throw std::runtime_error("Retained a hypothetical audience outside its page");
}

void consult(Controller &table, const Plan &plan) {
    const auto original = table.history();
    const Controller &view = table;
    page(table, Page::Offer, Command::Review, Command::Simulate);
    noProjection(table);
    for (bool button : {true, false}) {
        choose(table, 1, Command::Simulate);
        page(table, Page::Simulation, Command::Back);
        repeat(table);
        require(table.focus()->route == Route::SeteLagoas && view.simulation().projection().payers == 0 &&
                    table.simulation().jump(1) && view.simulation().projection().payers == 32,
                "Expected a fresh, mutable projection of Beto's date");
        require(table.simulation().set(132) && table.simulation().adjust(1) &&
                    view.simulation().projection().vsBH == 50 &&
                    view.simulation().projection().balance == 127'250,
                "Missing ticket comparison");
        auto copy = table;
        require(copy.simulation().set(200) && view.simulation().projection().payers == 133,
                "A copied table shares a mutable projection");
        const auto resumed = Controller::resume(plan, table.history());
        require(resumed.page() == Page::Receipt, "Saved an unconfirmed simulation");
        noProjection(resumed);
        same(resumed, original);
        if (button)
            choose(table, 0, Command::Back);
        else
            require(table.back(), "Cannot leave ticket simulation");
        page(table, Page::Offer, Command::Review, Command::Simulate);
        noProjection(table);
        require(table.focus()->route == Route::SeteLagoas && !table.visit().date() &&
                    table.focus()->available(),
                "Simulation lost, changed or signed the offer");
        same(table, original);
    }
}

void gateAndDebt() {
    const Plan plan(promotion);
    const auto visit = arrive(plan, true, Reply::RehearseWithLia, Result::Won, Slot::Saturday, Exit::Radio);
    Controller table(plan, visit);
    const auto paid = table.history();
    choose(table, 0, Command::Bench);
    choose(table, 0, Command::Guitar);
    for (int i = 0; i < 2; ++i) {
        require(table.choose(i) && table.count() == 1 && table.focus()->block == Block::Favor &&
                    !table.choose(1) && table.back(),
                "Spent while owing Jo");
    }
    require(table.back(), "Return to bench");
    choose(table, 1, Command::Pool);
    choose(table, 0, Command::Offers);
    page(table, Page::Offers, Command::SeteLagoas, Command::BeloHorizonte);
    choose(table, 0, Command::SeteLagoas);
    const auto details = table.focus().value();
    require(details.minNet == -8'000 && details.maxNet == 42'000 && details.breakEven == 32,
            "Hidden ticket risk");
    consult(table, plan);
    choose(table, 0, Command::Review);
    require(table.focus()->route == Route::SeteLagoas && table.focus()->cost == 0 && !table.board().selected,
            "Review auto-signed");
    choose(table, 0, Command::Back);
    require(table.page() == Page::Offer && table.back(), "Did not return to offers");
    choose(table, 1, Command::BeloHorizonte);
    page(table, Page::Offer, Command::Review);
    require(!table.choose(1), "BH received a ticket simulation");
    require(table.focus()->terms.commission == 2'800 && table.focus()->minNet == 25'200,
            "Manager fee hidden");
    choose(table, 0, Command::Review);
    require(table.back() && table.back(), "Cannot cancel BH");
    same(table, paid);
    choose(table, 0, Command::SeteLagoas);
    choose(table, 0, Command::Review);
    choose(table, 1, Command::Sign);
    require(table.visit().owesJo() && table.visit().reputation() == 50, "Contract cleared debt");
    closed(table, Route::SeteLagoas, 102'000, true);
}

void lostReferral() {
    const Plan plan(promotion);
    const auto broken =
        arrive(plan, true, Reply::PromiseSaturday, Result::Won, Slot::Saturday, Exit::LoadGear);
    Controller table(plan, broken);
    choose(table, 1, Command::Pool);
    choose(table, 0, Command::Offers);
    page(table, Page::Offers, Command::BeloHorizonte);
    require(table.board().get(Action::Divinopolis).block == Block::BrokenPromise &&
                table.board().get(Action::SeteLagoas).block == Block::BrokenPromise,
            "Recovered broken referral");
    choose(table, 0, Command::BeloHorizonte);
    choose(table, 0, Command::Review);
    choose(table, 1, Command::Sign);
    require(table.visit().ninaTrustDelta() == -10 && table.visit().liaWantsWrittenDeal(),
            "Signing erased the broken promise");
    closed(table, Route::BeloHorizonte, 102'000, false);

    Controller none(plan, broken);
    choose(none, 1, Command::Pool);
    choose(none, 1, Command::Refusals);
    choose(none, 0, Command::RefuseDario);
    choose(none, 1, Command::DeclineDario);
    page(none, Page::RefusedDario, Command::RefuseAll);
    repeat(none);
    const auto declined = none.history();
    require(none.back(), "Cannot leave refusal");
    page(none, Page::Pool, Command::RefuseAll);
    choose(none, 0, Command::RefuseAll);
    page(none, Page::RefuseAll, Command::Back, Command::DeclineAll);
    require(none.focus()->route == Route::Decline && none.back(), "Cancellation accepted refusal");
    same(none, declined);
    choose(none, 0, Command::RefuseAll);
    choose(none, 1, Command::DeclineAll);
    closed(none, Route::Decline, 102'000, true);
}

void declineDirectly() {
    const Plan plan(promotion);
    const auto loss = arrive(plan, true, Reply::PromiseSaturday, Result::Lost, Slot::Sunday, Exit::LoadGear);
    Controller table(plan, loss);
    choose(table, 0, Command::Bench);
    choose(table, 0, Command::Guitar);
    choose(table, 0, Command::Pedal);
    require(table.focus()->block == Block::Blueprint && !table.choose(1), "Gave pedal on loss");
    require(table.back() && table.back() && table.back(), "Cannot return to the receipt");
    choose(table, 1, Command::Pool);
    choose(table, 1, Command::Refusals);
    choose(table, 1, Command::RefuseAll);
    choose(table, 0, Command::Back);
    require(table.history().events().size() == 6, "Declined on back");
    choose(table, 1, Command::RefuseAll);
    choose(table, 1, Command::DeclineAll);
    require(table.history().events().size() == 7, "Double refusal");
    closed(table, Route::Decline, 88'000, false);
}
} // namespace

int main() {
    try {
        invalid();
        shopping();
        gateAndDebt();
        lostReferral();
        declineDirectly();
        require(std::ranges::all_of(visited, [](bool hit) { return hit; }), "Untested page");
        std::cout << "Betim table OK: 16 pages, 3 dates, 2 refusals, spending, return and repeat input\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
