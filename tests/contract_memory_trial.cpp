#include "../src/career/contract_memory.h"
#include "../src/career/betim_recap.h"
#include "betim_trial_fixture.h"
#include <array>
#include <iostream>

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
using festival::Session;
using memory::Contract;

// Only Ledger writes the existing events. Memory always sees a new connection
// to the committed trial and the Report verified against that same file.
void same(const History &actual, const History &expected) {
    check(std::ranges::equal(actual.events(), expected.events()) && actual.balance() == expected.balance() &&
              actual.visit()->date() == expected.visit()->date() &&
              actual.visit()->owesJo() == expected.visit()->owesJo(),
          "Wrong trip, reunion order, receipt or closing balance");
}

History begin(TrialFiles &files, Route route) {
    files.prepare(false);
    const auto plan = legacy::read(files.input());
    const bool sunday = route == Route::Divinopolis;
    const auto show = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                          .soundcheck(Amp::Jo)
                          .reply(sunday ? Reply::PromiseSaturday : Reply::RehearseWithLia)
                          .duel(Result::Won, sunday ? Slot::Sunday : Slot::Saturday)
                          .finishOpening()
                          .leave(Exit::Radio);
    const auto trip = recap::evidence(plan, show).record({Id::Contract, int(route)}).record({Id::Depart});
    const auto before = files.open().initialize();
    check(before.events().empty() && before.balance() == files.report.cashCents, "Dirty synthetic ledger");
    same(files.open().append(0, trip.events()), trip);
    const auto saved = files.open().load();
    same(saved, trip);
    return saved;
}

History commit(const TrialFiles &files, const History &before, events::Command command) {
    const auto projected = before.record(command);
    const auto at = trial::Revision(before.events().size());
    const auto suffix = projected.events().last(1);
    same(files.open().append(at, suffix), projected);
    const auto image = bytes(files.target());
    const auto actual = files.open().load();
    same(actual, projected);
    same(files.open().append(at, suffix), actual);
    check(bytes(files.target()) == image, "Retry rewrote a confirmed event");
    return actual;
}

memory::Evidence restore(const TrialFiles &files, const History &expected, const Contract &saved) {
    const auto image = bytes(files.target());
    const auto owner = migration::Trial(files.ticket).reopen(files.report.slot);
    check(owner == files.report, "Changed slot, UUIDs or imported chapter");
    const auto current = trial::Ledger(files.ticket, owner).load();
    same(current, expected);
    const auto restored = saved.restore(owner, current);
    check(saved == Contract::capture(owner, current, restored.afternoon, restored.gate),
          "Reading a memory changed its evidence");
    check(bytes(files.target()) == image, "A memory read changed the ledger");
    return restored;
}

void finish(const TrialFiles &files, const History &expected, const std::string &image) {
    same(files.open().append(0, expected.events()), expected);
    files.verify();
    check(bytes(files.target()) == image, "Conflict, reimport or retry changed the database");
    files.cleanup();
    check(!std::filesystem::exists(files.root), "Leaked a disposable file");
}

struct Saved {
    migration::Report owner;
    History trip;
    Contract memory;
};

Saved divinopolis() {
    TrialFiles files;
    const auto trip = begin(files, Route::Divinopolis);
    const auto lia = Session(trip).choose(festival::Choice::ExtraLia);
    const auto chosen = Contract::capture(files.report, trip, lia.record());
    const auto first = restore(files, trip, chosen);
    check(!first.gate && Session::resume(trip, first.afternoon.value()).liaEncorePossible() &&
              trip.balance() == 80'000 && trip.visit()->owesJo(),
          "The festival lost Lia or cleared the amplifier debt");
    const auto paid = commit(files, trip, {Id::Settlement});
    check(restore(files, paid, chosen).afternoon && paid.balance() == 115'000 && paid.visit()->owesJo(),
          "The festival payment changed the choice");
    const auto sabara = commit(files, paid, {Id::Reunion});
    const auto image = bytes(files.target());
    const auto late = restore(files, sabara, chosen);
    const auto session = Session::resume(sabara, late.afternoon.value());
    check(session.liaEncorePossible() && !session.visit().owesJo() && session.balance() == paid.balance(),
          "The later reunion replaced the earlier soundcheck");
    same(session.history(), sabara);

    // Swapping these two events gives the same amount and debt status. It
    // describes helping at the festival, not meeting Jo later in Sabara.
    const auto jo = Session(trip).choose(festival::Choice::HelpJo);
    const auto early = jo.history().record({Id::Settlement});
    const auto other = Contract::capture(files.report, early, jo.record());
    check(early.balance() == sabara.balance() && !early.visit()->owesJo() && chosen != other,
          "Need two equally paid alternatives with opposite order");
    rejects<std::invalid_argument>([&] { (void)other.restore(files.report, files.open().load()); });
    rejects<std::invalid_argument>([&] { (void)chosen.restore(files.report, early); });
    rejects<trial::Conflict>(
        [&] { files.open().append(trial::Revision(trip.events().size()), early.events().last(2)); });
    same(files.open().load(), sabara);
    finish(files, sabara, image);
    return {files.report, trip, chosen};
}

