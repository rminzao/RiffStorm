#include "../src/career/contract_archive.h"
#include "../src/career/contract_timeline.h"
#include "betim_trial_fixture.h"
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
using events::History;
using events::Id;
using festival::Session;
using memory::Contract;
using migration::Report;

// The archived memory and the first confirmation stay outside the trial.
// Read the identity and event stream back from the independent files.
struct Snapshot {
    Report owner;
    History paid;
    Contract first;
    std::string text;
    std::string image;
};

History arrival(const History &start, bool declineDario) {
    const auto opening = start.record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
                             .record({Id::Amp, int(Amp::Jo)})
                             .record({Id::Reply, int(Reply::PromiseSaturday)})
                             .record({Id::Duel, int(Result::Won), int(Slot::Sunday)})
                             .record({Id::Opening})
                             .record({Id::Exit, int(Exit::Radio)});
    const auto table = declineDario ? opening.record({Id::DeclineDario}) : opening;
    return table.record({Id::Contract, int(booking::Route::Divinopolis)}).record({Id::Depart});
}

Snapshot play(const migration::Ticket &ticket, const Report &report, const std::filesystem::path &path,
              bool declineDario) {
    const auto trip = arrival(trial::Ledger(ticket, report).initialize(), declineDario);
    const auto logged = trial::Ledger(ticket, report).append(0, trip.events());
    const auto lia = Session(logged).choose(festival::Choice::ExtraLia);
    const auto first = Contract::capture(report, logged, lia.record());
    const auto text = encode(first, report, logged);
    const auto settled = logged.record({Id::Settlement}).record({Id::Reunion});
    const auto saved = trial::Ledger(ticket, report)
                           .append(trial::Revision(logged.events().size()), settled.events().last(2));
    const auto owner = migration::Trial(ticket).reopen(report.slot);
    const auto paid = trial::Ledger(ticket, owner).load();
    check(owner == report && std::ranges::equal(paid.events(), saved.events()) &&
              paid.events().size() == (declineDario ? 11u : 10u) && paid.balance() == 115'000,
          "Trial lost identity, cash or events");
    return {owner, paid, first, text, bytes(path)};
}

timeline::View recall(const Snapshot &local) {
    const auto verified = decode(local.text, local.owner, local.paid, &local.first);
    check(encode(verified, local.owner, local.paid) == local.text, "Archive changed after the show");
    const auto record = verified.restore(local.owner, local.paid).afternoon;
    const auto view = timeline::project(local.paid, record);
    check(view.afternoon == timeline::Afternoon::ExtraLia && view.favor == timeline::Favor::PaidSabara &&
              view.receipt && view.balance == 115'000 && view.documentedShows == 4 &&
              view.ninaTrustDelta == 5,
          "Lost the soundcheck, payment or favor after reopening");
    return view;
}

void separate(const TrialFiles &files, const Snapshot &local, const Snapshot &other) {
    rejects<std::runtime_error>([&] { (void)trial::Ledger(files.ticket, other.owner).load(); });
    rejects<std::invalid_argument>([&] { (void)decode(other.text, local.owner, local.paid); });
    rejects<std::invalid_argument>([&] { (void)other.first.restore(local.owner, local.paid); });
    rejects<std::invalid_argument>([&] { (void)decode(local.text, local.owner, local.paid, &other.first); });

    // A bare Record is a fact about a trip, not proof of a band identity.
    // The owner check has to occur before extracting it from the archive.
    const auto bare = other.first.restore(other.owner, other.paid).afternoon;
    check(timeline::project(local.paid).afternoon == timeline::Afternoon::Unrecorded &&
              timeline::project(local.paid, bare) == recall(local),
          "The two trips were not indistinguishable");
}

// Swap exactly one field at a time. All replacement values come from a
// different confirmed report. The substituted slot also exists on disk.
void substitute(const migration::Ticket &ticket, const Snapshot &local, const Report &other, const char *name,
                auto member) {
    Report mixed = local.owner;
    mixed.*member = other.*member;
    check(mixed != local.owner, "Missing replacement value");
    auto data = nlohmann::json::parse(local.text);
    data.at("binding").at(name) = mixed.*member;
    const auto changed = data.dump();
    rejects<std::runtime_error>([&] { (void)trial::Ledger(ticket, mixed).load(); });
    rejects<std::invalid_argument>([&] { (void)decode(changed, local.owner, local.paid); });
    rejects<std::invalid_argument>([&] { (void)local.first.restore(mixed, local.paid); });
    // A caller cannot supply its own replacement for the trusted report on a retry.
    rejects<std::invalid_argument>([&] { (void)decode(changed, mixed, local.paid, &local.first); });
}

