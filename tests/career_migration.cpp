#include "../src/career/legacy.h"
#include "../src/career/migration.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>

namespace {
namespace fs = std::filesystem;
using namespace career;
using namespace career::migration;
using enum v1::Event;

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void reject(auto operation, const char *message) {
    try {
        operation();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error(message);
}

std::string bytes(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    require(bool(in), "Cannot read test save");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Fixture {
    const fs::path root = fs::current_path() / ("career-migration-" + std::to_string(GetCurrentProcessId()) +
                                                "-" + std::to_string(GetTickCount64()));
    const fs::path original = root / "legado" / L"Banda São João.sqlite3";
    const fs::path snapshot = root / "v1-copia.sqlite3";
    const fs::path other = root / "legado" / "segunda.sqlite3";
    const fs::path otherCopy = root / "segunda-copia.sqlite3";
    const fs::path work = root / "ensaio";
    Fixture() {
        require(fs::create_directory(root), "Existing fixture directory");
        require(fs::create_directory(work), "Existing rehearsal folder");
    }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
    void cleanup() const {
        std::error_code ec;
        fs::remove(original, ec);
        fs::remove(other, ec);
        fs::remove(otherCopy, ec);
        fs::remove(original.parent_path(), ec);
        fs::remove(snapshot, ec);
        fs::remove(work, ec);
        fs::remove(root, ec);
    }
    ~Fixture() { cleanup(); }
};

void verifyIds(const Report &report) {
    std::set<std::string> ids{report.careerId, report.bandId, report.musicianId};
    require(ids.size() == 3, "Shared identity for band, career or musician");
    for (const auto &id : ids) {
        require(id.size() == 36 && id[14] == '4' && std::string("89ab").find(id[19]) != std::string::npos,
                "Invalid UUID version or variant");
        for (std::size_t i = 0; i < id.size(); ++i) {
            bool dash = i == 8 || i == 13 || i == 18 || i == 23;
            require(dash ? id[i] == '-' : std::string("0123456789abcdef").find(id[i]) != std::string::npos,
                    "Invalid UUID format");
        }
    }
}

void roundTrip(const Fixture &f, const State &expected) {
    const auto original = bytes(f.original);
    require(createBackup(f.original, f.snapshot) == expected, "Inconsistent snapshot");
    const auto snapshot = bytes(f.snapshot);
    auto plan = legacy::read(f.snapshot);
    {
        Trial trial(f.work);
        const Report first = trial.run(0, plan);
        verifyIds(first);
        require(first.slot == 0 && first.chapter == expected && first.cashCents == expected.cash * 100,
                "Changed chapter balance or statistics");
        require(first.events.size() == plan.milestones().size(), "Missing migration events");
        for (std::size_t i = 0; i < first.events.size(); ++i)
            require(first.events[i] == plan.milestones()[i].record, "Changed event history");
        require(trial.reopen(0) == first && trial.run(0, plan) == first,
                "Retry changed IDs, milestones or balance");
    }
    require(fs::is_empty(f.work), "Disposable rehearsal still on disk");
    require(bytes(f.original) == original && bytes(f.snapshot) == snapshot,
            "Rehearsal changed v1 or snapshot");
    require(fs::remove(f.snapshot), "Snapshot still open");
}

auto contents(const fs::path &folder) {
    std::map<fs::path, std::string> files;
    for (const auto &entry : fs::recursive_directory_iterator(folder))
        if (entry.is_regular_file())
            files.emplace(entry.path(), bytes(entry.path()));
    return files;
}

void interrupt(const Fixture &f) {
    const auto original = bytes(f.original);
    createBackup(f.original, f.snapshot);
    const auto snapshot = bytes(f.snapshot);
    const auto plan = legacy::read(f.snapshot);
    {
        Trial trial(f.work);
        const auto pristine = contents(f.work);
        bool stopped = false;
        try {
            trial.run(0, plan, Stop::BeforeCommit);
        } catch (const Interrupted &failure) {
            stopped = failure.point == Stop::BeforeCommit;
        }
        require(stopped && contents(f.work) == pristine, "Partial transaction survived interruption");
        reject([&] { trial.reopen(0); }, "Uncommitted migration became visible");
        const auto paid = trial.run(0, plan);
        require(paid.cashCents == 62900 && paid.events.size() == 4 && paid.chapter.reputation == 32 &&
                    paid.chapter.chemistry == 75 && paid.chapter.guitar == 2 && paid.chapter.lastPay == 599 &&
                    paid.chapter.lastAccuracy == 90,
                "Interrupted retry changed rewards");
        require(trial.run(0, plan) == paid && trial.reopen(0) == paid,
                "Retry duplicated the closing balance");
    }
    require(bytes(f.original) == original && bytes(f.snapshot) == snapshot, "Interruption changed source");
    require(fs::is_empty(f.work) && fs::remove(f.snapshot), "Failed rollback cleanup");
}

void afterCommit(const Fixture &f) {
    // Independent sources with exactly the same decisions, scores and equipment.
    Store(f.other).choose(Choice::Rehearse);
    Store(f.other).finish(Stage::Garage, 80, false);
    Store(f.other).upgrade();
    Store(f.other).finish(Stage::Club, 90, false);
    const auto sources = contents(f.original.parent_path());
    require(createBackup(f.original, f.snapshot) == createBackup(f.other, f.otherCopy),
            "Different fixture histories");
    const auto left = legacy::read(f.snapshot);
    const auto right = legacy::read(f.otherCopy);
    const auto firstCopy = bytes(f.snapshot), secondCopy = bytes(f.otherCopy);
    {
        Trial trial(f.work);
        const auto pristine = contents(f.work);
        const std::array<itinerary::Record, 2> invalid{{{Decision, 1}, {Upgrade, 150}}};
        reject([&] { trial.run(0, itinerary::Plan(invalid)); }, "Upgrade before garage accepted");
        reject([&] { trial.run(0, left.choose(itinerary::Transport::Van)); }, "Imported a later chapter");
        reject([&] { trial.run(3, left); }, "Imported an unsupported slot");
        require(contents(f.work) == pristine, "Touched a destination before validating inputs");

        bool stopped = false;
        try {
            trial.run(0, left, Stop::AfterCommit);
        } catch (const Interrupted &failure) {
            stopped = failure.point == Stop::AfterCommit;
        }
        require(stopped, "After-commit interruption was not reached");
        const auto committed = contents(f.work);
        require(committed.size() == pristine.size() + 1, "Committed trial missing or left incomplete");
        const auto first = trial.reopen(0);
        require(first.cashCents == 62900 && first.events.size() == 4 && first.chapter == left.chapter(),
                "Commit did not preserve original events and cash");
        require(trial.run(0, left) == first && trial.reopen(0) == first && contents(f.work) == committed,
                "Resumed import rewrote IDs or paid twice");

        const auto second = trial.run(1, right);
        verifyIds(first);
        verifyIds(second);
        const std::set<std::string> all{first.careerId,  first.bandId,  first.musicianId,
                                        second.careerId, second.bandId, second.musicianId};
        require(all.size() == 6 && first.slot == 0 && second.slot == 1 && first.events == second.events &&
                    first.chapter == second.chapter && trial.reopen(1) == second &&
                    trial.run(1, right) == second,
                "Identical slots shared identities or changed on retry");
        const auto stable = contents(f.work);
        const std::array<itinerary::Record, 2> different{{{Decision, 2}, {Garage, 100}}};
        reject([&] { trial.run(0, itinerary::Plan(different)); }, "Replaced first slot with another history");
        reject([&] { trial.run(1, itinerary::Plan(invalid)); }, "Changed destination after invalid event");
        require(contents(f.work) == stable && trial.reopen(0) == first && trial.reopen(1) == second,
                "Rejected import modified the trial");
        require(contents(f.original.parent_path()) == sources, "Published into a source profile");
    }
    require(fs::is_empty(f.work) && contents(f.original.parent_path()) == sources &&
                bytes(f.snapshot) == firstCopy && bytes(f.otherCopy) == secondCopy,
            "After-commit test modified originals or leaked a trial");
    require(fs::remove(f.snapshot) && fs::remove(f.otherCopy), "Snapshot handles left open");
}

// The fixture passes only the outer test folder. The supervisor creates its
// own trial and leaves an explicit ticket for the next process at a fixed path.
Ticket supervisorTicket(const Ticket &outer) {
    const auto record = outer.folder / "supervisor.ticket";
    require(backup_detail::plainPath(record) && fs::hard_link_count(record) == 1 &&
                fs::is_regular_file(record) && fs::file_size(record) <= 64,
            "Invalid supervisor ticket");
    std::ifstream in(record);
    Ticket nested;
    for (int &word : nested.key)
        require(bool(in >> word), "Missing supervisor key");
    in >> std::ws;
    require(in.eof(), "Unexpected ticket data");
    nested.folder = outer.folder / migration::detail::label(nested);
    migration::detail::validate(nested);
    return nested;
}

void supervisor(const Ticket &outer, const std::wstring &phase) {
    if (phase == L"sup-resume" || phase == L"sup-reject") {
        Trial restarted(supervisorTicket(outer));
        if (phase == L"sup-reject") {
            reject([&] { restarted.resume(1); }, "Supervisor accepted a different owner");
            return;
        }
        const auto report = restarted.resume(1);
        verifyIds(report);
        require(report.slot == 1 && report.cashCents == 62'900 && report.events.size() == 4 &&
                    restarted.resume(1) == report,
                "Resuming changed imported events or IDs");
        return;
    }
    require(phase == L"sup-before" || phase == L"sup-after", "Unexpected supervisor phase");
    const auto snapshot = outer.folder / "input-v1.trial";
    require(backup_detail::databaseExists(snapshot) && fs::hard_link_count(snapshot) == 1,
            "Expected a test-only source");
    Trial work(outer.folder);
    const auto nested = work.handoff();
    createBackup(snapshot, nested.folder / "input-v1.trial");
    work.prepare(1);
    std::string key;
    for (auto word : nested.key)
        key += std::to_string(word) + "\n";
    migration::detail::reserve(outer.folder / "supervisor.ticket", key);
    work.detach();
    const auto stop = phase == L"sup-before" ? Stop::BeforeCommit : Stop::AfterCommit;
    try {
        work.resume(1, stop);
    } catch (const Interrupted &event) {
        require(event.point == stop, "Wrong supervisor boundary");
        return;
    }
    throw std::runtime_error("Supervisor did not suspend");
}

// Only named phases are accepted. Every helper runs to completion in the
// parent's private directory and reads its local source snapshot.
void helper(int argc, wchar_t **argv) {
    require(argc == 8 && std::wstring(argv[1]) == L"--c07-helper", "Unexpected helper arguments");
    const std::wstring phase = argv[2];
    Ticket ticket;
    ticket.folder = argv[3];
    require(ticket.folder == fs::current_path(), "Helper outside trial directory");
    for (int i = 0; i < 4; ++i) {
        std::wstring value = argv[4 + i];
        std::size_t used = 0;
        ticket.key[i] = std::stoi(value, &used);
        require(used == value.size(), "Invalid ticket number");
    }
    Trial trial(ticket);
    if (phase.starts_with(L"sup-")) {
        supervisor(ticket, phase);
        return;
    }
    require(phase == L"before" || phase == L"after" || phase == L"retry", "Unknown child phase");
    const auto snapshot = ticket.folder / "input-v1.trial";
    require(backup_detail::databaseExists(snapshot) && fs::hard_link_count(snapshot) == 1,
            "Expected an isolated source snapshot");
    const auto plan = legacy::read(snapshot);
    if (phase == L"retry") {
        const auto before = trial.reopen(0);
        verifyIds(before);
        require(before.cashCents == 62900 && before.events.size() == 4 && before.chapter == plan.chapter(),
                "Child opened wrong trial");
        require(trial.run(0, plan) == before && trial.reopen(0) == before, "Child retry duplicated import");
        return;
    }
    reject([&] { trial.reopen(0); }, "New child saw an uncommitted database");
    const Stop point = phase == L"before" ? Stop::BeforeCommit : Stop::AfterCommit;
    try {
        trial.run(0, plan, point);
    } catch (const Interrupted &interruption) {
        require(interruption.point == point, "Wrong interruption point");
        return;
    }
    throw std::runtime_error("Child did not reach its simulated interruption");
}

void invoke(const Ticket &ticket, const std::wstring &phase) {
    std::wstring exe(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
    require(length > 0 && length < exe.size(), "Cannot locate test executable");
    exe.resize(length);
    std::wstring command =
        L"\"" + exe + L"\" --c07-helper " + phase + L" \"" + ticket.folder.wstring() + L"\"";
    for (int part : ticket.key)
        command += L" " + std::to_wstring(part);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION child{};
    require(CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                           ticket.folder.c_str(), &startup, &child) != FALSE,
            "Cannot start test helper");
    CloseHandle(child.hThread);
    const DWORD completion = WaitForSingleObject(child.hProcess, INFINITE);
    DWORD code = 1;
    const bool exited = GetExitCodeProcess(child.hProcess, &code) != FALSE;
    CloseHandle(child.hProcess);
    require(completion == WAIT_OBJECT_0 && exited && code == 0, "Test helper failed");
}

void restart(const Fixture &f) {
    const auto source = contents(f.original.parent_path());
    {
        Trial owner(f.work);
        const auto ticket = owner.handoff();
        const auto snapshot = ticket.folder / "input-v1.trial";
        const auto expected = createBackup(f.original, snapshot);
        struct RemoveSnapshot {
            const fs::path &file;
            ~RemoveSnapshot() {
                std::error_code ec;
                fs::remove(file, ec);
            }
        } remove{snapshot};
        const auto v1 = bytes(snapshot);
        const auto pristine = contents(ticket.folder);
        invoke(ticket, L"before");
        require(contents(ticket.folder) == pristine && contents(f.original.parent_path()) == source,
                "Before-commit helper left changes");
        reject([&] { owner.reopen(0); }, "Rolled-back database survived process exit");
        std::cout << "Before COMMIT: no partial import, original v1 unchanged\n";
        invoke(ticket, L"after");
        const auto committed = owner.reopen(0);
        verifyIds(committed);
        require(committed.chapter == expected && committed.events.size() == 4 && committed.cashCents == 62900,
                "Post-commit state was not durable");
        const auto saved = contents(ticket.folder);
        require(saved.size() == pristine.size() + 1 && bytes(snapshot) == v1 &&
                    contents(f.original.parent_path()) == source,
                "After-commit helper changed originals");
        std::cout << "After COMMIT: 3 UUIDs, 4 events and 62900 cents reopened, original v1 unchanged\n";
        invoke(ticket, L"retry");
        require(owner.reopen(0) == committed && contents(ticket.folder) == saved &&
                    contents(f.original.parent_path()) == source,
                "Fresh process changed IDs, ledger or original");

        std::cout << "Retry: stable UUIDs and ledger, v1 and v2 bytes unchanged\n";
        Ticket invalid = ticket;
        invalid.key[0] ^= 1;
        reject([&] { Trial wrong(invalid); }, "Accepted wrong trial code");
        invalid = ticket;
        invalid.folder = f.original.parent_path();
        reject([&] { Trial wrong(invalid); }, "Accepted profile folder as a trial");
        Trial other(f.work);
        const auto marker = other.handoff().folder / "DISPOSABLE-TEST";
        const auto good = bytes(marker);
        require(fs::remove(marker), "Cannot stage a missing test marker");
        reject([&] { Trial missing(other.handoff()); }, "Accepted missing trial marker");
        migration::detail::reserve(marker, std::string(good.size(), 'x'));
        reject([&] { Trial wrong(other.handoff()); }, "Accepted altered trial marker");
        const auto plan = legacy::read(snapshot);
        reject([&] { other.run(0, plan); }, "Owner ignored a changed trial marker");
        require(fs::remove(marker), "Cannot remove the changed marker");
        migration::detail::reserve(marker, good);
        const auto foreign = other.handoff().folder / "slot-0.trial";
        require(fs::copy_file(ticket.folder / "slot-0.trial", foreign), "Cannot stage identity swap");
        const auto swapped = bytes(foreign);
        reject([&] { other.reopen(0); }, "Accepted another trial's database");
        require(bytes(foreign) == swapped && fs::remove(foreign), "Modified foreign database");
        require(contents(ticket.folder) == saved, "Identity rejection modified good trial");
        std::cout << "Trial guard: rejected wrong key, profile path, missing or altered marker and swapped "
                     "database\n";
    }
    require(contents(f.original.parent_path()) == source && fs::is_empty(f.work),
            "Published a trial or leaked files");
}

// Replace only a named test fixture, compare every file with its expected
// bytes after rejection and put the exact original file back.
void rejectReplacement(const Ticket &outer, const fs::path &file, auto populate) {
    const fs::path original(file.native() + L".original");
    require(!fs::exists(original), "Unexpected fixture backup");
    fs::rename(file, original);
    populate(original, file);
    const auto saved = contents(outer.folder);
    invoke(outer, L"sup-reject");
    require(contents(outer.folder) == saved, "Rejected replacement changed files");
    require(fs::remove(file), "Cannot release replacement fixture");
    fs::rename(original, file);
}

void guardCases(const Ticket &outer, const Ticket &nested) {
    const auto path = nested.folder / "slot-1.trial";
    const auto copy = nested.folder / "input-v1.trial";
    const auto initial = contents(outer.folder);
    Trial trial(nested);
    reject([&] { trial.prepare(1); }, "Overwrote reservation");
    reject([&] { trial.resume(0); }, "Created a missing reservation");
    reject([&] { trial.resume(3); }, "Accepted invalid slot");
    const auto wrongSlot = nested.folder / "slot-2.trial";
    require(!fs::exists(wrongSlot), "Unexpected slot");
    fs::rename(path, wrongSlot);
    reject([&] { trial.resume(2); }, "Moved reservation to another slot");
    fs::rename(wrongSlot, path);
    rejectReplacement(outer, path,
                      [](const fs::path &, const fs::path &file) { migration::detail::reserve(file); });
    rejectReplacement(outer, path, [](const fs::path &, const fs::path &file) {
        migration::detail::reserve(file, "hands off");
    });
    rejectReplacement(outer, path, [](const fs::path &, const fs::path &file) {
        sqlite::Database unrelated(file);
        unrelated.exec("PRAGMA application_id=0x52303754; CREATE TABLE unrelated(value INTEGER)");
    });
    auto identicalCopy = [](const fs::path &saved, const fs::path &file) {
        require(fs::copy_file(saved, file) && bytes(saved) == bytes(file),
                "Cannot stage byte-identical copy");
    };
    rejectReplacement(outer, path, identicalCopy);
    rejectReplacement(outer, copy, identicalCopy);
    rejectReplacement(outer, copy,
                      [](const fs::path &, const fs::path &file) { Store(file).choose(Choice::Promote); });
    rejectReplacement(outer, nested.folder / "DISPOSABLE-TEST", identicalCopy);
    // Same marker, same volume, same objects, but a different parent folder.
    const auto alternate = outer.folder / "other-parent";
    require(fs::create_directory(alternate), "Unexpected alternate parent");
    auto moved = nested;
    moved.folder = alternate / nested.folder.filename();
    fs::rename(nested.folder, moved.folder);
    reject([&] { Trial(moved).resume(1); }, "Allowed a relocated supervisor folder");
    fs::rename(moved.folder, nested.folder);
    require(fs::remove(alternate), "Left the alternate parent behind");
    const fs::path orphan(path.native() + L"-journal");
    migration::detail::reserve(orphan, "other transaction");
    const auto journal = contents(outer.folder);
    invoke(outer, L"sup-reject");
    require(contents(outer.folder) == journal && fs::remove(orphan), "Touched a foreign sidecar");
    require(contents(outer.folder) == initial, "Reservation guard left changes");
}

void supervisorRestart(const Fixture &f, bool beforeCommit) {
    const auto original = contents(f.original.parent_path());
    {
        Trial fixture(f.work);
        const auto outer = fixture.handoff();
        const auto snapshot = outer.folder / "input-v1.trial";
        const auto source = createBackup(f.original, snapshot);
        const auto prepared = contents(outer.folder);
        require(prepared.size() == 2, "Unexpected supervisor fixture files");
        invoke(outer, beforeCommit ? L"sup-before" : L"sup-after");
        // No object from the originating supervisor is alive here.
        const auto nested = supervisorTicket(outer);
        const auto copy = nested.folder / "input-v1.trial";
        const auto path = nested.folder / "slot-1.trial";
        const auto interrupted = contents(outer.folder);
        require(interrupted.size() == 6 && contents(nested.folder).size() == 3 &&
                    contents(f.original.parent_path()) == original &&
                    prepared.at(snapshot) == bytes(snapshot),
                "Supervisor leaked files or changed the original v1");
        std::optional<Report> prior;
        if (beforeCommit)
            reject([&] { Trial(nested).reopen(1); }, "Live report exposed before commit");
        else
            prior = Trial(nested).reopen(1);
        guardCases(outer, nested);
        invoke(outer, L"sup-resume");
        const auto restored = Trial(nested).reopen(1);
        const auto finalFiles = contents(outer.folder);
        require(restored.chapter == source && restored.cashCents == 62'900 && restored.events.size() == 4 &&
                    finalFiles.size() == 6 && bytes(copy) == interrupted.at(copy),
                "Lost source, events or money");
        verifyIds(restored);
        if (prior)
            require(*prior == restored && finalFiles == interrupted, "Regenerated identities after commit");
        else {
            auto expected = interrupted;
            expected.at(path) = bytes(path);
            require(expected == finalFiles && bytes(path) != interrupted.at(path),
                    "Changed more than the reservation");
        }
        invoke(outer, L"sup-resume");
        require(Trial(nested).reopen(1) == restored && contents(outer.folder) == finalFiles &&
                    contents(f.original.parent_path()) == original,
                "Second supervisor reimported v1");
        require(fs::remove(path) && fs::remove(copy) && fs::remove(nested.folder / "DISPOSABLE-TEST") &&
                    fs::remove(nested.folder) && fs::remove(outer.folder / "supervisor.ticket") &&
                    contents(outer.folder) == prepared && fs::remove(snapshot),
                "Supervisor cleanup failed");
        std::cout << (beforeCommit ? "Before" : "After")
                  << " COMMIT supervisor: 6 files, stable retry, foreign files and swapped copies rejected\n";
    }
    require(fs::is_empty(f.work) && contents(f.original.parent_path()) == original,
            "Leaked supervisor files");
}

void run(const Fixture &f) {
    roundTrip(f, Store(f.original).load());
    roundTrip(f, Store(f.original).choose(Choice::Rehearse));
    roundTrip(f, Store(f.original).finish(Stage::Garage, 80, false));
    roundTrip(f, Store(f.original).upgrade());
    roundTrip(f, Store(f.original).finish(Stage::Club, 90, false));
    interrupt(f);
    afterCommit(f);
    restart(f);
    supervisorRestart(f, true);
    supervisorRestart(f, false);
    require(fs::remove(f.original), "Release first fixture");
    Store(f.original).choose(Choice::Promote);
    Store(f.original).finish(Stage::Garage, 24, false);
    roundTrip(f, Store(f.original).finish(Stage::Club, 50, false));
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    try {
        if (argc != 1) {
            helper(argc, argv);
            return 0;
        }
        Fixture f;
        run(f);
        f.cleanup();
        require(!fs::exists(f.root), "Rehearsal leaked files");
        std::cout
            << "Migration OK: v1 events, stable UUIDs, isolated processes before/after COMMIT and retry\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
