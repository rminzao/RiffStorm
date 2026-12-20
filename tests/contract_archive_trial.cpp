#include "../src/career/contract_archive.h"
#include "betim_trial_fixture.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using archive::decode;
using archive::encode;
using betim_fixture::bytes;
using betim_fixture::check;
using betim_fixture::rejects;
using betim_fixture::TrialFiles;
using booking::Route;
using events::History;
using events::Id;
using festival::Session;
using memory::Contract;

// A fresh connection checks the import, all three UUIDs, the physical trial
// and the current revision. The archive never supplies those facts.
int reopens = 0;
History reopen(const TrialFiles &files) {
    const auto report = migration::Trial(files.ticket).reopen(files.report.slot);
    check(report == files.report, "Trial identity, chapter or opening balance changed");
    ++reopens;
    return trial::Ledger(files.ticket, report).load();
}

void same(const History &actual, const History &expected) {
    check(std::ranges::equal(actual.events(), expected.events()) && actual.balance() == expected.balance() &&
              actual.visit()->date() == expected.visit()->date() &&
              actual.visit()->owesJo() == expected.visit()->owesJo(),
          "Reopened a different receipt, order, debt or revision");
}

History arrive(TrialFiles &files, Route route) {
    files.prepare(false);
    const auto start = files.open().initialize();
    check(start.events().empty() && start.balance() == files.report.cashCents, "Expected a clean trial");
    const auto slot = route == Route::Divinopolis ? Slot::Sunday : Slot::Saturday;
    const auto trip = start.record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
                          .record({Id::Amp, int(Amp::Jo)})
                          .record({Id::Reply, int(Reply::RehearseWithLia)})
                          .record({Id::Duel, int(Result::Won), int(slot)})
                          .record({Id::Opening})
                          .record({Id::Exit, int(Exit::Radio)})
                          .record({Id::Contract, int(route)})
                          .record({Id::Depart});
    same(files.open().append(0, trip.events()), trip);
    const auto loaded = reopen(files);
    same(loaded, trip);
    return loaded;
}

trial::Revision revision(const History &log) {
    return trial::Revision(log.events().size());
}

// The candidate is a proposal. An interruption must not turn its revision
// into an acknowledged write, even if the memory itself still describes a
// valid gate or rehearsal at the previous revision.
int rollbacks = 0;
History interrupt(const TrialFiles &files, const History &before, const History &candidate) {
    const auto image = bytes(files.target());
    check(revision(candidate) == revision(before) + 1, "Expected exactly one proposed event");
    rejects<trial::Interrupted>([&] {
        files.open().append(revision(before), candidate.events().last(1), trial::Stop::BeforeCommit);
    });
    const auto actual = reopen(files);
    same(actual, before);
    rejects<trial::Conflict>([&] { files.open().append(revision(candidate), {}); });
    check(bytes(files.target()) == image, "A rolled back operation left a revision or changed the database");
    ++rollbacks;
    return actual;
}

History commit(const TrialFiles &files, const History &before, const History &candidate) {
    const auto row = candidate.events().last(1);
    same(files.open().append(revision(before), row), candidate);
    const auto image = bytes(files.target());
    const auto now = reopen(files);
    same(now, candidate);
    same(files.open().append(revision(before), row), now);
    check(bytes(files.target()) == image, "Acknowledging a committed retry rewrote the trial");
    return now;
}

memory::Evidence recall(const TrialFiles &files, const History &expected, const std::string &text,
                        const Contract &confirmed) {
    const auto image = bytes(files.target());
    const auto current = reopen(files);
    same(current, expected);
    const auto restored = decode(text, files.report, current, &confirmed);
    check(encode(restored, files.report, current) == text, "Archive changed after a ledger extension");
    const auto evidence = restored.restore(files.report, current);
    check(bytes(files.target()) == image, "Restoring evidence wrote to SQLite");
    return evidence;
}

void closeTrial(const TrialFiles &files, const History &expected, const std::string &image) {
    same(reopen(files), expected);
    files.verify();
    check(bytes(files.target()) == image, "A replay or conflict changed the durable bytes");
    files.cleanup();
    check(!std::filesystem::exists(files.root), "Leaked a disposable trial file");
}

struct First {
    migration::Report owner;
    History trip;
    std::string text;
};

