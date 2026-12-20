#include "../src/game/betim_table.h"
#include "betim_trial_fixture.h"
#include <algorithm>
#include <iostream>

namespace {
namespace fs = std::filesystem;
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using itinerary::Plan;
using tour::table::Command;
using tour::table::Controller;
using tour::table::Page;
using enum itinerary::Transport;

using betim_fixture::bytes;
using betim_fixture::check;
using betim_fixture::follow;
using betim_fixture::rejects;
using betim_fixture::TrialFiles;
using betim_fixture::visible;

void same(const History &left, const History &right) {
    check(left.balance() == right.balance() && std::ranges::equal(left.events(), right.events()),
          "Recovered ledger differs");
    const auto a = left.visit().value();
    const auto b = right.visit().value();
    check(a.hasConnector() == b.hasConnector() && a.hasPedal() == b.hasPedal() && a.date() == b.date() &&
              a.owesJo() == b.owesJo() && a.reputation() == b.reputation() &&
              a.ninaTrustDelta() == b.ninaTrustDelta() &&
              a.canChoose(Route::BeloHorizonte) == b.canChoose(Route::BeloHorizonte),
          "Restoration changed the band");
    if (const auto date = a.date())
        check(!date->departed() && !date->receipt(), "Table travelled or paid a show");
}

// Use public commands for a new decision. A restored decision must need no input.
void decide(Controller &table, Command action) {
    const auto before = table.history().events().size();
    for (int depth = 0; table.page() != Page::Receipt; ++depth)
        check(depth < 10 && table.back(), "Could not return to the receipt");
    using enum Command;
    switch (action) {
    case Pedal:
    case Connector:
        follow(table, {Bench, Guitar, action, Buy});
        break;
    case DeclineDario:
        follow(table, {Pool, Refusals, RefuseDario, DeclineDario});
        break;
    case DeclineAll:
        follow(table, {Pool});
        if (!visible(table, RefuseAll))
            follow(table, {Refusals});
        follow(table, {RefuseAll, DeclineAll});
        break;
    case Divinopolis:
    case SeteLagoas:
    case BeloHorizonte:
        follow(table, {Pool, Offers, action, Review, Sign});
        break;
    default:
        throw std::runtime_error("Not a table decision");
    }
    check(table.history().events().size() == before + 1, "Navigation appended more than one decision");
}

Controller restore(const TrialFiles &files, const History &expected) {
    files.verify();
    const auto before = bytes(files.target());
    const auto saved = files.open().load();
    same(saved, expected);
    const auto plan = legacy::read(files.input());
    const auto table = Controller::resume(plan, saved);
    same(table.history(), saved);
    const auto receipt = recap::evidence(plan, table.opening());
    check(std::ranges::equal(receipt.events(), saved.events().first(6)), "Restored the wrong opening");
    check(table.opening().balance() == receipt.balance() && table.board().balance == saved.balance() &&
              bytes(files.target()) == before,
          "Restoring the UI wrote to the trial");
    if (const auto date = saved.visit()->date())
        check(table.page() == Page::Closed && table.focus() && table.focus()->route == date->route() &&
                  !table.focus()->available() && table.command(0) == Command::Done,
              "Lost the selected contract or reopened it for confirmation");
    else
        check(table.page() == Page::Receipt && !table.focus() && !table.board().selected,
              "Resumed a transient menu or an unconfirmed date");
    return table;
}

struct Decision {
    Command key;
    booking::Cents expected;
};

int writes = 0;
void scenario(const Visit &opening, const Plan &plan, TrialFiles &files,
              std::initializer_list<Decision> choices, Route finalRoute) {
    Controller table(plan, opening);
    const auto initial = files.open().initialize();
    check(initial.events().empty() && initial.balance() == files.report.cashCents, "Re-deposited v1 balance");
    for (std::size_t size = 0; size < 6; ++size) {
        const auto prefix = initial.resume(table.history().events().first(size));
        rejects<std::invalid_argument>([&] { (void)Controller::resume(plan, prefix); });
    }
    files.open().append(0, table.history().events());
    table = restore(files, table.history());
    const auto paidOpening = table.history();
    for (const auto &choice : choices) {
        const auto prior = table.history();
        const auto revision = std::int64_t(prior.events().size());
        Controller staged = table;
        decide(staged, choice.key);
        const auto expected = staged.history();
        const auto suffix = expected.events().last(1);
        check(expected.balance() == choice.expected, "Unexpected purchase or date price");

        const auto oldFile = bytes(files.target());
        rejects<trial::Interrupted>(
            [&] { files.open().append(revision, suffix, trial::Stop::BeforeCommit); });
        table = restore(files, prior);
        check(bytes(files.target()) == oldFile, "Interrupted purchase changed stored history");
        decide(table, choice.key);
        same(table.history(), expected);

        // Drop the successful response and reconstruct again from a fresh connection.
        (void)files.open().append(revision, suffix);
        table = restore(files, expected);
        const auto committed = bytes(files.target());
        same(files.open().append(revision, suffix), expected);
        same(files.open().append(0, paidOpening.events()), expected);
        if (choice.key == Command::Pedal || choice.key == Command::Divinopolis ||
            choice.key == Command::BeloHorizonte || choice.key == Command::SeteLagoas) {
            // Build a competing action from the old revision rather than changing the winner.
            auto stale = Controller::resume(plan, prior);
            decide(stale, choice.key == Command::Pedal ? Command::Connector : Command::DeclineAll);
            rejects<trial::Conflict>(
                [&] { files.open().append(revision, stale.history().events().last(1)); });
        }
        check(bytes(files.target()) == committed, "Retry or stale choice changed the winner");
        table = restore(files, expected);
        ++writes;
    }
    check(table.page() == Page::Closed && table.board().selected == finalRoute && !table.choose(1),
          "Restored a signed date as a pending confirmation");
    const auto signedHistory = table.history();
    if (finalRoute == Route::Decline) {
        const auto reunion = signedHistory.record({Id::Reunion});
        const auto rematch = signedHistory.record({Id::Rematch, 3, 4, int(Result::Won)});
        rejects<std::invalid_argument>([&] { (void)Controller::resume(plan, reunion); });
        rejects<std::invalid_argument>([&] { (void)Controller::resume(plan, rematch); });
    } else {
        const auto traveled = signedHistory.record({Id::Depart});
        const auto paid = traveled.record(
            {Id::Settlement, finalRoute == Route::SeteLagoas ? std::optional<int>(133) : std::nullopt});
        rejects<std::invalid_argument>([&] { (void)Controller::resume(plan, traveled); });
        rejects<std::invalid_argument>([&] { (void)Controller::resume(plan, paid); });
    }
    if (finalRoute == Route::SeteLagoas) {
        using enum v1::Event;
        constexpr std::array<itinerary::Record, 3> similar{
            {{Decision, int(Choice::Rehearse)}, {Garage, 81}, {Club, 80}}};
        const Plan other(similar);
        check(other.balance() == plan.balance() && other.chapter() != plan.chapter(), "Need equal cash");
        rejects<std::invalid_argument>([&] { (void)Controller::resume(other, signedHistory); });
        rejects<std::invalid_argument>([&] { (void)Controller::resume(other, paidOpening); });
        rejects<std::invalid_argument>([&] { (void)Controller::resume(plan.choose(Van), paidOpening); });
    }
    follow(table, {Command::Done});
    check(table.page() == Page::Exit, "Restored table cannot exit");
    same(files.open().load(), signedHistory);
    files.verify();
}

void run() {
    using enum Command;
    {
        TrialFiles files;
        files.prepare(true);
        const auto plan = legacy::read(files.input());
        const auto opening = Visit(plan.choose(Van))
                                 .soundcheck(Amp::Own)
                                 .reply(Reply::PromiseSaturday)
                                 .duel(Result::Won, Slot::Sunday)
                                 .finishOpening()
                                 .leave(Exit::SkipRadio);
        scenario(opening, plan, files,
                 {{Pedal, 69'900}, {Connector, 67'400}, {DeclineDario, 67'400}, {Divinopolis, 67'400}},
                 Route::Divinopolis);
        files.cleanup();
        check(!fs::exists(files.root), "Divinopolis fixture leak");
    }
    for (const auto route : {Route::SeteLagoas, Route::BeloHorizonte, Route::Decline}) {
        TrialFiles files;
        files.prepare(false);
        const auto plan = legacy::read(files.input());
        const auto stage =
            Visit(plan.choose(LeaveWithBeto)).soundcheck(Amp::Jo).reply(Reply::RehearseWithLia);
        const auto win = stage.duel(Result::Won, Slot::Saturday).finishOpening();
        if (route == Route::SeteLagoas)
            scenario(win.leave(Exit::Radio), plan, files, {{DeclineDario, 102'000}, {SeteLagoas, 102'000}},
                     route);
        else if (route == Route::BeloHorizonte)
            scenario(win.leave(Exit::LoadGear), plan, files, {{Connector, 99'500}, {BeloHorizonte, 99'500}},
                     route);
        else
            scenario(stage.duel(Result::Lost, Slot::Sunday).finishOpening().leave(Exit::Radio), plan, files,
                     {{DeclineDario, 88'000}, {DeclineAll, 88'000}}, route);
        files.cleanup();
        check(!fs::exists(files.root), "Trial fixture leak");
    }
    check(writes == 10, "Incomplete route coverage");
}
} // namespace

int main() {
    try {
        run();
        std::cout << "Table/ledger OK: 4 routes, 10 decisions, 10 rollbacks, 4 stale conflicts\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
