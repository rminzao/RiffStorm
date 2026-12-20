#include "../src/game/sabara_cable.h"
#include "../src/game/betim_table.h"
#include "../src/game/betim_departure.h"
#include "../src/game/festival_menu.h"
#include "../src/game/contract_visit.h"
#include "../src/game/garage_take.h"
#include <array>
#include <iostream>
#include <initializer_list>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using tour::sabara::cable::Menu;
using tour::sabara::cable::Page;
using Key = tour::table::Command;
using Note = std::optional<festival::Record>;
using enum v1::Event;
using enum itinerary::Transport;
using enum Route;
namespace story = riffstorm::stage::betim::sabara;
const std::array<std::string, 2> catalog{"Asfalto", "Betim"};
struct {
    int origins{}, garages{}, gates{}, shows{}, managerRefusals{}, favors{}, pedalOnly{}, offered{}, checks{};
} n;

void check(bool ok, const char *message) {
    ++n.checks;
    if (!ok)
        throw std::runtime_error(message);
}

void preserved(const Menu &menu, const History &before, const Note &memory) {
    const auto original = before.visit().value(), band = menu.history().visit().value();
    const auto profile = original.journey(), current = band.journey();
    check(profile.chapter() == current.chapter() && profile.transport() == current.transport() &&
              std::ranges::equal(profile.milestones(), current.milestones(), std::ranges::equal_to{},
                                 &itinerary::Milestone::record, &itinerary::Milestone::record),
          "Cable gesture changed the chapter or ride");
    check(menu.history().balance() == before.balance() && band.date() == original.date() &&
              std::ranges::equal(menu.history().events(), before.events()) &&
              band.ninaTrustDelta() == original.ninaTrustDelta() &&
              band.reputation() == original.reputation() && menu.record().has_value() == memory.has_value() &&
              story::prepare(menu.history(), menu.record()) == story::prepare(before, memory),
          "Cable gesture changed the balance, receipt or visit");
}

void closed(const History &history, const Note &memory = {}) {
    Menu menu(history, memory);
    check(menu.finished() && !menu.choose(0) && !menu.confirmReturn(true) && !menu.returned(),
          "A non-eligible visit received a cable");
    preserved(menu, history, memory);
}

void backstage(const History &paid, const Note &memory) {
    tour::sabara::Menu jo(paid, memory);
    const auto band = paid.visit().value();
    if (band.owesJo()) {
        ++n.favors;
        auto later = jo;
        check(!band.hasConnector() && later.choose(1) && later.finished(), "Favor must remain optional");
        preserved(Menu(later), paid, memory);
        closed(later.history(), memory);
        check(jo.choose(0) && jo.choose(1) && jo.choose(0) && jo.finished() &&
                  !jo.history().visit()->owesJo() && jo.history().balance() == paid.balance(),
              "Help did not finish before the next conversation");
        closed(jo.history(), memory); // Unlocked later, never bought the repair.
        return;
    }
    check(jo.finished(), "No obligation should block the summary");
    if (!band.hasConnector()) {
        n.pedalOnly += band.hasPedal();
        closed(paid, memory);
        return;
    }

    ++n.offered;
    const Menu request(jo);
    check(request.page() == Page::Offer && request.prompt() == story::prepare(paid, memory).cable,
          "The repaired cable never reached the other band");
    // The host keeps the same menu across frames. Back is not an inspection.
    using Answer = tour::sabara::cable::Choice;
    const auto route = [&](std::initializer_list<int> steps, std::optional<Answer> answer = {},
                           bool returned = false) {
        auto menu = request;
        for (int row : steps) {
            check(row < 0 ? menu.back() : menu.choose(row), "Unreachable cable action");
            preserved(menu, paid, memory);
        }
        check(menu.finished() && menu.returned() == returned && menu.choice() == answer && !menu.choose(0) &&
                  !menu.confirmReturn(true),
              "Closing the conversation identified a cable");
    };
    route({-1});
    route({0, 0, -1});
    route({1, 1, 0}, Answer::Keep);
    route({0, 1, -1}, Answer::Lend);
    route({0, 1, 0, 0}, Answer::Lend, true);
}

void play(const History &arrival, const Note &memory = {}) {
    tour::contract::Visit run(arrival, memory);
    for (const auto &track : run.set().set().tracks) {
        const auto token = run.start(catalog);
        run.report({token, track.id, tour::settlement::Outcome::Completed}, catalog);
        closed(run.history(), memory);
    }
    const auto receipt = run.settlement().receipt();
    check(run.settlement().choose(1) && !run.settlement().choose(1) &&
              run.history().balance() == arrival.balance() + receipt.payout() &&
              run.history().visit()->date()->receipt() == receipt,
          "Show payment was not unique");
    ++n.shows;
    backstage(run.history(), run.record());
}

