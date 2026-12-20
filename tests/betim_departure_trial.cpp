#include "../src/game/betim_departure.h"
#include "../src/game/betim_table.h"
#include "betim_trial_fixture.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using betim_fixture::bytes;
using betim_fixture::check;
using betim_fixture::follow;
using betim_fixture::rejects;
using betim_fixture::TrialFiles;
using events::History;
using events::Id;
namespace desk = tour::table;
namespace road = tour::departure;

void same(const History &actual, const History &expected) {
    check(actual.balance() == expected.balance() && actual.visit()->date() == expected.visit()->date() &&
              actual.visit()->owesJo() == expected.visit()->owesJo() &&
              std::ranges::equal(actual.events(), expected.events()),
          "Recovery or stale command changed the accepted ledger");
}

History bookingAtTable(const TrialFiles &files) {
    const auto plan = legacy::read(files.input());
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(Amp::Jo)
                             .reply(Reply::RehearseWithLia)
                             .duel(Result::Won, Slot::Saturday)
                             .finishOpening()
                             .leave(Exit::Radio);
    desk::Controller table(plan, opening);
    check(files.open().initialize().balance() == 66'000, "Wrong chapter-one subtotal");
    const auto openingRows = table.history().events().size();
    files.open().append(0, table.history().events());
    table = desk::Controller::resume(plan, files.open().load());
    using enum desk::Command;
    follow(table, {Pool, Offers, SeteLagoas, Review});
    same(files.open().load(), table.history());
    follow(table, {Sign});
    check(table.history().events().size() == openingRows + 1 &&
              table.history().events().back().command.id == Id::Contract &&
              table.history().events().back().delta == 0,
          "Signed date charged or paid before leaving");
    files.open().append(trial::Revision(openingRows), table.history().events().last(1));
    const auto restored = desk::Controller::resume(plan, files.open().load());
    check(restored.page() == desk::Page::Closed && restored.board().selected == booking::Route::SeteLagoas &&
              restored.history().balance() == 102'000 && restored.visit().owesJo(),
          "Lost the Sete Lagoas agreement");
    same(restored.history(), table.history());
    return restored.history();
}

History trip(const TrialFiles &files, const History &contract) {
    using enum road::Command;
    const auto prior = bytes(files.target());
    const auto revision = trial::Revision(contract.events().size());
    road::Controller first(contract);
    follow(first, {Review, Back, Review});
    check(first.balance() == 102'000 && first.afterTravel() == 94'000, "Preview collected the actual fare");
    same(first.history(), files.open().load());
    follow(first, {Depart});
    const auto command = first.history().events().last(1);
    check(command.front().command == events::Command{Id::Depart} && command.front().delta == -8'000,
          "Expected a single shared van fare");
    rejects<trial::Interrupted>([&] { files.open().append(revision, command, trial::Stop::BeforeCommit); });
    road::Controller retry(files.open().load());
    check(retry.page() == road::Page::Preview && bytes(files.target()) == prior,
          "Interrupted departure advanced the band");
    same(retry.history(), contract);
    follow(retry, {Review, Depart});
    same(retry.history(), first.history());

    // The operation committed but its acknowledgement was lost.
    (void)files.open().append(revision, retry.history().events().last(1));
    road::Controller arrived(files.open().load());
    check(arrived.page() == road::Page::Arrived && arrived.balance() == 94'000 &&
              arrived.afterTravel() == 94'000 && !arrived.visit().date()->receipt() && !arrived.choose(1),
          "Reopened a second trip or received an advance");
    same(arrived.history(), first.history());
    const auto committed = bytes(files.target());
    same(files.open().append(revision, command), arrived.history());
    check(bytes(files.target()) == committed, "Retry rewrote the fare");
    return arrived.history();
}

void settleForTest(const TrialFiles &files, const History &arrived) {
    // Settlement belongs only to the test. The departure screen cannot
    // register tickets or infer a crowd from a signed offer.
    const auto revision = trial::Revision(arrived.events().size());
    const auto wrong = files.open().load().record({Id::Settlement, 132});
    const auto correct = files.open().load().record({Id::Settlement, 133});
    const auto sales = correct.events().last(1);
    const auto before = bytes(files.target());
    rejects<trial::Interrupted>([&] { files.open().append(revision, sales, trial::Stop::BeforeCommit); });
    same(files.open().load(), arrived);
    check(bytes(files.target()) == before, "Rollback lost the van or kept the payout");
    files.open().append(revision, sales);

    const auto accepted = files.open().load();
    same(accepted, correct);
    const auto receipt = accepted.visit()->date()->receipt().value();
    check(receipt.payers == 133 && receipt.travel == 8'000 && receipt.gross == 33'250 &&
              receipt.commission == 0 && receipt.result() == 25'250 && receipt.balance == 127'250 &&
              accepted.balance() == 127'250 && accepted.visit()->owesJo(),
          "Incorrect cent settlement, travel charge or favor");
    const auto rows = accepted.events();
    check(std::ranges::count_if(rows, [](const auto &row) { return row.delta < 0; }) == 1 &&
              std::ranges::count_if(rows, [](const auto &row) { return row.command.id == Id::Settlement; }) ==
                  1 &&
              rows.back().delta == 33'250,
          "Expected exactly one fare and one payout");

    const auto committed = bytes(files.target());
    rejects<trial::Conflict>([&] { files.open().append(revision, wrong.events().last(1)); });
    rejects<std::invalid_argument>([&] { (void)files.open().load().record({Id::Settlement, 132}); });
    same(files.open().append(revision, sales), accepted);
    same(files.open().append(revision - 1, arrived.events().last(1)), accepted);
    same(files.open().load(), accepted);
    check(bytes(files.target()) == committed, "Conflicting gate count or late replay rewrote the winner");
    rejects<std::invalid_argument>([&] { (void)road::Controller(accepted); });
    files.verify();
}
} // namespace

int main() {
    try {
        TrialFiles files;
        files.prepare(false);
        const auto contract = bookingAtTable(files);
        const auto arrived = trip(files, contract);
        settleForTest(files, arrived);
        files.cleanup();
        check(!std::filesystem::exists(files.root), "Departure fixture leak");
        std::cout << "Departure ledger OK: 2 rollbacks, 1 fare, 133 paid, 132 rejected, 127250 cents\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
