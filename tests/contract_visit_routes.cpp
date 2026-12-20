#include "../src/game/contract_visit.h"
#include "../src/game/betim_table.h"
#include "../src/game/betim_departure.h"
#include "../src/game/festival_menu.h"
#include "../src/stage/sabara.h"
#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using Contract = tour::contract::Visit;
using tour::setlist::Phase;
using tour::settlement::Outcome;
namespace scene = riffstorm::stage::betim::sabara;
namespace table = tour::table;
namespace road = tour::departure;
using enum Route;
using enum v1::Event;
using enum itinerary::Transport;
using enum festival::Choice;

struct Totals {
    int origins{}, bh{}, failures{}, lia{}, jo{}, gates{}, missingGate{}, deferred{}, paid{}, tapes{};
} totals;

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
    throw std::runtime_error("Accepted a stale result or ineligible concert");
}

template <class Menu, class Button> void press(Menu &menu, Button key) {
    for (int row = 0; row < menu.count(); ++row) {
        if (menu.command(row) != key)
            continue;
        check(menu.choose(row), "Cannot activate visible command");
        return;
    }
    throw std::runtime_error("Route missing from available choices");
}

History travel(table::Controller desk, Route route) {
    using T = table::Command;
    const auto before = desk.history().balance();
    press(desk, T::Pool);
    if (route == Decline) {
        press(desk, T::Refusals);
        press(desk, T::RefuseAll);
        press(desk, T::DeclineAll);
    } else {
        press(desk, T::Offers);
        press(desk, route == Divinopolis  ? T::Divinopolis
                    : route == SeteLagoas ? T::SeteLagoas
                                          : T::BeloHorizonte);
        press(desk, T::Review);
        press(desk, T::Sign);
    }
    check(desk.history().balance() == before && desk.board().selected == route, "Signature paid the show");
    press(desk, T::Done);
    road::Controller trip(desk.history());
    if (route != Decline) {
        press(trip, road::Command::Review);
        press(trip, road::Command::Depart);
        check(trip.page() == road::Page::Arrived, "Band did not travel");
    }
    press(trip, road::Command::Done);
    check(trip.balance() == before - booking::quote(route).travel && !trip.visit().date()->receipt(),
          "Unexpected cash after travel");
    return trip.history();
}

void unpaid(const Contract &run, const History &trip) {
    check(!scene::prepare(run.history(), run.record()).visible() &&
              std::ranges::equal(run.history().events(), trip.events()) &&
              run.history().balance() == trip.balance(),
          "Reached Sabara or changed cash before payment");
}

void firstSong(Contract &run) {
    const auto token = run.start(catalog);
    check(token->index == 0 && token->id == "Asfalto", "Lost the real opener");
    run.report({token, token->id, Outcome::Completed}, catalog);
}

void play(const History &trip, scene::Afternoon expected, std::optional<festival::Record> note = {},
          std::optional<sete::Gate> gate = {}) {
    const auto visit = trip.visit().value();
    const auto route = visit.date()->route().value();
    Contract quit(trip, note, gate);
    if (route == BeloHorizonte)
        firstSong(quit);
    const auto stale = quit.start(catalog);
    check(quit.exit() && quit.set().phase() == Phase::Exited && !quit.hasSettlement(),
          "Paid an abandoned show");
    reject([&] { quit.report({stale, stale->id, Outcome::Completed}, catalog); });
    unpaid(quit, trip);
    ++totals.deferred;

    Contract run(trip, note, gate);
    firstSong(run);
    unpaid(run, trip);
    if (route == BeloHorizonte) {
        ++totals.bh;
        check(!run.hasSettlement() && run.set().played() == 1, "First song completed a two-song date");
        const auto second = run.start(catalog);
        check(second->index == 1 && second->id == "Betim", "Wrong second song in BH");
        run.report({second, second->id, Outcome::Failed}, catalog);
        check(!run.current() && !run.hasSettlement() && run.set().phase() == Phase::Ready &&
                  run.set().played() == 1,
              "Second song failure reset the opening or granted a payment");
        unpaid(run, trip);
        const auto retry = run.start(catalog);
        check(second != retry && retry->index == 1 && retry->id == second->id, "Wrong retry after a failure");
        reject([&] { run.report({second, second->id, Outcome::Completed}, catalog); });
        run.report({retry, retry->id, Outcome::Completed}, catalog);
        ++totals.failures;
    }

    check(run.hasSettlement() && run.set().phase() == Phase::Complete &&
              run.settlement().page() == tour::settlement::Page::Review,
          "Did not stop for payment review");
    unpaid(run, trip);
    const auto payout = gate ? gate->tally().payout : route == Divinopolis ? 35'000 : 25'200;
    check(run.settlement().choose(1) && !run.settlement().choose(1) && run.settlement().choose(0),
          "Cannot pay once and leave the receipt");
    check(run.history().balance() == trip.balance() + payout &&
              run.history().events().size() == trip.events().size() + 1 &&
              run.history().events().back().command.id == Id::Settlement,
          "Unexpected second fare or fee");
    const auto greeting = scene::prepare(run.history(), run.record());
    check(greeting.visible() && !greeting.tapePending() && greeting.origin == route &&
              greeting.previous == run.history().visit()->date()->receipt() && !greeting.rejectedMemory &&
              greeting.afternoon == expected && greeting.entrance && greeting.road &&
              bool(greeting.favor) == visit.owesJo() &&
              bool(greeting.promise) == visit.liaWantsWrittenDeal() &&
              bool(greeting.rehearsal) == (route == Divinopolis),
          "Sabara lost the branch, promise, debt or festival memory");
    if (gate) {
        check(greeting.previous->payers == gate->tally().payers &&
                  greeting.previous->result() == gate->tally().result && greeting.terms,
              "Wrong ticket story");
        ++totals.gates;
    }
    if (expected == scene::Afternoon::ExtraLia && visit.owesJo()) {
        const auto later = run.history().record({Id::Reunion});
        const auto paidBack = scene::prepare(later, run.record());
        check(paidBack.afternoon == expected && !paidBack.rejectedMemory && !later.visit()->owesJo() &&
                  later.balance() == run.history().balance(),
              "Later help displaced Lia or changed cash");
    }
    ++totals.paid;
}