First divinopolis() {
    TrialFiles files;
    const auto trip = arrive(files, Route::Divinopolis);
    const auto &owner = files.report;
    const auto jo = Session(trip).choose(festival::Choice::HelpJo);
    const auto staged = Contract::capture(owner, jo.history(), jo.record());
    const auto wrong = encode(staged, owner, jo.history());
    const auto rolledBack = interrupt(files, trip, jo.history());
    // Reunion did not commit. Session::resume alone could synthesize the
    // missing setup. The archive must refuse it even with its own snapshot.
    rejects<std::invalid_argument>([&] { (void)decode(wrong, owner, rolledBack, &staged); });
    check(rolledBack.visit()->owesJo() && !rolledBack.visit()->date()->receipt(),
          "A speculative setup released the bench");

    const auto lia = Session(rolledBack).choose(festival::Choice::ExtraLia);
    const auto chosen = Contract::capture(owner, rolledBack, lia.record());
    const auto text = encode(chosen, owner, rolledBack);
    const auto before = recall(files, trip, text, chosen);
    check(Session::resume(trip, before.afternoon.value()).liaEncorePossible() && !before.gate,
          "Missing soundcheck before the festival payment");
    const auto offer = trip.record({Id::Settlement});
    const auto unpaid = interrupt(files, trip, offer);
    check(recall(files, unpaid, text, chosen).afternoon && !unpaid.visit()->date()->receipt() &&
              unpaid.balance() == 80'000,
          "The archive was mistaken for a payment after rollback");
    const auto paid = commit(files, unpaid, offer);
    check(recall(files, paid, text, chosen).afternoon && paid.balance() == 115'000 && paid.visit()->owesJo(),
          "The payment changed the rehearsal, debt or cash");
    rejects<trial::Conflict>([&] { files.open().append(revision(trip), jo.history().events().last(1)); });
    rejects<std::invalid_argument>([&] { (void)decode(wrong, owner, reopen(files)); });

    const auto help = paid.record({Id::Reunion});
    const auto pending = interrupt(files, paid, help);
    check(recall(files, pending, text, chosen).afternoon && pending.visit()->owesJo(),
          "An interrupted reunion appeared confirmed");
    const auto sabara = commit(files, pending, help);
    const auto image = bytes(files.target());
    const auto after = recall(files, sabara, text, chosen);
    const auto session = Session::resume(sabara, after.afternoon.value());
    check(session.liaEncorePossible() && !session.visit().owesJo() && session.balance() == paid.balance() &&
              sabara.events().back().command.id == Id::Reunion && sabara.events().back().delta == 0,
          "The later favor changed the payment or rehearsal");
    same(session.history(), sabara);
    same(files.open().append(revision(trip), paid.events().last(1)), sabara);
    rejects<std::invalid_argument>([&] { (void)decode(wrong, owner, sabara); });
    closeTrial(files, sabara, image);
    return {owner, trip, text};
}

void seteLagoas(const First &foreign) {
    TrialFiles files;
    const auto trip = arrive(files, Route::SeteLagoas);
    const auto &owner = files.report;
    check(owner.slot == foreign.owner.slot && owner.events == foreign.owner.events &&
              owner.cashCents == foreign.owner.cashCents && owner.bandId != foreign.owner.bandId &&
              owner.musicianId != foreign.owner.musicianId && owner.careerId != foreign.owner.careerId,
          "Expected two independently confirmed identities for the same v1 chapter");
    const auto before = bytes(files.target());
    rejects<std::runtime_error>([&] { (void)trial::Ledger(files.ticket, foreign.owner).load(); });
    // Replay the first trip only in memory to isolate identity from route.
    const auto sameRows = History(itinerary::Plan(owner.events)).resume(foreign.trip.events());
    same(sameRows, foreign.trip);
    rejects<std::invalid_argument>([&] { (void)decode(foreign.text, owner, sameRows); });
    rejects<std::invalid_argument>([&] { (void)decode(foreign.text, owner, reopen(files)); });
    check(bytes(files.target()) == before, "Foreign evidence interfered with the other trial");

    // Individually identified synthetic input. No generated audience in the
    // game and no extra SQLite fields or evidence files in this rehearsal.
    std::array<sete::Stub, 133> admissions{};
    for (int i = 0; i < 133; ++i)
        admissions[i] = {i + 1, sete::Source::Advance, sete::Kind::Paid};
    const auto sales = sete::Gate{}.batch(admissions);
    const auto original = sales.record({9'007'199'254'740'993LL, sete::Source::Door, sete::Kind::Courtesy});
    const auto replaced = sales.record({9'007'199'254'740'994LL, sete::Source::Door, sete::Kind::Courtesy});
    const auto accepted = Contract::capture(owner, trip, {}, original);
    const auto rival = Contract::capture(owner, trip, {}, replaced);
    const auto text = encode(accepted, owner, trip);
    const auto changed = encode(rival, owner, trip);
    check(text != changed && original.tally() == replaced.tally(), "Need different guests at the same total");
    const auto recovered = recall(files, trip, text, accepted);
    check(recovered.gate && recovered.gate->tally() == original.tally() && !recovered.afternoon,
          "The gate was not recoverable before payment");

    const auto losing = trip.record({Id::Settlement, 132});
    const auto unpaid = interrupt(files, trip, losing);
    rejects<std::invalid_argument>([&] { (void)decode(changed, owner, unpaid, &accepted); });
    const auto proposal = unpaid.record({Id::Settlement, recovered.gate->tally().payers});
    const auto paid = commit(files, unpaid, proposal);
    const auto image = bytes(files.target());
    check(paid.balance() == 127'250 && paid.visit()->date()->receipt()->payers == 133 &&
              paid.events().back().delta == 33'250,
          "Invalid payout or lost half real");
    rejects<trial::Conflict>([&] { files.open().append(revision(trip), losing.events().last(1)); });

    // The same aggregate event *is* a valid Ledger retry. Only the earlier
    // independent memory can distinguish the two sets of source stubs.
    const auto equivalent = trip.record({Id::Settlement, replaced.tally().payers});
    same(files.open().append(revision(trip), equivalent.events().last(1)), paid);
    check(decode(changed, owner, paid) == rival, "The aggregate unexpectedly authenticated guest identity");
    rejects<std::invalid_argument>([&] { (void)decode(changed, owner, reopen(files), &accepted); });
    const auto final = recall(files, paid, text, accepted);
    check(std::ranges::equal(final.gate->stubs(), original.stubs()), "Lost original stubs after a conflict");
    closeTrial(files, paid, image);
}
} // namespace

int main() try {
    seteLagoas(divinopolis());
    std::cout << "Contract archive trial: 2 independent ledgers, " << reopens << " verified reopens, "
              << rollbacks << " rollbacks, 115000 and 127250 cents, byte-stable retries.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}