void seteLagoas(const Saved &previous) {
    TrialFiles files;
    const auto trip = begin(files, Route::SeteLagoas);
    const auto &owner = files.report;
    check(owner.slot == previous.owner.slot && owner.events == previous.owner.events &&
              owner.chapter == previous.owner.chapter && owner.cashCents == previous.owner.cashCents &&
              owner.careerId != previous.owner.careerId && owner.bandId != previous.owner.bandId &&
              owner.musicianId != previous.owner.musicianId,
          "The two trials must import identical v1 events into independent identities");
    const auto before = bytes(files.target());
    rejects<std::runtime_error>([&] { (void)trial::Ledger(files.ticket, previous.owner).load(); });
    // Hold the entire trip constant and vary only the verified formation.
    const auto identical = History(itinerary::Plan(owner.events)).resume(previous.trip.events());
    same(identical, previous.trip);
    rejects<std::invalid_argument>([&] { (void)previous.memory.restore(owner, identical); });
    rejects<std::invalid_argument>([&] { (void)previous.memory.restore(owner, trip); });

    const auto absent = Contract::capture(owner, trip);
    const auto empty = Contract::capture(owner, trip, {}, sete::Gate{});
    check(!restore(files, trip, absent).gate && restore(files, trip, empty).gate->stubs().empty() &&
              absent != empty && bytes(files.target()) == before,
          "An unknown gate became a confirmed zero or altered the arrival");

    // Explicit synthetic stubs only. The existing ledger receives one payer,
    // never any ticket numbers, sources, courtesies or unverified estimates.
    constexpr sete::Stub pass{90, sete::Source::Door, sete::Kind::Courtesy};
    constexpr sete::Stub paid{4'000'000'008, sete::Source::Advance, sete::Kind::Paid};
    const auto gate = sete::Gate{}.record(paid).record(pass);
    const auto counted = Contract::capture(owner, trip, {}, gate);
    const auto actual = commit(files, trip, {Id::Settlement, gate.tally().payers});
    const auto image = bytes(files.target());
    const auto saved = restore(files, actual, counted);
    const std::array expected{pass, paid};
    check(!saved.afternoon && saved.gate && saved.gate->tally() == gate.tally() &&
              std::ranges::equal(saved.gate->stubs(), expected) &&
              actual.visit()->date()->receipt()->payers == 1 && actual.balance() == 94'250,
          "Lost admission details, paid twice or rounded away cents");
    check(counted == Contract::capture(owner, actual, {}, sete::Gate{}.batch(expected)),
          "Equivalent stubs changed with order");
    const auto replaced = sete::Gate{}.record(paid).record({91, pass.source, pass.kind});
    check(replaced.tally() == gate.tally() && counted != Contract::capture(owner, actual, {}, replaced),
          "A different guest reused the same payment as proof");
    rejects<std::invalid_argument>([&] { (void)empty.restore(owner, actual); });
    const auto wrong = trip.record({Id::Settlement, 0});
    rejects<trial::Conflict>(
        [&] { files.open().append(trial::Revision(trip.events().size()), wrong.events().last(1)); });
    check(!restore(files, actual, absent).gate, "The aggregate count invented the missing stubs");
    finish(files, actual, image);
}
} // namespace

int main() try {
    seteLagoas(divinopolis());
    std::cout << "Contract memory trials: 2 independent imports, opposite reunion order, 115000 and 94250 "
                 "cents, byte-stable retries.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}