#include "../src/career/betim_trial.h"
#include <barrier>
#include <iostream>
#include <iterator>
#include <thread>

namespace {
namespace fs = std::filesystem;
namespace ev = career::betim::events;
namespace testdb = career::betim::trial;
using namespace career;
using namespace career::betim;
using ev::Command;
using ev::History;
using ev::Id;
using testdb::Ledger;
using enum itinerary::Transport;
using enum booking::Route;

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

template <class Error = std::exception> void rejects(auto operation, const char *message) {
    try {
        operation();
    } catch (const Error &) {
        return;
    }
    throw std::runtime_error(message);
}

std::string bytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    require(bool(in), "Cannot read synthetic fixture");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Fixture {
    static constexpr int slot = 1;
    const fs::path root = fs::current_path() / ("betim-" + std::to_string(GetCurrentProcessId()) + "-" +
                                                std::to_string(GetTickCount64()));
    const fs::path original = root / "synthetic-v1.sqlite3";
    migration::Ticket ticket;
    migration::Report report;
    std::string v1, snapshot;
    fs::path copy() const { return ticket.folder / "input-v1.trial"; }
    fs::path file() const { return ticket.folder / "slot-1.trial"; }

    Fixture() { require(fs::create_directory(root), "Existing test directory"); }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;

    void prepare(bool promoted = true, bool complete = true, bool confirm = true) {
        Store(original).choose(promoted ? Choice::Promote : Choice::Rehearse);
        Store(original).finish(Stage::Garage, 80, false);
        if (!promoted)
            Store(original).upgrade();
        if (complete)
            Store(original).finish(Stage::Club, 90, false);
        migration::Trial owner(root);
        ticket = owner.handoff();
        createBackup(original, copy());
        v1 = bytes(original);
        snapshot = bytes(copy());
        owner.prepare(slot);
        owner.detach();
        if (confirm)
            report = owner.resume(slot);
    }

    void cleanup() const {
        std::error_code ignored;
        if (!ticket.folder.empty()) {
            fs::remove(file(), ignored);
            fs::remove(copy(), ignored);
            fs::remove(ticket.folder / "DISPOSABLE-TEST", ignored);
            fs::remove(ticket.folder, ignored);
        }
        fs::remove(original, ignored);
        fs::remove(root, ignored);
    }
    ~Fixture() { cleanup(); }

    Ledger open() const { return Ledger(ticket, report); }
    History start() const { return History(legacy::read(copy())); }

    void finish() const {
        require(bytes(original) == v1 && bytes(copy()) == snapshot, "Trial changed its v1 sources");
        if (!report.careerId.empty())
            require(migration::Trial(ticket).resume(slot) == report, "Betim changed the v1 import or UUIDs");
        cleanup();
        require(!fs::exists(root), "Trial leaked a file");
    }
};

constexpr Command sete[] = {{Id::Transport, int(LeaveWithBeto)},
                            {Id::Amp, int(Amp::Jo)},
                            {Id::Reply, int(Reply::RehearseWithLia)},
                            {Id::Duel, int(Result::Won), int(Slot::Saturday)},
                            {Id::Opening},
                            {Id::Exit, int(Exit::Radio)},
                            {Id::Contract, int(SeteLagoas)},
                            {Id::Depart},
                            {Id::Settlement, 133},
                            {Id::Reunion}};
constexpr Command divinopolis[] = {{Id::Transport, int(Van)},
                                   {Id::Amp, int(Amp::Own)},
                                   {Id::Reply, int(Reply::PromiseSaturday)},
                                   {Id::Duel, int(Result::Won), int(Slot::Sunday)},
                                   {Id::Opening},
                                   {Id::Exit, int(Exit::SkipRadio)},
                                   {Id::Pedal},
                                   {Id::DeclineDario},
                                   {Id::Contract, int(Divinopolis)},
                                   {Id::Depart},
                                   {Id::Settlement}};

History record(const Fixture &f, std::span<const Command> path) {
    auto history = f.start();
    for (const auto &action : path)
        history = history.record(action);
    return history;
}

void same(const History &a, const History &b) {
    require(a.balance() == b.balance() && std::ranges::equal(a.events(), b.events()), "Stored events differ");
    if (a.visit())
        require(a.visit()->date() == b.visit().value().date() &&
                    a.visit()->owesJo() == b.visit().value().owesJo() &&
                    a.visit()->ninaTrustDelta() == b.visit().value().ninaTrustDelta(),
                "Replay changed the story");
}

void reopenEach(bool promoted, std::span<const Command> path, booking::Cents finalBalance) {
    Fixture f;
    f.prepare(promoted);
    const auto complete = record(f, path);
    const auto events = complete.events();
    same(f.open().initialize(), f.start());
    for (std::size_t i = 0; i < events.size(); ++i) {
        const auto expected = f.start().resume(events.first(i + 1));
        same(f.open().append(std::int64_t(i), events.subspan(i, 1)), expected);
        same(f.open().load(), expected);
        const auto unchanged = bytes(f.file());
        same(f.open().append(std::int64_t(i), events.subspan(i, 1)), expected);
        require(bytes(f.file()) == unchanged, "Retry wrote the event twice");
    }
    const auto result = f.open().initialize();
    same(result, complete);
    same(f.open().append(0, events.first(1)), complete);
    require(result.balance() == finalBalance, "Wrong trial balance");
    const auto receipt = result.visit().value().date().value().receipt().value();
    if (promoted)
        require(receipt.payers == 133 && receipt.payout() == 33'250, "Lost the half real");
    else
        require(!receipt.payers && receipt.payout() == 35'000, "Fixed rate acquired a payer count");
    {
        sqlite::Database inspect(f.file(), sqlite::Open::Existing);
        require(sqlite::scalar(inspect, "SELECT sum(cents) FROM ledger") == f.report.cashCents &&
                    sqlite::scalar(inspect, "SELECT sum(delta) FROM betim_event") ==
                        result.balance() - f.report.cashCents,
                "Re-deposited imported cash");
        require(sqlite::scalar(
                    inspect, promoted
                                 ? "SELECT count(*) FROM betim_event WHERE id=12 AND first_arg=133"
                                 : "SELECT count(*) FROM betim_event WHERE id=12 AND first_arg IS NULL") == 1,
                "Unexpected SQL representation of attendance");
        rejects([&] { inspect.exec("UPDATE betim_event SET ordinal=2 WHERE ordinal=1"); },
                "Ordinal was not unique");
        rejects([&] { inspect.exec("UPDATE betim_event SET id=1 WHERE ordinal=2"); }, "Id was not unique");
    }
    f.finish();
}

void rollback() {
    Fixture f;
    f.prepare();
    const auto all = record(f, sete);
    const auto rows = all.events();
    f.open().initialize();
    const auto prefix = f.open().append(0, rows.first(4));
    const auto prior = bytes(f.file());
    rejects<testdb::Interrupted>([&] { f.open().append(4, rows.subspan(4), testdb::Stop::BeforeCommit); },
                                 "Missed rollback barrier");
    same(f.open().load(), prefix);
    require(bytes(f.file()) == prior, "Rollback left a new revision");
    rejects<testdb::Conflict>([&] { f.open().append(0, rows); }, "Mixed stale and new work");
    rejects<testdb::Conflict>([&] { f.open().append(5, rows.subspan(5)); }, "Skipped revision");
    rejects<testdb::Conflict>([&] { f.open().append(-1, rows); }, "Negative revision");
    std::vector<ev::Event> tail(rows.begin() + 4, rows.end());
    tail.back().balance += 4'294'967'296LL;
    rejects([&] { f.open().append(4, tail); }, "Accepted forged 64-bit balance");
    tail.back() = rows.back();
    tail.back().command = {Id::Pedal};
    rejects([&] { f.open().append(4, tail); }, "Applied an incompatible last action");
    same(f.open().load(), prefix);
    require(bytes(f.file()) == prior, "Partial append on failure");
    const auto zero = record(f, std::span{sete}.first(8)).record({Id::Settlement, 0});
    same(f.open().append(4, zero.events().subspan(4)), zero);
    require(f.open().load().balance() == 94'000 &&
                f.open().load().visit().value().date().value().receipt().value().payers == 0,
            "Zero admissions turned into NULL");
    {
        sqlite::Database inspect(f.file(), sqlite::Open::Existing);
        require(sqlite::scalar(inspect, "SELECT count(*) FROM betim_event WHERE id=12 AND "
                                        "typeof(first_arg)='integer' AND first_arg=0 AND delta=0") == 1,
                "Zero attendance not saved as an integer");
    }
    f.finish();
}

void race(const Ledger &one, const Ledger &two, const History &left, const History &right, bool match) {
    std::barrier gate(3);
    std::array<int, 2> state{};
    const auto writer = [&](int index, const Ledger &db, const History &input) {
        gate.arrive_and_wait();
        try {
            const auto events = input.events();
            same(db.append(std::int64_t(events.size()) - 1, events.last(1)), input);
            state[index] = 1;
        } catch (const testdb::Conflict &) {
            state[index] = 2;
        } catch (...) {
            state[index] = 3;
        }
    };
    std::jthread a([&] { writer(0, one, left); });
    std::jthread b([&] { writer(1, two, right); });
    gate.arrive_and_wait();
    a.join();
    b.join();
    require(match ? (state[0] == 1 && state[1] == 1)
                  : ((state[0] == 1 && state[1] == 2) || (state[0] == 2 && state[1] == 1)),
            "Two connections failed to serialize decisions");
    const auto &winner = state[0] == 1 ? left : right;
    same(one.load(), winner);
    same(two.load(), winner);
}

void concurrent() {
    Fixture f;
    f.prepare();
    const auto gate = record(f, std::span{sete}.first(8));
    const auto paid = gate.record({Id::Settlement, 133});
    const auto other = gate.record({Id::Settlement, 20});
    f.open().initialize();
    {
        const auto one = f.open();
        const auto two = f.open();
        one.append(0, gate.events().first(7));
        race(one, two, gate, gate, true);
        race(one, two, paid, other, false);
    }
    const auto actual = f.open().load();
    require(actual.events().size() == 9 && (actual.balance() == 127'250 || actual.balance() == 99'000),
            "Credited both conflicting shows");
    f.finish();
}

void identities() {
    Fixture f;
    f.prepare();
    const auto uninitialized = bytes(f.file());
    rejects([&] { f.open().load(); }, "Load created the missing chapter");
    auto wrong = f.ticket;
    wrong.key[0] ^= 1;
    rejects([&] { Ledger(wrong, f.report).initialize(); }, "Wrong ticket");
    for (int i = 0; i < 5; ++i) {
        auto swapped = f.report;
        if (i == 0)
            swapped.careerId = swapped.bandId;
        if (i == 1)
            swapped.bandId = swapped.musicianId;
        if (i == 2)
            swapped.musicianId = swapped.bandId;
        if (i == 3)
            swapped.slot = 2;
        if (i == 4)
            swapped.events[0].value = int(Choice::Rehearse);
        rejects([&] { Ledger(f.ticket, swapped).initialize(); }, "Incompatible trial report");
    }
    const auto other = f.ticket.folder / "slot-2.trial";
    require(!fs::exists(other) && bytes(f.file()) == uninitialized,
            "Wrong report modified or created a slot");
    const auto untracked = migration::Trial(f.ticket).run(2, legacy::read(f.copy()));
    const auto ordinary = bytes(other);
    rejects([&] { (void)Ledger(f.ticket, untracked); }, "Accepted v2 without verified source reservation");
    require(bytes(other) == ordinary && fs::remove(other), "Modified the untracked trial");
    const auto complete = record(f, sete);
    f.open().initialize();
    f.open().append(0, complete.events());
    {
        const auto active = f.open();
        sqlite::Database tamper(f.file(), sqlite::Open::Existing);
        tamper.exec("UPDATE betim_owner SET band=musician");
        rejects([&] { active.load(); }, "Changed band went undetected");
        rejects([&] { active.append(0, complete.events()); }, "Wrong identity accepted on retry");
        tamper.exec("UPDATE betim_owner SET band=(SELECT uuid FROM identity WHERE role=2)");
        tamper.exec("UPDATE betim_event SET delta=delta+4294967296 WHERE id=12");
        rejects([&] { active.load(); }, "Truncated stored delta to 32 bits");
        tamper.exec("UPDATE betim_event SET delta=delta-4294967296 WHERE id=12");
        tamper.exec("UPDATE betim_owner SET revision=revision-1");
        rejects([&] { active.load(); }, "Accepted incorrect revision");
        tamper.exec("UPDATE betim_owner SET revision=revision+1");
        same(active.load(), complete);
    }
    const auto saved = f.ticket.folder / "old-copy.trial";
    fs::rename(f.copy(), saved);
    require(fs::copy_file(saved, f.copy()), "Cannot stage replacement copy");
    rejects([&] { f.open().load(); }, "Accepted another physical source");
    require(fs::remove(f.copy()), "Cannot remove fixture clone");
    fs::rename(saved, f.copy());
    same(f.open().load(), complete);
    f.finish();

    Fixture incomplete;
    incomplete.prepare(true, false);
    rejects([&] { incomplete.open().initialize(); }, "Chapter one incomplete");
    incomplete.finish();
    Fixture pending;
    pending.prepare(true, true, false);
    pending.report.slot = Fixture::slot;
    const auto before = bytes(pending.file());
    rejects([&] { pending.open().initialize(); }, "Adopted uncommitted reservation");
    require(bytes(pending.file()) == before, "Converted reservation during load");
    pending.finish();
}
} // namespace

int main() {
    try {
        reopenEach(true, sete, 127'250);
        reopenEach(false, divinopolis, 96'900);
        rollback();
        concurrent();
        identities();
        std::cout
            << "Betim SQLite OK: 21 reopens, 2 races, rollback, 133/0/NULL, identities and 64-bit guards\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
