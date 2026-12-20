#include "../src/game/contract_settlement.h"
#include "../src/career/betim_recap.h"
#include "betim_trial_fixture.h"
#include <algorithm>
#include <barrier>
#include <iostream>
#include <thread>

namespace {
using namespace career;
using namespace career::betim;
using betim_fixture::bytes;
using betim_fixture::check;
using betim_fixture::rejects;
using betim_fixture::TrialFiles;
using booking::Route;
using events::History;
using events::Id;
using tour::settlement::Controller;
using tour::settlement::Outcome;
using tour::settlement::Page;
using tour::settlement::Proof;

void same(const History &actual, const History &expected) {
    check(std::ranges::equal(actual.events(), expected.events()) && actual.balance() == expected.balance() &&
              actual.visit()->date() == expected.visit()->date() &&
              actual.visit()->owesJo() == expected.visit()->owesJo() &&
              actual.visit()->ninaTrustDelta() == expected.visit()->ninaTrustDelta(),
          "The database returned a different story or receipt");
}

History arrive(TrialFiles &files, Route route) {
    files.prepare(false);
    const auto plan = legacy::read(files.input());
    const bool sunday = route == Route::Divinopolis;
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(Amp::Jo)
                             .reply(sunday ? Reply::PromiseSaturday : Reply::RehearseWithLia)
                             .duel(Result::Won, sunday ? Slot::Sunday : Slot::Saturday)
                             .finishOpening()
                             .leave(Exit::Radio);
    const auto expected =
        recap::evidence(plan, opening).record({Id::Contract, int(route)}).record({Id::Depart});
    const auto original = files.open().initialize();
    check(original.events().empty(), "Fixture did not start empty");
    same(files.open().append(0, expected.events()), expected);
    return files.open().load();
}

// This fixture deliberately never calls Controller::choose. Two completed-
// show proofs may disagree. Only a successful Ledger::append can decide.
History propose(const Controller &review) {
    check(review.page() == Page::Review && !review.visit().date()->receipt(), "Local payment escaped review");
    const auto estimate = review.receipt();
    auto candidate = review.history().record({Id::Settlement, estimate.payers});
    check(candidate.visit()->date()->receipt() == estimate, "Proposed event differs from the quote");
    return candidate;
}

void rollback(const TrialFiles &files, const History &before, const History &staged) {
    const auto image = bytes(files.target());
    const auto offset = before.events().size();
    rejects<trial::Interrupted>([&] {
        files.open().append(trial::Revision(offset), staged.events().subspan(offset),
                            trial::Stop::BeforeCommit);
    });
    same(files.open().load(), before);
    check(bytes(files.target()) == image, "Rollback changed the revision or left a partial payment");
}

sete::Gate tickets(int count, int first = 1) {
    sete::Gate gate;
    for (int i = 0; i < count; ++i)
        gate = gate.record({first + i, i % 2 ? sete::Source::Advance : sete::Source::Door, sete::Kind::Paid});
    return gate.record({first + 500, sete::Source::Door, sete::Kind::Courtesy});
}

int contest(const TrialFiles &files, const History &trip, const History &left, const History &right) {
    const auto one = files.open();
    const auto two = files.open();
    same(one.load(), trip);
    same(two.load(), trip);
    const auto revision = trial::Revision(trip.events().size());
    std::barrier<> together(2);
    auto writer = [&](const trial::Ledger &db, const History &staged) {
        together.arrive_and_wait();
        try {
            same(db.append(revision, staged.events().last(1)), staged);
            return 1;
        } catch (const trial::Conflict &) {
            return 0;
        }
    };
    int first = -1;
    std::exception_ptr error;
    std::jthread worker([&] {
        try {
            first = writer(one, left);
        } catch (...) {
            error = std::current_exception();
        }
    });
    const int second = writer(two, right);
    worker.join();
    if (error)
        std::rethrow_exception(error);
    check(first + second == 1, "Two independent proofs did not yield exactly one winner");
    same(one.load(), first ? left : right);
    same(two.load(), first ? left : right);
    return first ? 132 : 133;
}

int seteLagoas() {
    TrialFiles files;
    const auto trip = arrive(files, Route::SeteLagoas);
    const Proof leftProof(trip, Outcome::Completed);
    const Proof rightProof(trip, Outcome::Completed);
    const Controller review132(trip, leftProof, tickets(132));
    const Controller review133(trip, rightProof, tickets(133));
    const auto left = propose(review132);
    const auto right = propose(review133);
    rollback(files, trip, right);
    const int n = contest(files, trip, left, right);
    const auto &winner = n == 132 ? left : right;
    const auto &loser = n == 132 ? right : left;
    const auto actual = files.open().load();
    same(actual, winner);
    check(actual.events().size() == trip.events().size() + 1 && actual.balance() == 94'000 + n * 250 &&
              actual.visit()->date()->receipt()->payers == n && actual.visit()->owesJo(),
          "The gate paid twice, lost cents or cleared an unrelated debt");

    const auto committed = bytes(files.target());
    const auto revision = trial::Revision(trip.events().size());
    same(files.open().append(revision, winner.events().last(1)), winner);
    rejects<trial::Conflict>([&] { files.open().append(revision, loser.events().last(1)); });

    // Limitation: the persistent event has only the number of payers.
    // Swapping all stub IDs (including guests) creates the exact same event.
    // This acknowledgement certifies the aggregate, not the ticket list.
    const auto replaced = tickets(n, 10'000);
    const auto original = tickets(n);
    check(!std::ranges::equal(replaced.stubs(), original.stubs()), "Missing changed-ticket fixture");
    const auto equivalent = propose(Controller(trip, n == 132 ? leftProof : rightProof, replaced));
    same(equivalent, winner);
    same(files.open().append(revision, equivalent.events().last(1)), winner);
    check(bytes(files.target()) == committed, "A replay or losing proof changed the committed bytes");
    check(review132.page() == Page::Review && review133.page() == Page::Review,
          "Local proof became the authority for the persistent trial");
    files.verify();
    files.cleanup();
    check(!std::filesystem::exists(files.root), "Leaked a trial file in Sete Lagoas");
    return n;
}

History appendOne(const TrialFiles &files, const History &before, const History &candidate) {
    const auto next = candidate.events().last(1);
    const auto revision = trial::Revision(before.events().size());
    same(files.open().append(revision, next), candidate);
    const auto actual = files.open().load();
    same(actual, candidate);
    same(files.open().append(revision, next), actual);
    return actual;
}

void rejectEqualCash(const TrialFiles &files, const History &trip, const festival::Record &note,
                     const std::optional<migration::Report> &other) {
    using enum v1::Event;
    constexpr std::array<itinerary::Record, 3> alternative{
        {{Decision, int(Choice::Rehearse)}, {Garage, 81}, {Club, 80}}};
    const auto wrong = History(itinerary::Plan(alternative)).resume(trip.events());
    check(wrong.balance() == trip.balance() && std::ranges::equal(wrong.events(), trip.events()) &&
              wrong.visit()->journey().chapter() != trip.visit()->journey().chapter(),
          "The independent history must have exactly the same trip and balance");
    const auto image = bytes(files.target());
    rejects<std::invalid_argument>([&] { (void)festival::Session::resume(wrong, note); });
    const auto foreign = festival::Session(wrong).choose(festival::Choice::ExtraLia);
    rejects<std::invalid_argument>([&] { (void)Proof(trip, Outcome::Completed, foreign.record()); });
    rejects<std::invalid_argument>([&] { (void)Controller(trip, Proof(wrong, Outcome::Completed)); });
    if (other) {
        // The second file has even the same v1 events. Only the identities
        // pinning a connection to the physical trial can distinguish it.
        check(other->cashCents == files.report.cashCents && other->events == files.report.events &&
                  other->careerId != files.report.careerId && other->bandId != files.report.bandId,
              "Need separate trial identities with identical chapter records");
        rejects<std::runtime_error>([&] { (void)trial::Ledger(files.ticket, *other).load(); });
    }
    check(bytes(files.target()) == image, "An equal-cash origin interfered with the trial");
}

migration::Report divinopolis(bool early, std::optional<migration::Report> other = std::nullopt) {
    TrialFiles files;
    const auto trip = arrive(files, Route::Divinopolis);
    const auto jo = festival::Session(trip).choose(festival::Choice::HelpJo);
    const auto lia = festival::Session(trip).choose(festival::Choice::ExtraLia);
    const auto note = early ? jo.record() : lia.record();
    const auto opposite = early ? lia.record() : jo.record();
    rejectEqualCash(files, trip, note, other);

    auto current = files.open().load();
    if (early)
        current = appendOne(files, current, jo.history());
    const auto afternoon = festival::Session::resume(current, note);
    same(afternoon.history(), current);
    check(current.balance() == 80'000 && current.visit()->owesJo() == !early &&
              afternoon.liaEncorePossible() == !early,
          "Wrong afternoon before the show");

    const Proof show(current, Outcome::Completed, note);
    const Controller review(current, show);
    const auto closing = propose(review);
    rollback(files, current, closing);
    current = appendOne(files, current, closing);
    check(current.balance() == 115'000 && current.visit()->date()->receipt()->payout() == 35'000 &&
              current.visit()->owesJo() == !early && review.page() == Page::Review,
          "Settlement paid twice, paid locally or cleared the wrong favor");
    const auto reopened = festival::Session::resume(current, note);
    same(reopened.history(), current);
    rejects<std::invalid_argument>([&] { (void)festival::Session::resume(current, opposite); });

    // The first competing row is a different decision at the original
    // arrival revision. A stale append must not reorder the afternoon.
    const auto alternate =
        early ? propose(Controller(trip, Proof(trip, Outcome::Completed, lia.record()))) : jo.history();
    const auto atDoor = trial::Revision(trip.events().size());
    rejects<trial::Conflict>([&] { files.open().append(atDoor, alternate.events().last(1)); });
    same(files.open().load(), current);
    if (!early)
        current = appendOne(files, current, current.record({Id::Reunion}));

    const auto final = files.open().load();
    const auto tail = final.events().subspan(trip.events().size());
    check(tail.size() == 2 && tail[0].command.id == (early ? Id::Reunion : Id::Settlement) &&
              tail[1].command.id == (early ? Id::Settlement : Id::Reunion) &&
              tail[early ? 0 : 1].delta == 0 && tail[early ? 1 : 0].delta == 35'000,
          "Ledger lost the distinction between Divinopolis and Sabara");
    const auto restored = festival::Session::resume(final, note);
    check(restored.liaEncorePossible() == !early && !restored.visit().owesJo() &&
              restored.visit().exitChoice() == Exit::Radio && restored.visit().liaDebuts() &&
              restored.visit().ninaTrustDelta() == 5 && restored.balance() == 115'000,
          "Reopening the shared end balance changed the festival story");
    same(restored.history(), current);
    rejects<std::invalid_argument>([&] { (void)festival::Session::resume(final, opposite); });
    const auto image = bytes(files.target());
    same(files.open().append(atDoor, tail), final);
    check(bytes(files.target()) == image, "Chronological replay rewrote the database");
    files.verify();
    files.cleanup();
    check(!std::filesystem::exists(files.root), "Leaked a trial file in Divinopolis");
    return files.report;
}

} // namespace

int main() {
    try {
        const int payers = seteLagoas();
        const auto report = divinopolis(true);
        (void)divinopolis(false, report);
        std::cout << "Settlement trial OK: " << payers
                  << " won, 3 rollbacks, aggregate replay, two reunion orders, identity guards\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
