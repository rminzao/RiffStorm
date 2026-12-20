#include "../src/career/backup.h"
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
using namespace career;
namespace fs = std::filesystem;

void require(bool condition, const char *message) {
    if (!condition)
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
    require(bool(in), "Unable to read test save");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Never read a player profile. Each run exclusively creates its own fixture
// inside the test working directory and deletes only its own named files.
struct Fixture {
    const fs::path root = fs::current_path() / ("career-backup-" + std::to_string(GetCurrentProcessId()) +
                                                "-" + std::to_string(GetTickCount64()));
    const fs::path original = root / "Perfil" / L"São Paulo.sqlite3";
    const fs::path backup = root / "Perfil" / "Backups" / L"Ensaio 01.sqlite3";
    const fs::path restored = root / "Destino" / L"Carreira.sqlite3";

    Fixture() { require(fs::create_directory(root), "Fixture already exists"); }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
    void cleanup() const {
        std::error_code ec;
        for (const auto *file : {&restored, &backup, &original}) {
            fs::remove(*file, ec);
            fs::remove(file->parent_path(), ec);
        }
        fs::remove(root, ec);
    }
    ~Fixture() { cleanup(); }
};

void isolated(auto operation) {
    Fixture files;
    operation(files);
    files.cleanup();
    require(!fs::exists(files.root), "Backup left test or staging files behind");
}

void roundTrip(const Fixture &f) {
    Store live(f.original);
    auto checkpoint = [&](const State &state) {
        const auto source = bytes(f.original);
        require(createBackup(f.original, f.backup) == state, "Created snapshot has wrong state");
        const auto snapshot = bytes(f.backup);
        require(restoreBackup(f.backup, f.restored) == state, "Restored state differs");
        require(Store(f.restored).load() == state, "Reopen lost restored state");
        require(snapshot == bytes(f.backup) && source == bytes(f.original), "Changed source on copy");
        require(fs::remove(f.restored) && fs::remove(f.backup), "Database still in use");
    };
    checkpoint(live.choose(Choice::Rehearse));
    checkpoint(live.finish(Stage::Garage, 80, false));
    checkpoint(live.upgrade());
    checkpoint(live.finish(Stage::Club, 90, false));
    require(live.load() == State{Stage::Complete, Choice::Rehearse, 629, 32, 75, 2, 599, 90},
            "Live save changed");
}

void liveWal(const Fixture &f) {
    sqlite::Database writer(f.original);
    writer.exec("PRAGMA journal_mode=WAL; PRAGMA wal_autocheckpoint=0");
    Store live(f.original);
    const auto state = live.choose(Choice::Promote);
    const fs::path wal = f.original.native() + L"-wal";
    require(fs::file_size(wal) > 0, "WAL fixture not active");
    const auto original = bytes(f.original), log = bytes(wal);
    {
        sqlite::Transaction pending(writer);
        writer.exec("INSERT INTO career_event(kind,value) VALUES(2,100)");
        require(createBackup(f.original, f.backup) == state,
                "Snapshot lost WAL or included uncommitted data");
    }
    require(bytes(f.original) == original && bytes(wal) == log, "Modified live database or WAL");
    require(restoreBackup(f.backup, f.restored) == state && Store(f.restored).load() == state, "WAL restore");
}

void collisions(const Fixture &f) {
    reject([&] { createBackup(f.original, f.backup); }, "Created missing source");
    reject([&] { restoreBackup(f.backup, f.restored); }, "Restored missing backup");
    require(!fs::exists(f.original) && !fs::exists(f.backup) && !fs::exists(f.restored),
            "Missing source materialized");
    Store(f.original).choose(Choice::Rehearse);
    Store(f.backup).choose(Choice::Promote);
    const auto a = bytes(f.original), b = bytes(f.backup);
    reject([&] { createBackup(f.original, f.backup); }, "Overwrote backup");
    reject([&] { restoreBackup(f.backup, f.original); }, "Overwrote save");
    reject([&] { createBackup(f.original, f.original); }, "Copied onto self");
    require(a == bytes(f.original) && b == bytes(f.backup), "Existing file changed");
}

void changedBeforePublication(const Fixture &f) {
    const State displayed = Store(f.original).choose(Choice::Rehearse);
    const State changed = Store(f.backup).choose(Choice::Promote);
    const auto original = bytes(f.original), replacement = bytes(f.backup);
    // Exercise the final guard directly. This path does not call Slots::latest.
    reject([&] { restoreBackup(f.backup, f.restored, displayed); }, "Staged another band's history");
    require(!fs::exists(f.restored) && fs::is_empty(f.restored.parent_path()),
            "Published or leaked staged file");
    require(original == bytes(f.original) && replacement == bytes(f.backup),
            "Stale confirmation changed a file");
    require(restoreBackup(f.backup, f.restored, changed) == changed, "New confirmation failed");
    require(Store(f.restored, changed).load() == changed, "Restored state differs from confirmation");
}

void protectedPaths(const Fixture &f) {
    Store(f.original).choose(Choice::Promote);
    const auto before = bytes(f.original);
    fs::create_directories(f.backup.parent_path());
    for (const auto suffix : {L"-journal", L"-wal", L"-shm"}) {
        const fs::path orphan = f.backup.native() + suffix;
        std::ofstream(orphan, std::ios::binary) << "keep";
        reject([&] { createBackup(f.original, f.backup); }, "Orphaned sidecar ignored");
        require(!fs::exists(f.backup) && bytes(orphan) == "keep", "Touched orphan");
        require(fs::remove(orphan), "Remove fixture sidecar");
    }
    // Do not request privileges or change Developer Mode. Exercise native links
    // only when this Windows account already has permission to create them.
    const auto alias = f.root / "Alias";
    if (CreateSymbolicLinkW(alias.c_str(), f.original.parent_path().c_str(),
                            SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)) {
        reject([&] { createBackup(alias / f.original.filename(), f.backup); }, "Followed source junction");
        reject([&] { createBackup(f.original, alias / "new" / "bad.sqlite3"); },
               "Followed destination junction");
        require(!fs::exists(f.original.parent_path() / "new"), "Created directory through a link");
        require(RemoveDirectoryW(alias.c_str()) != FALSE, "Remove fixture directory link");
    } else {
        std::cout << "Directory symlink test skipped, Windows error " << GetLastError() << '\n';
    }
    const fs::path missing = f.root / "missing";
    for (const auto suffix : {L"", L"-journal", L"-wal", L"-shm"}) {
        const fs::path dangling = f.backup.native() + suffix;
        if (!CreateSymbolicLinkW(dangling.c_str(), missing.c_str(),
                                 SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)) {
            std::cout << "File symlink tests skipped, Windows error " << GetLastError() << '\n';
            break;
        }
        reject([&] { createBackup(f.original, f.backup); }, "Followed dangling destination link");
        require(!fs::exists(missing), "Materialized dangling link");
        require(DeleteFileW(dangling.c_str()) != FALSE, "Remove fixture file link");
    }
    for (const auto suffix : {L"-journal", L"-wal", L"-shm"}) {
        const fs::path dangling = f.original.native() + suffix;
        if (!CreateSymbolicLinkW(dangling.c_str(), missing.c_str(),
                                 SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))
            break;
        reject([&] { createBackup(f.original, f.backup); }, "Ignored dangling source sidecar");
        require(DeleteFileW(dangling.c_str()) != FALSE, "Remove source sidecar link");
        require(!fs::exists(missing) && !fs::exists(f.backup), "Followed source sidecar link");
    }
    require(bytes(f.original) == before, "Source changed on rejected link");
}

void damaged(const Fixture &f) {
    Store(f.original).choose(Choice::Rehearse);
    const auto source = bytes(f.original);
    createBackup(f.original, f.backup);
    auto refuses = [&](const char *message) {
        const auto data = bytes(f.backup);
        reject([&] { restoreBackup(f.backup, f.restored); }, message);
        reject([&] { createBackup(f.backup, f.restored); }, message);
        require(source == bytes(f.original) && data == bytes(f.backup), "Modified source on failure");
        require(!fs::exists(f.restored), "Exposed invalid destination");
    };
    sqlite::Database(f.backup).exec("PRAGMA user_version=77");
    refuses("Accepted future version");
    sqlite::Database(f.backup).exec("PRAGMA user_version=1; PRAGMA application_id=42");
    refuses("Accepted foreign application");
    sqlite::Database(f.backup).exec(
        "PRAGMA application_id=0x52494646; INSERT INTO career_event VALUES(3,150)");
    refuses("Accepted invalid chapter events");
    fs::resize_file(f.backup, 103);
    refuses("Accepted truncated database");
    fs::resize_file(f.backup, 0);
    refuses("Initialized empty source as a save");
}
} // namespace

int main() {
    try {
        isolated(roundTrip);
        isolated(liveWal);
        isolated(collisions);
        isolated(changedBeforePublication);
        isolated(protectedPaths);
        isolated(damaged);
        std::cout
            << "Career backup OK: four checkpoints, WAL, recovery, collisions, invalid and future files\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
