#include "../src/career/contract_archive.h"
#include "../src/career/contract_timeline.h"
#include "../src/game/contract_settlement.h"
#include "betim_trial_fixture.h"
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using betim_fixture::bytes;
using betim_fixture::check;
using betim_fixture::rejects;
using betim_fixture::TrialFiles;
using events::History;
using events::Id;
using memory::Contract;
using trial::detail::Connection;
using trial::detail::scalar;
using trial::detail::Statement;

enum class Stop { None, BeforeCommit, AfterCommit };
struct Interrupted {
    Stop where;
};

// Test-only writer. Ledger::append owns its transaction, so the joint case
// exercises its physical reservation and connection primitives, not a new
// transactional API on Ledger. The real Ledger reads every committed result.
struct Unit {
    migration::detail::Reservation pinned;
    Connection db;
    Unit(const TrialFiles &files, const History &expected)
        : pinned(files.ticket, files.report.slot, files.target(), false),
          db(trial::detail::verified(files.ticket, files.report, pinned)) {
        db.exec("BEGIN IMMEDIATE");
        const auto &report = files.report;
        Statement owner(db, "SELECT slot,career,band,musician,revision FROM betim_owner WHERE singleton=1");
        if (!owner.row() || owner.integer(0) != report.slot || !owner.matches(1, report.careerId) ||
            !owner.matches(2, report.bandId) || !owner.matches(3, report.musicianId) ||
            owner.number(4) != trial::Revision(expected.events().size()) || owner.row())
            throw trial::Conflict();
    }

    // Dropping the connection before COMMIT abandons the pending writes.
    // Dropping it just afterwards simulates losing the acknowledgment only.
    void commit(Stop stop = Stop::None) const {
        if (stop == Stop::BeforeCommit)
            throw Interrupted{stop};
        db.exec("COMMIT");
        if (stop == Stop::AfterCommit)
            throw Interrupted{stop};
    }
};