// Ledger retries compare event rows only. With identical rows, the returned
// state must still use the original local proof, not one sent with the retry.
void retry(const TrialFiles &files, const Snapshot &local, const Snapshot &other) {
    const auto acknowledged = files.open().append(0, other.paid.events());
    const auto reopened = migration::Trial(files.ticket).reopen(local.owner.slot);
    const auto current = trial::Ledger(files.ticket, reopened).load();
    check(reopened == local.owner && std::ranges::equal(current.events(), local.paid.events()) &&
              std::ranges::equal(current.events(), acknowledged.events()) &&
              current.balance() == local.paid.balance() &&
              decode(local.text, reopened, current, &local.first) == local.first,
          "Replay moved money or lost ownership");
    rejects<std::invalid_argument>([&] { (void)decode(other.text, reopened, current, &local.first); });
}

// TrialFiles owns slot zero. Limit this extra fixture's cleanup to the
// confirmed second slot it reserved itself, after all connections close.
struct ExtraSlot {
    migration::Trial trialFile;
    const std::filesystem::path path;
    Report owner;
    explicit ExtraSlot(const migration::Ticket &ticket)
        : trialFile(ticket), path(ticket.folder / "slot-1.trial") {
        trialFile.prepare(1);
        owner = trialFile.resume(1);
    }
    ~ExtraSlot() {
        try {
            if (trialFile.reopen(1) == owner)
                std::filesystem::remove(path);
        } catch (...) {
            // Preserve unverified files. finish() also checks for any leak.
        }
    }
};

void alternateTrip(const TrialFiles &files, const Snapshot &local) {
    // Same v1 copy, same indication and pay. Declining Dario before signing
    // adds a free decision to this trip, with no change to the receipt.
    ExtraSlot extra(files.ticket);
    const auto second = play(files.ticket, extra.owner, extra.path, true);
    check(second.owner.slot == 1 && second.owner.events == local.owner.events &&
              second.owner.cashCents == local.owner.cashCents &&
              recall(second).receipt == recall(local).receipt &&
              second.paid.events()[6].command.id == Id::DeclineDario,
          "Expected a second trip with the same receipt");
    substitute(files.ticket, local, second.owner, "slot", &Report::slot);
    substitute(files.ticket, second, local.owner, "slot", &Report::slot);

    // Change only the journey prefix in the document, leaving the genuine
    // owner, v1 milestones and afternoon intact.
    const auto alternate = nlohmann::json::parse(second.text);
    auto mixed = nlohmann::json::parse(local.text);
    mixed.at("binding").at("trip") = alternate.at("binding").at("trip");
    rejects<std::invalid_argument>([&] { (void)decode(mixed.dump(), local.owner, local.paid); });
    rejects<std::invalid_argument>([&] { (void)local.first.restore(local.owner, second.paid); });
    rejects<trial::Conflict>(
        [&] { (void)files.open().append(0, second.paid.events().first(local.paid.events().size())); });
    check(extra.trialFile.reopen(1) == second.owner && bytes(extra.path) == second.image,
          "A mismatch rewrote the alternate trip");
}

void finish(const TrialFiles &files, const Snapshot &local) {
    files.verify();
    check(bytes(files.target()) == local.image, "Identity checks rewrote the confirmed trial");
    files.cleanup();
    check(!std::filesystem::exists(files.root), "Trial leaked a file");
}
} // namespace

int main() try {
    TrialFiles left;
    left.prepare(false);
    const auto a = play(left.ticket, left.report, left.target(), false);
    TrialFiles right;
    right.prepare(false);
    const auto b = play(right.ticket, right.report, right.target(), false);
    check(left.ticket.folder != right.ticket.folder && left.ticket.key != right.ticket.key &&
              a.owner.slot == b.owner.slot && a.owner.chapter == b.owner.chapter &&
              a.owner.cashCents == b.owner.cashCents && a.owner.events == b.owner.events &&
              a.owner.careerId != b.owner.careerId && a.owner.bandId != b.owner.bandId &&
              a.owner.musicianId != b.owner.musicianId && a.text != b.text && a.first != b.first &&
              std::ranges::equal(a.paid.events(), b.paid.events()) && recall(a) == recall(b),
          "Expected two distinct owners with identical actual trips, receipts and calendar");
    auto misplaced = left.ticket;
    misplaced.folder = right.ticket.folder;
    rejects<std::runtime_error>([&] { (void)trial::Ledger(misplaced, b.owner).load(); });
    separate(left, a, b);
    separate(right, b, a);
    substitute(left.ticket, a, b.owner, "career", &Report::careerId);
    substitute(left.ticket, a, b.owner, "band", &Report::bandId);
    substitute(left.ticket, a, b.owner, "musician", &Report::musicianId);
    alternateTrip(left, a);
    retry(left, a, b);
    retry(right, b, a);
    finish(left, a);
    finish(right, b);
    std::cout << "Archive identities: three reopened ledgers, two slots, Lia, 115000 cents each. "
                 "Rejected mixed UUIDs, slot and trip. Identical retries byte-stable.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
