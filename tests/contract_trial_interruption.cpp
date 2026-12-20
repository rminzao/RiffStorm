#include "betim_trial_fixture.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
using namespace career;
using namespace career::betim;
using betim_fixture::bytes;
using betim_fixture::check;
using betim_fixture::TrialFiles;
using events::History;
using events::Id;
namespace fs = std::filesystem;
constexpr int childExit = 73;

void same(const History &saved, const History &expected) {
    check(std::ranges::equal(saved.events(), expected.events()) && saved.balance() == expected.balance() &&
              saved.visit()->date() == expected.visit()->date(),
          "Unexpected receipt or revision");
}

History arrival(const History &start) {
    return start.record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
        .record({Id::Amp, int(Amp::Jo)})
        .record({Id::Reply, int(Reply::PromiseSaturday)})
        .record({Id::Duel, int(Result::Won), int(Slot::Saturday)})
        .record({Id::Opening})
        .record({Id::Exit, int(Exit::Radio)})
        .record({Id::Contract, int(booking::Route::BeloHorizonte)})
        .record({Id::Depart});
}

// The helper receives no writable path argument. Only slot 1 of this
// validated, named, disposable C07 ticket may be interrupted.
[[noreturn]] void helper(int argc, wchar_t **argv) {
    check(argc == 7 && std::wstring_view(argv[1]) == L"--c07-open-transaction", "Invalid child mode");
    migration::Ticket ticket;
    ticket.folder = fs::current_path();
    check(ticket.folder.parent_path().filename().wstring().starts_with(L"betim-test-"),
          "Helper requires the native trial fixture");
    for (int i = 0; i < 4; ++i) {
        const std::wstring word = argv[2 + i];
        std::size_t used = 0;
        ticket.key[i] = std::stoi(word, &used);
        check(used == word.size(), "Invalid ticket word");
    }
    migration::Trial trialOwner(ticket);
    const auto file = ticket.folder / L"slot-1.trial";
    migration::detail::Reservation pin(ticket, 1, file, false);
    const auto report = trialOwner.reopen(1);
    check(std::wstring(report.bandId.begin(), report.bandId.end()) == argv[6], "Wrong band in helper");
    const trial::Ledger verified(ticket, report);
    const auto before = verified.load();
    same(before, arrival(History(pin.plan)));
    const auto proposed = before.record({Id::Settlement});
    const auto &event = proposed.events().back();

    // Ledger::append(Stop::BeforeCommit) rolls back on purpose. Use its
    // SQLite wrapper to stage this same event and revision, but leave the
    // transaction open at process exit. No extensions, triggers or schema edits.
    trial::detail::Connection db(file);
    const auto flush = db.api.library.resolve<decltype(&sqlite3_db_cacheflush)>("sqlite3_db_cacheflush");
    const auto automatic =
        db.api.library.resolve<decltype(&sqlite3_get_autocommit)>("sqlite3_get_autocommit");
    db.exec("BEGIN IMMEDIATE");
    {
        trial::detail::Statement write(
            db, "INSERT INTO betim_event(owner,ordinal,rules,id,first_arg,second_arg,third_arg,delta,balance)"
                " VALUES(1,?1,?2,?3,NULL,NULL,NULL,?4,?5)");
        write.bind(1, event.ordinal);
        write.bind(2, event.rules);
        write.bind(3, int(event.command.id));
        write.bind(4, event.delta);
        write.bind(5, event.balance);
        check(!write.row(), "Unexpected staged event result");
        trial::detail::Statement revision(
            db, "UPDATE betim_owner SET revision=?1 WHERE singleton=1 AND revision=?2");
        revision.bind(1, event.ordinal);
        revision.bind(2, event.ordinal - 1);
        check(!revision.row() && trial::detail::scalar(db, "SELECT changes()") == 1,
              "No pending revision to interrupt");
    }
    check(flush(db.db.get()) == SQLITE_OK && !automatic(db.db.get()), "No open SQLite transaction to leave");
    // No destructors or COMMIT. This voluntarily exits only this helper.
    // It is a process interruption, not a simulation of a power failure.
    std::_Exit(childExit);
}

void interrupt(const migration::Ticket &ticket, const migration::Report &owner) {
    std::wstring exe(32768, L'\0');
    const DWORD size = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
    check(size && size < exe.size(), "Unknown test executable");
    exe.resize(size);
    auto command = L"\"" + exe + L"\" --c07-open-transaction";
    for (int word : ticket.key)
        command += L" " + std::to_wstring(word);
    command += L" " + std::wstring(owner.bandId.begin(), owner.bandId.end());
    STARTUPINFOW info{};
    info.cb = sizeof(info);
    PROCESS_INFORMATION child{};
    check(CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                         ticket.folder.c_str(), &info, &child) != FALSE,
          "Could not launch isolated helper");
    CloseHandle(child.hThread);
    const DWORD result = WaitForSingleObject(child.hProcess, INFINITE);
    DWORD code = 0;
    const bool read = GetExitCodeProcess(child.hProcess, &code) != FALSE;
    CloseHandle(child.hProcess);
    check(result == WAIT_OBJECT_0 && read && code == childExit,
          "Helper did not voluntarily leave its transaction");
}

