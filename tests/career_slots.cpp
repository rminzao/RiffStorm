#include "../src/career/slots.h"
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
namespace fs = std::filesystem;
using namespace career;

void require(bool ok, const char *what) {
    if (!ok)
        throw std::runtime_error(what);
}

void reject(auto operation, const char *message) {
    try {
        operation();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error(message);
}

std::string bytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    require(bool(in), "Failed to read test file");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Fixture {
    const fs::path root = fs::current_path() / ("career-slots-" + std::to_string(GetCurrentProcessId()) +
                                                "-" + std::to_string(GetTickCount64()));
    const fs::path profile = root / "Perfil";
    const Slots slots{profile};
    Fixture() { require(fs::create_directory(root), "Existing test directory"); }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
    void cleanup() const {
        std::error_code ec;
        for (auto band : {"Banda3", "Banda2", ""}) {
            const auto dir = profile / band;
            for (auto name :
                 {"01-decisao.sqlite3", "02-garagem.sqlite3", "03-guitarra.sqlite3", "04-bar.sqlite3"})
                fs::remove(dir / "Backups" / name, ec);
            fs::remove(dir / "Backups", ec);
            fs::remove(dir / "carreira.sqlite3", ec);
            fs::remove(dir, ec);
        }
        fs::remove(root, ec);
    }
    ~Fixture() { cleanup(); }
};

void empty(const Fixture &f) {
    const auto &s = f.slots;
    static_assert(Slots::count == 3);
    require(s.path(0) == f.profile / "carreira.sqlite3" &&
                s.path(1) == f.profile / "Banda2" / "carreira.sqlite3" &&
                s.path(2) == f.profile / "Banda3" / "carreira.sqlite3",
            "Slot paths");
    for (int i = 0; i < Slots::count; ++i) {
        require(!s.exists(i) && !s.preview(i) && !s.hasBackup(i) && s.load(i) == State{} && !s.checkpoint(i),
                "Empty slot");
        reject([&] { s.restore(i); }, "Missing snapshot restored");
    }
    reject([&] { s.path(-1); }, "Negative slot");
    reject([&] { s.load(3); }, "Out-of-range slot");
    require(!fs::exists(f.profile), "Inspection created files");
}

void isolation(const Fixture &f) {
    const Slots &s = f.slots;
    const auto snapshots = f.profile / "Backups";
    auto save = [&](const char *name) {
        require(s.checkpoint(0), "Missing milestone");
        const auto snapshot = snapshots / name;
        const auto copy = bytes(snapshot);
        require(!s.checkpoint(0) && bytes(snapshot) == copy, "Rewriting a checkpoint");
        require(s.hasBackup(0) && s.preview(0) == s.load(0), "Missing valid checkpoint");
    };
    Store(s.path(0)).load();
    require(!s.checkpoint(0) && !fs::exists(snapshots), "Initial file checkpointed");
    const auto decision = Store(s.path(0)).choose(Choice::Rehearse);
    save("01-decisao.sqlite3");
    const auto other = Store(s.path(1)).choose(Choice::Promote);
    require(s.checkpoint(1) && s.load(0) == decision && s.load(1) == other && !s.exists(2), "Band isolation");
    const auto garage = Store(s.path(0)).finish(Stage::Garage, 80, false);
    save("02-garagem.sqlite3");
    const auto upgrade = Store(s.path(0)).upgrade();
    save("03-guitarra.sqlite3");
    const auto done = Store(s.path(0)).finish(Stage::Club, 90, false);
    save("04-bar.sqlite3");
    require(done.cash == 629 && s.load(1) == other, "Cross-slot cash");
    reject([&] { s.restore(0); }, "Overwrote healthy primary");
    require(fs::remove(s.path(0)) && !s.exists(0) && s.load(0) == State{} && !s.exists(0),
            "Inspection restored automatically");
    require(s.preview(0) == done && !s.exists(0) && !s.checkpoint(0) && !s.exists(0),
            "Preview created a primary");
    require(s.restore(0) == done && s.load(0) == done && !s.checkpoint(0), "Latest valid milestone");
    require(Store(s.path(0)).finish(Stage::Club, 90, false) == done, "Replay paid twice");
    require(fs::remove(s.path(0)), "Remove restored fixture");
    const auto last = snapshots / "04-bar.sqlite3";
    fs::resize_file(last, 33);
    const auto truncated = bytes(last);
    require(s.preview(0) == upgrade && !s.exists(0), "Preview did not skip truncated backup");
    reject([&] { s.restore(0, done); }, "Restored an older checkpoint without a new confirmation");
    require(!s.exists(0) && bytes(last) == truncated, "Lost newer checkpoint on rejected restore");
    require(s.restore(0, upgrade) == upgrade && bytes(last) == truncated,
            "Did not skip damaged latest checkpoint");
    require(fs::remove(s.path(0)), "Remove upgraded fixture");
    sqlite::Database(snapshots / "03-guitarra.sqlite3").exec("PRAGMA user_version=77");
    require(s.preview(0) == garage && !s.exists(0), "Preview did not skip future backup");
    require(s.restore(0) == garage, "Did not skip future checkpoint");
    require(fs::remove(s.path(1)) && s.restore(1) == other && !s.hasBackup(2), "Restored wrong band");
}

void damagedCheckpoint(const Fixture &f) {
    const auto &s = f.slots;
    const auto primary = s.path(2);
    const auto state = Store(primary).choose(Choice::Promote);
    const auto before = bytes(primary);
    const auto folder = primary.parent_path() / "Backups";
    const auto file = folder / "01-decisao.sqlite3";
    std::ofstream(folder, std::ios::binary) << "blocked";
    reject([&] { s.checkpoint(2); }, "Silently accepted a blocked directory");
    require(bytes(folder) == "blocked" && bytes(primary) == before, "Blocked path changed files");
    require(fs::remove(folder) && fs::create_directory(folder), "Unblock fixture");
    std::ofstream(file, std::ios::binary) << "bad copy";
    reject([&] { s.checkpoint(2); }, "Accepted invalid copy");
    require(!s.preview(2) && bytes(file) == "bad copy" && bytes(primary) == before,
            "Invalid copy changed data");
    require(fs::remove(file), "Remove invalid fixture");
    Store(file).choose(Choice::Rehearse);
    const auto other = bytes(file);
    reject([&] { s.checkpoint(2); }, "Accepted a different decision in the same milestone");
    require(bytes(file) == other && bytes(primary) == before, "Different history overwritten");
    require(fs::remove(file) && s.checkpoint(2), "Failed to retry after unblocking");
    const auto verified = bytes(file);
    {
        sqlite::Database db(file);
        sqlite::Transaction writer(db);
        db.exec("INSERT INTO career_event(kind,value) VALUES(2,100)");
        require(s.preview(2) == state && !s.checkpoint(2),
                "Preview needs a writer or read uncommitted changes");
    }
    require(bytes(file) == verified && bytes(primary) == before, "Preview modified a file");
    require(fs::remove(primary), "Remove temporary primary");
    require(s.preview(2) == state && !s.exists(2), "Preview restored without permission");
    fs::resize_file(file, 0);
    require(!s.hasBackup(2), "Invalid files counted as usable");
    reject([&] { s.preview(2); }, "Invalid copy presented as a vacant slot");
    reject([&] { s.restore(2, state); }, "Confirmed an invalidated preview");
    reject([&] { s.restore(2); }, "Empty copy restored");
    require(!s.exists(2) && !fs::file_size(file), "Empty backup or missing primary modified");
}

void protectedPrimary(const Fixture &f) {
    const Slots &s = f.slots;
    const auto original = s.path(1);
    sqlite::Database(original).exec("PRAGMA user_version=77");
    const auto future = bytes(original);
    reject([&] { s.load(1); }, "Future primary accepted");
    reject([&] { s.checkpoint(1); }, "Checkpointed incompatible primary");
    reject([&] { s.restore(1); }, "Overwrote future primary");
    require(bytes(original) == future, "Future primary changed");
    fs::resize_file(original, 0);
    reject([&] { s.load(1); }, "Initialized truncated primary");
    reject([&] { s.restore(1); }, "Overwrote broken primary");
    require(bytes(original).empty(), "Truncated primary changed");
    const auto orphan = s.path(2).native() + L"-shm";
    fs::create_directories(s.path(2).parent_path());
    std::ofstream(fs::path(orphan), std::ios::binary) << "keep";
    reject([&] { s.load(2); }, "Ignored orphaned transaction file");
    require(bytes(orphan) == "keep" && fs::remove(orphan), "Changed orphaned transaction file");
}
void linkedSlots(const Fixture &f) {
    const auto &s = f.slots;
    const auto primary = s.path(2);
    const auto alias = primary.parent_path() / "Backups";
    const auto target = f.profile / "Backups";
    const auto old = bytes(target / "01-decisao.sqlite3");
    require(fs::remove(alias / "01-decisao.sqlite3") && fs::remove(alias), "Remove empty checkpoint fixture");
    if (CreateSymbolicLinkW(alias.c_str(), target.c_str(),
                            SYMBOLIC_LINK_FLAG_DIRECTORY | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)) {
        struct RemoveAlias {
            const fs::path &path;
            ~RemoveAlias() { RemoveDirectoryW(path.c_str()); }
        } unlink{alias};
        reject([&] { s.preview(2); }, "Preview followed another band's folder");
        reject([&] { s.restore(2); }, "Restore followed another band's folder");
        require(!fs::exists(primary), "Created primary through a link");
        Store(primary).choose(Choice::Rehearse);
        reject([&] { s.checkpoint(2); }, "Checkpoint followed another band's folder");
        require(fs::remove(primary), "Remove fixture primary");
    } else {
        std::cout << "Directory links unavailable, Windows error " << GetLastError() << '\n';
    }
    const auto first = s.path(0);
    const auto source = bytes(first);
    if (CreateSymbolicLinkW(primary.c_str(), first.c_str(), SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE)) {
        struct RemoveLink {
            const fs::path &path;
            ~RemoveLink() { DeleteFileW(path.c_str()); }
        } unlink{primary};
        reject([&] { s.path(2); }, "Returned writable primary via link");
        reject([&] { s.load(2); }, "Loaded another band via link");
        reject([&] { s.checkpoint(2); }, "Saved another band via link");
        reject([&] { s.restore(2); }, "Restored into a linked slot");
    } else {
        std::cout << "File links unavailable, Windows error " << GetLastError() << '\n';
    }
    require(bytes(first) == source && bytes(target / "01-decisao.sqlite3") == old,
            "Another band's data changed");
}
void changedAfterPreview(const Fixture &f) {
    const auto &s = f.slots;
    const auto primary = s.path(2);
    const auto file = primary.parent_path() / "Backups" / "01-decisao.sqlite3";
    const auto rehearsal = Store(primary).choose(Choice::Rehearse);
    require(s.checkpoint(2) && fs::remove(primary), "Prepare confirmation test");
    const auto shown = s.preview(2).value();
    require(shown == rehearsal, "Initial preview");
    sqlite::Database(file, sqlite::Open::Existing).exec("UPDATE career_event SET value=2 WHERE kind=1");
    const auto replacement = bytes(file);
    reject([&] { s.restore(2, shown); }, "Confirmed a different choice at the same milestone");
    require(!s.exists(2) && bytes(file) == replacement, "Rejected preview changed the source or destination");
    const auto confirmed = s.preview(2).value();
    require(confirmed.choice == Choice::Promote && s.restore(2, confirmed) == confirmed,
            "Fresh confirmation failed");
    const auto restored = bytes(primary);
    reject([&] { s.restore(2, confirmed); }, "Confirmed restore overwrote an existing primary");
    require(bytes(primary) == restored && bytes(file) == replacement, "Duplicate restore changed files");
}
} // namespace

int main() {
    try {
        Fixture f;
        empty(f);
        isolation(f);
        protectedPrimary(f);
        damagedCheckpoint(f);
        linkedSlots(f);
        changedAfterPreview(f);
        f.cleanup();
        require(!fs::exists(f.root), "Temporary files left behind");
        std::cout << "Career slots OK: preview, blocked paths, isolated bands, recovery and replay\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