void afternoon(const History &trip, festival::Choice option) {
    tour::festival::Menu menu{festival::Session(trip)};
    const int row = option == ExtraLia && trip.visit()->owesJo() ? 1 : 0;
    check(menu.choose(row) && menu.review() == option && menu.choose(1) && menu.choose(0) && menu.finished(),
          "Could not select the afternoon");
    const auto &recorded = menu.session();
    if (option == ExtraLia) {
        ++totals.lia;
        play(recorded.history(), scene::Afternoon::ExtraLia, recorded.record());
    } else {
        ++totals.jo;
        play(recorded.history(), scene::Afternoon::HelpedJo, recorded.record());
    }
}

void options(const table::Controller &desk) {
    ++totals.origins;
    const auto home = travel(desk, Decline);
    reject([&] { (void)Contract(home); });
    const auto tape = scene::prepare(home);
    check(tape.visible() && tape.tapePending() && !tape.previous && !home.visit()->date()->departed(),
          "Returning to Contagem became an opening");
    ++totals.tapes;
    play(travel(desk, BeloHorizonte), scene::Afternoon::NotApplicable);
    if (desk.board().get(workshop::Action::Divinopolis).available()) {
        const auto there = travel(desk, Divinopolis);
        reject([&] { (void)Contract(there); });
        afternoon(there, ExtraLia);
        if (there.visit()->owesJo())
            afternoon(there, HelpJo);
    }
    if (desk.board().get(workshop::Action::SeteLagoas).available()) {
        const auto there = travel(desk, SeteLagoas);
        reject([&] { (void)Contract(there); });
        ++totals.missingGate;
        // Explicit synthetic gate snapshots, never predicted by the game.
        for (int n : {0, 32, 133}) {
            sete::Gate checked;
            for (int i = 0; i < n; ++i)
                checked = checked.record(
                    {i + 1, i % 2 ? sete::Source::Door : sete::Source::Advance, sete::Kind::Paid});
            play(there, scene::Afternoon::NotApplicable, {}, checked);
        }
    }
}

void run() {
    constexpr std::array<itinerary::Record, 4> data{
        {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    const itinerary::Plan plan(data);
    for (auto ride : {Van, LeaveWithBeto}) {
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (ride == Van && amp == Amp::Jo)
                continue;
            const auto setup = Visit(plan.choose(ride)).soundcheck(amp);
            for (auto answer : {Reply::PromiseSaturday, Reply::RehearseWithLia}) {
                for (int branch = 0; branch < 3; ++branch) {
                    const auto show = setup.reply(answer)
                                          .duel(branch == 0 ? Result::Lost : Result::Won,
                                                branch == 2 ? Slot::Saturday : Slot::Sunday)
                                          .finishOpening();
                    for (auto exit : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio})
                        options(table::Controller(plan, show.leave(exit)));
                }
            }
        }
    }
    check(totals.origins == 36 && totals.tapes == 36 && totals.bh == 36 && totals.failures == 36 &&
              totals.lia == 12 && totals.jo == 2 && totals.gates == 18 && totals.missingGate == 6 &&
              totals.paid == 68 && totals.deferred == 68,
          "Incomplete visit coverage");
}
} // namespace

int main() {
    try {
        run();
        std::cout << "Visit routes OK: 36 origins, 68 paid, 68 exits, 36 BH retries, 14 afternoons, 18 "
                     "gates, 36 tapes\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