// A new sibling in the fixture, never a journal found next to an existing
// database. Dispose of the isolated pair together only after all checks.
struct InterruptedSlot {
    const migration::Ticket &ticket;
    const fs::path file, journal;
    explicit InterruptedSlot(const migration::Ticket &owner)
        : ticket(owner), file(ticket.folder / L"slot-1.trial"), journal(file.native() + L"-journal") {
        migration::detail::validate(ticket);
        backup_detail::requireUnused(file);
    }
    ~InterruptedSlot() {
        try {
            migration::detail::validate(ticket);
            for (const auto &part : {file, journal})
                if (backup_detail::plainPath(part) && fs::is_regular_file(part) &&
                    fs::hard_link_count(part) == 1)
                    fs::remove(part);
        } catch (...) {
            // Do not follow a replaced path, and never remove anything else.
        }
    }
};

std::string refusal(auto action) {
    try {
        action();
    } catch (const std::runtime_error &error) {
        return error.what();
    }
    throw std::runtime_error("Opened a trial that still had a journal");
}

enum class Direct { Reopen, Run };

bool test(TrialFiles &files, Direct direct) {
    files.prepare(false);
    const auto proposed = arrival(files.open().initialize());
    const auto clean = files.open().append(0, proposed.events());
    same(clean, proposed);
    const auto control = bytes(files.target());
    InterruptedSlot slot(files.ticket);
    migration::Trial owner(files.ticket);
    owner.prepare(1);
    const auto report = owner.resume(1);
    check(report.events == files.report.events && report.bandId != files.report.bandId,
          "Expected a separate identity on the same synthetic chapter");
    {
        const trial::Ledger db(files.ticket, report);
        const auto trip = arrival(db.initialize());
        same(db.append(0, trip.events()), clean);
    }
    const auto original = bytes(slot.file);
    migration::detail::standalone(slot.file);
    interrupt(files.ticket, report);
    const auto interrupted = bytes(slot.file), journal = bytes(slot.journal);
    check(interrupted != original && journal.size() > 512,
          "Expected spilled SQLite pages and a real rollback journal");
    const auto preserved = [&] {
        check(bytes(slot.file) == interrupted && bytes(slot.journal) == journal,
              "A guarded reader consumed the journal or changed the interrupted database");
        check(bytes(files.target()) == control && bytes(files.seed) == files.v1 &&
                  bytes(files.input()) == files.copy,
              "A different slot or source was modified");
    };
    preserved();
    const auto blocked = refusal([&] { migration::detail::standalone(slot.file); });
    check(!blocked.empty() && refusal([&] { (void)owner.resume(1); }) == blocked,
          "Trial resumption failed for a reason other than the remaining journal");
    preserved();
    check(refusal([&] { (void)trial::Ledger(files.ticket, report).load(); }) == blocked,
          "Ledger did not reject the remaining journal before SQLite opened the target");
    preserved();
    // The clean slot must still be selectable while the pair is present.
    files.verify();
    same(files.open().load(), clean);
    preserved();
    const itinerary::Plan plan(files.report.events);
    check(owner.reopen(0) == files.report && owner.run(0, plan) == files.report,
          "A healthy slot could not be reopened or retried");
    preserved();

    // Exercise each direct entry point on an independent interrupted copy.
    // An automatic SQLite recovery would hide the journal from the next call.
    std::string reason;
    try {
        if (direct == Direct::Reopen)
            (void)owner.reopen(1);
        else
            (void)owner.run(1, plan);
    } catch (const std::runtime_error &error) {
        reason = error.what();
    }
    const bool sameFile = bytes(slot.file) == interrupted;
    const bool sameJournal = fs::is_regular_file(slot.journal) && bytes(slot.journal) == journal;
    std::cout << "Trial::" << (direct == Direct::Reopen ? "reopen" : "run")
              << (reason.empty()      ? " accepted"
                  : reason == blocked ? " blocked"
                                      : " different refusal")
              << ", target " << (sameFile ? "unchanged" : "changed") << ", journal "
              << (sameJournal ? "unchanged" : "changed or missing") << " (" << journal.size() << " bytes)\n";
    if (reason != blocked || !sameFile || !sameJournal)
        return false;
    preserved();
    same(files.open().load(), clean);
    preserved();
    return true;
}
} // namespace

int wmain(int argc, wchar_t **argv) try {
    if (argc != 1)
        helper(argc, argv);
    bool guarded = true;
    for (const auto direct : {Direct::Reopen, Direct::Run}) {
        TrialFiles files;
        const bool ok = test(files, direct);
        files.cleanup();
        check(!fs::exists(files.root), "Leaked trial files");
        guarded = guarded && ok;
    }
    check(guarded, "A direct entry point bypassed journal protection");
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}