// No new career version, file or published schema. Only the synthetic slot
// in this test owns this table, keyed by the unique settlement row.
History arrive(TrialFiles &files) {
    files.prepare(false);
    const auto trip = files.open()
                          .initialize()
                          .record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
                          .record({Id::Amp, int(Amp::Jo)})
                          .record({Id::Reply, int(Reply::PromiseSaturday)})
                          .record({Id::Duel, int(Result::Won), int(Slot::Sunday)})
                          .record({Id::Opening})
                          .record({Id::Exit, int(Exit::Radio)})
                          .record({Id::Contract, int(booking::Route::Divinopolis)})
                          .record({Id::Depart});
    const auto logged = files.open().append(0, trip.events());
    Unit tx(files, logged);
    tx.db.exec("CREATE TABLE test_evidence(ordinal INTEGER PRIMARY KEY REFERENCES betim_event(ordinal),"
               "document TEXT NOT NULL CHECK(typeof(document)='text'))");
    tx.commit();
    check(logged.events().size() == 8 && logged.balance() == 80'000, "Unexpected arrival");
    return logged;
}

struct Request {
    events::Event row;
    std::string document;
};

Request propose(const TrialFiles &files, const History &trip) {
    using namespace tour::settlement;
    const auto lia = festival::Session(trip).choose(festival::Choice::ExtraLia).record();
    const Controller review(trip, Proof(trip, Outcome::Completed, lia));
    const auto offer = trip.record({Id::Settlement, review.receipt().payers});
    check(offer.visit()->date()->receipt() == review.receipt(), "Quote did not match the completed festival");
    const auto saved = Contract::capture(files.report, trip, lia);
    return {offer.events().back(), archive::encode(saved, files.report, trip)};
}

auto statement(const Connection &db, const char *sql) {
    sqlite3_stmt *raw = nullptr;
    const auto status = db.api.prepare_v2(db.db.get(), sql, -1, &raw, nullptr);
    std::unique_ptr<sqlite3_stmt, decltype(db.api.finalize)> stmt(raw, db.api.finalize);
    check(status == SQLITE_OK, "Cannot prepare evidence query");
    return stmt;
}

void store(const Connection &db, const Request &request) {
    auto stmt = statement(db, "INSERT INTO test_evidence(ordinal,document) VALUES(?1,?2)");
    const auto bind = db.api.library.resolve<decltype(&sqlite3_bind_text)>("sqlite3_bind_text");
    // The document outlives this statement.
    check(db.api.bind64(stmt.get(), 1, request.row.ordinal) == SQLITE_OK &&
              bind(stmt.get(), 2, request.document.data(), int(request.document.size()), SQLITE_STATIC) ==
                  SQLITE_OK &&
              db.api.step(stmt.get()) == SQLITE_DONE,
          "Could not store the proof");
}

// Recover from the actual stored bytes, never from a copy of the request.
std::optional<Contract> read(const Connection &db, const migration::Report &owner, const History &log) {
    auto stmt = statement(db, "SELECT ordinal,document FROM test_evidence");
    const auto status = db.api.step(stmt.get());
    if (status == SQLITE_DONE)
        return {};
    check(status == SQLITE_ROW && db.api.column_type(stmt.get(), 1) == SQLITE_TEXT, "Invalid proof row");
    const auto ordinal = db.api.column_int64(stmt.get(), 0);
    check(ordinal > 0 && ordinal <= trial::Revision(log.events().size()) &&
              log.events()[std::size_t(ordinal - 1)].command.id == Id::Settlement,
          "Proof detached from payment");
    const auto *text = db.api.text(stmt.get(), 1);
    check(text != nullptr, "Missing proof bytes");
    const std::string document(reinterpret_cast<const char *>(text),
                               std::size_t(db.api.bytes(stmt.get(), 1)));
    check(db.api.step(stmt.get()) == SQLITE_DONE, "Duplicate proof");
    const auto proof = archive::decode(document, owner, log);
    check(archive::encode(proof, owner, log) == document, "Noncanonical stored memory");
    return proof;
}

// Only insert the single validated, fixed-fee settlement from History. No
// separate price, referral, gate or projection logic belongs in this probe.
void settle(const Connection &db, const events::Event &row) {
    check(row.command == events::Command{Id::Settlement}, "Expected the fixed festival fee");
    Statement event(db, "INSERT INTO betim_event(owner,ordinal,rules,id,delta,balance)"
                        " VALUES(1,?1,?2,?3,?4,?5)");
    event.bind(1, row.ordinal);
    event.bind(2, row.rules);
    event.bind(3, int(row.command.id));
    event.bind(4, row.delta);
    event.bind(5, row.balance);
    check(!event.row(), "Unexpected settlement result");
    Statement advance(db, "UPDATE betim_owner SET revision=?1 WHERE singleton=1 AND revision=?2");
    advance.bind(1, row.ordinal);
    advance.bind(2, row.ordinal - 1);
    check(!advance.row() && scalar(db, "SELECT changes()") == 1, "Revision was not advanced once");
}

void joint(const TrialFiles &files, const Request &request, Stop stop = Stop::None) {
    const auto current = files.open().load();
    Unit tx(files, current);
    const auto candidate = current.resume(std::span(&request.row, 1));
    const auto prior = read(tx.db, files.report, current);
    const bool retry = candidate.events().size() == current.events().size();
    if (retry != prior.has_value())
        throw trial::Conflict(); // Never retrofit a missing original proof.
    if (!retry)
        settle(tx.db, request.row);
    const auto proof = archive::decode(request.document, files.report, candidate, prior ? &*prior : nullptr);
    if (!proof.restore(files.report, candidate).afternoon)
        throw std::invalid_argument("The festival decision is missing");
    if (!retry)
        store(tx.db, request);
    check(read(tx.db, files.report, candidate) == proof, "Lost proof inside the transaction");
    tx.commit(stop);
}

void interrupt(Stop expected, auto action) {
    try {
        action();
    } catch (const Interrupted &stop) {
        check(stop.where == expected, "Interrupted at the wrong boundary");
        return;
    }
    throw std::runtime_error("Expected interruption");
}

timeline::View reopen(const TrialFiles &files, const History &expected) {
    files.verify();
    const auto owner = migration::Trial(files.ticket).reopen(files.report.slot);
    const auto current = trial::Ledger(files.ticket, owner).load();
    check(owner == files.report && std::ranges::equal(current.events(), expected.events()) &&
              current.balance() == expected.balance(),
          "Unexpected durable events, identity or payment");
    Unit tx(files, current);
    const auto saved = read(tx.db, owner, current);
    const auto evidence = saved ? saved->restore(owner, current) : memory::Evidence{};
    check(!saved || evidence.afternoon, "Stored a proof without the afternoon");
    tx.commit();
    return timeline::project(current, evidence.afternoon);
}

void experiment(bool together) {
    TrialFiles files;
    const auto arrival = arrive(files);
    const auto before = bytes(files.target());
    const auto request = propose(files, arrival);
    const auto paid = arrival.resume(std::span(&request.row, 1));
    const auto suffix = paid.events().last(1);
    const auto revision = request.row.ordinal - 1;
    if (!together) {
        // First commit uses the real Ledger. Interrupt the separate evidence
        // transaction after writing its row but before making it durable.
        const auto posted = files.open().append(revision, suffix);
        const auto image = bytes(files.target());
        interrupt(Stop::BeforeCommit, [&] {
            Unit tx(files, posted);
            store(tx.db, request);
            check(read(tx.db, files.report, posted).has_value(), "Separate proof was never staged");
            tx.commit(Stop::BeforeCommit);
        });
        const auto lost = reopen(files, paid);
        check(lost.receipt && lost.balance == 115'000 && lost.afternoon == timeline::Afternoon::Unrecorded,
              "Expected a paid show with an unknown afternoon");
        (void)files.open().append(revision, suffix);
        rejects<trial::Conflict>([&] { joint(files, request); });
        check(reopen(files, paid) == lost && bytes(files.target()) == image,
              "A retry invented the lost evidence");
    } else {
        interrupt(Stop::BeforeCommit, [&] { joint(files, request, Stop::BeforeCommit); });
        const auto pending = reopen(files, arrival);
        check(!pending.receipt && pending.balance == 80'000 &&
                  pending.afternoon == timeline::Afternoon::Unrecorded && bytes(files.target()) == before,
              "Partial joint state survived rollback");
        const auto bare = Contract::capture(files.report, arrival);
        const Request missing{request.row, archive::encode(bare, files.report, arrival)};
        rejects<std::invalid_argument>([&] { joint(files, missing); });
        check(reopen(files, arrival) == pending && bytes(files.target()) == before,
              "Invalid evidence paid the show");
        interrupt(Stop::AfterCommit, [&] { joint(files, request, Stop::AfterCommit); });
        const auto image = bytes(files.target());
        const auto recovered = reopen(files, paid);
        check(recovered.receipt && recovered.balance == 115'000 &&
                  recovered.afternoon == timeline::Afternoon::ExtraLia &&
                  recovered.favor == timeline::Favor::Pending,
              "Missing payment or Lia after the lost response");
        joint(files, request);
        rejects<std::invalid_argument>([&] { joint(files, missing); });
        check(reopen(files, paid) == recovered && bytes(files.target()) == image,
              "Retry changed the receipt or memory");
        const auto help = paid.record({Id::Reunion});
        const auto later = files.open().append(request.row.ordinal, help.events().last(1));
        joint(files, request);
        const auto sabara = reopen(files, later);
        check(sabara.favor == timeline::Favor::PaidSabara &&
                  sabara.afternoon == timeline::Afternoon::ExtraLia && sabara.receipt == recovered.receipt &&
                  sabara.balance == recovered.balance,
              "Retry after Sabara rewound the trip");
    }
    files.cleanup();
    check(!std::filesystem::exists(files.root), "Leftover test files");
}
} // namespace

int main() try {
    experiment(false);
    experiment(true);
    std::cout << "Split: 115000 cents, no proof. Joint before: 80000 cents, no proof. "
                 "Joint after: 115000 cents and Lia. Stable retries through Sabara.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