void press(tour::table::Controller &table, Key button) {
    for (int i = 0; i < table.count(); ++i)
        if (table.command(i) == button && table.choose(i))
            return;
    throw std::runtime_error("Missing workshop action");
}

void depart(tour::table::Controller table, Route route) {
    press(table, Key::Pool);
    if (route == Decline) {
        for (auto button : {Key::Refusals, Key::RefuseAll, Key::DeclineAll})
            press(table, button);
    } else {
        if (route != BeloHorizonte) {
            for (auto button : {Key::Refusals, Key::RefuseDario, Key::DeclineDario})
                press(table, button);
            ++n.managerRefusals;
            closed(table.history());
        }
        press(table, Key::Offers);
        press(table, route == Divinopolis  ? Key::Divinopolis
                     : route == SeteLagoas ? Key::SeteLagoas
                                           : Key::BeloHorizonte);
        press(table, Key::Review);
        press(table, Key::Sign);
    }
    tour::departure::Controller road(table.history());
    closed(road.history());
    if (route == Decline) {
        ++n.garages;
        tour::garage::Controller room(road.history());
        const auto take = room.start(tour::setlist::Cut::LongFullSolo, catalog);
        room.cancel(take);
        closed(room.history());
        return;
    }
    check(road.choose(0) && road.back(), "Could not back out of the travel review");
    closed(road.history());
    check(road.choose(0) && road.choose(1), "Could not reach the contracted date");
    closed(road.history());
    if (route == SeteLagoas) {
        ++n.gates; // The playable preview stops at the gate, without synthetic sales.
    } else if (route == BeloHorizonte) {
        play(road.history());
    } else {
        tour::festival::Menu afternoon{festival::Session(road.history())};
        for (int i = 0; i < afternoon.count(); ++i) {
            auto menu = afternoon;
            check(menu.choose(i) && menu.back(), "Cannot cancel the soundcheck");
            closed(menu.session().history());
            check(menu.choose(i) && menu.choose(1), "Cannot confirm the afternoon");
            play(menu.session().history(), menu.session().record());
        }
    }
}

void visitWorkshop(const itinerary::Plan &plan, const Visit &band) {
    ++n.origins;
    tour::table::Controller start(plan, band);
    for (bool pedal : {false, true})
        for (bool repair : {false, true}) {
            if ((pedal && !start.board().get(workshop::Action::Pedal).available()) ||
                (repair && !start.board().get(workshop::Action::Connector).available()))
                continue;
            auto table = start;
            press(table, Key::Bench);
            press(table, Key::Guitar);
            for (auto item : {Key::Pedal, Key::Connector}) {
                if (!(item == Key::Pedal ? pedal : repair))
                    continue;
                press(table, item);
                press(table, Key::Buy);
                press(table, Key::Back);
            }
            check(table.back() && table.visit().hasConnector() == repair && table.visit().hasPedal() == pedal,
                  "Purchase did not reach the workshop");
            for (auto route : {Decline, BeloHorizonte, Divinopolis, SeteLagoas})
                if (table.visit().canChoose(route))
                    depart(table, route);
        }
}

void paths(const itinerary::Plan &profile) {
    for (auto ride : {Van, LeaveWithBeto})
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (ride == Van && amp == Amp::Jo)
                continue;
            const auto checkIn = Visit(profile.choose(ride)).soundcheck(amp);
            for (auto reply : {Reply::RehearseWithLia, Reply::PromiseSaturday})
                for (auto outcome : {Result::Lost, Result::Won})
                    for (auto slot : {Slot::Sunday, Slot::Saturday}) {
                        if (outcome == Result::Lost && slot == Slot::Saturday)
                            continue;
                        const auto opening = checkIn.reply(reply).duel(outcome, slot).finishOpening();
                        visitWorkshop(profile, opening.leave(Exit::Radio));
                        visitWorkshop(profile,
                                      opening.leave(amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio));
                    }
        }
}
} // namespace

int main() try {
    const std::array<itinerary::Record, 3> first{
        {{Decision, int(Choice::Promote)}, {Garage, 82}, {Club, 90}}};
    const std::array<itinerary::Record, 4> second{
        {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, upgradeCost}, {Club, 75}}};
    paths(itinerary::Plan(first));
    paths(itinerary::Plan(second));
    check(n.origins == 72 && n.garages && n.gates && n.managerRefusals && n.favors && n.pedalOnly &&
              n.offered,
          "Missing career paths");
    std::cout << "Sabara: " << n.origins << " openings, " << n.managerRefusals << " manager refusals, "
              << n.garages << " tape routes, " << n.gates << " gate stops, " << n.shows << " receipts, "
              << n.favors << " debts, " << n.pedalOnly << " pedal alone, " << n.offered << " cable offers, "
              << n.checks << " checks\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
