#include "../src/career/legacy.h"
#include <fstream>
#include <iostream>
#include <iterator>

namespace {
namespace fs = std::filesystem;
using namespace career;
using enum v1::Event;

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

std::string bytes(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    require(bool(in), "Cannot inspect fixture");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Fixture {
    const fs::path root = fs::current_path() / ("career-legacy-" + std::to_string(GetCurrentProcessId()) +
                                                "-" + std::to_string(GetTickCount64()));
    const fs::path file = root / L"Banda de Contagem" / L"São João.sqlite3";
    Fixture() { require(fs::create_directory(root), "Fixture already exists"); }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
    void cleanup() const {
        std::error_code ec;
        fs::remove(file, ec);
        fs::remove(file.parent_path(), ec);
        fs::remove(root, ec);
    }
    ~Fixture() { cleanup(); }
};

void isolated(auto test) {
    Fixture f;
    test(f.file);
    f.cleanup();
    require(!fs::exists(f.root), "Temporary database left behind");
}

void reject(const fs::path &file, const char *message) {
    const bool exists = fs::exists(file);
    const auto before = exists ? bytes(file) : std::string{};
    try {
        (void)legacy::read(file);
    } catch (const std::exception &) {
        require(exists ? before == bytes(file) : !fs::exists(file), "Rejected file changed");
        return;
    }
    throw std::runtime_error(message);
}

void invalid(const fs::path &file) {
    reject(file, "Missing source accepted");
    require(!fs::exists(file.parent_path()), "Read created a parent folder");
    Store(file).choose(Choice::Rehearse);
    sqlite::Database(file).exec("PRAGMA user_version=99");
    reject(file, "Accepted future version");
    sqlite::Database(file).exec("PRAGMA user_version=1; PRAGMA application_id=1");
    reject(file, "Accepted another application");
    sqlite::Database(file).exec("PRAGMA application_id=0x52494646; INSERT INTO career_event VALUES(3,150)");
    reject(file, "Exposed partial history after impossible upgrade");
    fs::resize_file(file, 103);
    reject(file, "Truncated file accepted");
    fs::resize_file(file, 0);
    reject(file, "Empty file initialized as a career");
}

void fourMilestones(const fs::path &file) {
    const std::array<itinerary::Record, 4> events{{{Decision, 1}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    constexpr std::array<int, 4> changes{0, 180, -150, 599};
    constexpr std::array<int, 4> balances{0, 180, 30, 629};
    auto verify = [&](const State &expected, std::size_t count) {
        const auto original = bytes(file);
        const auto plan = legacy::read(file);
        const auto entries = plan.milestones();
        require(plan.chapter() == expected && entries.size() == count,
                "Projected chapter differs from database");
        int net = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const auto &m = entries[i];
            require(m.record == events[i] && m.cashChange == changes[i] && m.balance == balances[i],
                    "Wrong event or milestone cash");
            net += m.cashChange;
        }
        require(net == expected.cash && net == plan.balance() && !plan.transport(),
                "Cash or choice invented");
        require(!plan.preview(itinerary::Transport::Van) == (count < 4), "Transport shown at wrong stage");
        require(original == bytes(file), "Projection changed original");
    };
    verify(Store(file).load(), 0);
    verify(Store(file).choose(Choice::Rehearse), 1);
    verify(Store(file).finish(Stage::Garage, 80, false), 2);
    verify(Store(file).upgrade(), 3);
    verify(Store(file).finish(Stage::Club, 90, false), 4);

    // Deny any new write handle, while leaving the file attributes untouched.
    const auto original = bytes(file);
    HANDLE locked =
        CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    require(locked != INVALID_HANDLE_VALUE, "Cannot guard fixture against writers");
    struct Close {
        HANDLE handle;
        ~Close() { CloseHandle(handle); }
    } guard{locked};
    const auto plan = legacy::read(file);
    require(plan.balance() == 629 && plan.choose(itinerary::Transport::Van).balance() == 569 &&
                plan.choose(itinerary::Transport::LeaveWithBeto).balance() == 629 && original == bytes(file),
            "Failed under read-only sharing");
}

void alternate(const fs::path &file) {
    Store band(file);
    band.choose(Choice::Promote);
    band.finish(Stage::Garage, 24, false);
    const auto state = band.finish(Stage::Club, 50, false);
    const auto original = bytes(file);
    const auto plan = legacy::read(file);
    require(plan.milestones().size() == 3 && plan.milestones().back().record.kind == Club &&
                plan.chapter() == state && plan.chapter().guitar == 1 && plan.balance() == 506,
            "Fabricated upgrade");
    require(original == bytes(file), "Alternate path changed");
}

void snapshot(const fs::path &file) {
    sqlite::Database writer(file);
    writer.exec("PRAGMA journal_mode=WAL; PRAGMA wal_autocheckpoint=0");
    Store band(file);
    band.choose(Choice::Rehearse);
    const auto garage = band.finish(Stage::Garage, 80, false);
    const fs::path wal = file.native() + L"-wal";
    require(fs::file_size(wal) > 0, "WAL fixture inactive");

    // Force a committed change on a separate connection between event visits.
    // The ongoing read must see the old two-event state, and the next read all three.
    int visited = 0;
    const auto read = backup_detail::inspect(file, [&](v1::Event kind, int) {
        ++visited;
        if (kind == Decision)
            writer.exec("INSERT INTO career_event VALUES(3,150)");
    });
    require(read == garage && visited == 2, "One inspection mixed two database revisions");
    const auto data = bytes(file), log = bytes(wal);
    {
        sqlite::Transaction pending(writer);
        writer.exec("INSERT INTO career_event VALUES(4,90)");
        const auto plan = legacy::read(file);
        require(plan.milestones().size() == 3 && plan.balance() == 30 && plan.chapter().guitar == 2,
                "Missed committed WAL or included an uncommitted payment");
    }
    require(bytes(file) == data && bytes(wal) == log, "Read modified database or transaction log");
}
} // namespace

int main() {
    try {
        isolated(invalid);
        isolated(fourMilestones);
        isolated(alternate);
        isolated(snapshot);
        std::cout << "Legacy OK: exact milestones, read-only, snapshot consistency and rejected inputs\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
