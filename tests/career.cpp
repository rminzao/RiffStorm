#include "../src/career/store.h"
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

void expectFailure(auto attempt, const char *message) {
    try {
        attempt();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error(message);
}

void rehearsal(const fs::path &file) {
    State upgraded;
    {
        Store db(file);
        Store second(file);
        require(db.load() == State{}, "New band");
        require(db.finish(Stage::Club, 100, false) == State{}, "Skipped first gig");
        expectFailure([&] { db.choose(Choice::None); }, "Empty choice");
        const auto garage = db.choose(Choice::Rehearse);
        require(garage == State{Stage::Garage, Choice::Rehearse, 0, 0, 65, 1, 0, 0}, "Rehearse");
        require(second.choose(Choice::Promote) == garage, "Changed earlier decision");
        require(db.finish(Stage::Garage, 95, true) == garage, "Lost gig paid");
        expectFailure([&] { db.finish(Stage::Garage, 101, false); }, "Invalid upper accuracy");
        expectFailure([&] { db.finish(Stage::Garage, -1, false); }, "Invalid lower accuracy");
        expectFailure([&] { db.finish(Stage::Decision, 80, false); }, "Invalid gig");
        require(db.load() == garage, "Rejected action changed band");
        const auto club = db.finish(Stage::Garage, 80, false);
        require(club == State{Stage::Club, Choice::Rehearse, 180, 13, 70, 1, 180, 80}, "Garage reward");
        require(second.finish(Stage::Garage, 100, false) == club, "Second process got paid twice");
        require(canUpgrade(club), "Missing upgrade");
        upgraded = second.upgrade();
        require(upgraded == State{Stage::Club, Choice::Rehearse, 30, 13, 70, 2, 180, 80}, "Upgrade");
        require(!canUpgrade(upgraded) && db.upgrade() == upgraded, "Charged twice");
    }
    {
        Store db(file);
        require(db.load() == upgraded, "Upgrade lost after reopen");
        require(db.finish(Stage::Club, 19, true) == upgraded, "Lost gig erased progress");
        require(payout(upgraded, 90) == 599, "Preview used post-show stats");
        const auto result = db.finish(Stage::Club, 90, false);
        require(result == State{Stage::Complete, Choice::Rehearse, 629, 32, 75, 2, 599, 90}, "Club reward");
        require(db.upgrade() == result, "Bought guitar after final gig");
    }
    Store after(file);
    const auto result = after.load();
    require(result.stage == Stage::Complete && result.cash == 629, "Final save lost");
    require(after.finish(Stage::Garage, 80, false) == result &&
                after.finish(Stage::Club, 90, false) == result,
            "Replay paid twice after reopen");
}

void promotion(const fs::path &file) {
    Store db(file);
    const auto garage = db.choose(Choice::Promote);
    require(garage == State{Stage::Garage, Choice::Promote, 0, 12, 45, 1, 0, 0}, "Promote");
    require(payout(garage, 80) == 205, "Promotion bonus");
    const auto club = db.finish(Stage::Garage, 24, false);
    require(club == State{Stage::Club, Choice::Promote, 149, 19, 40, 1, 149, 24}, "Low accuracy");
    require(!canUpgrade(club) && db.upgrade() == club, "Insufficient funds");
    const auto end = db.finish(Stage::Club, 50, false);
    require(end == State{Stage::Complete, Choice::Promote, 506, 29, 40, 1, 357, 50}, "Base guitar");
}

std::string bytes(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    require(bool(in), "Read save bytes");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void futureVersion(const fs::path &file) {
    Store(file).choose(Choice::Promote);
    sqlite::Database(file).exec("PRAGMA user_version=77");
    const auto before = bytes(file);
    expectFailure([&] { Store db(file); }, "Future schema accepted");
    require(!before.empty() && bytes(file) == before, "Future save was modified");
}

void malformed(const fs::path &file) {
    Store(file).choose(Choice::Rehearse);
    sqlite::Database(file).exec("INSERT INTO career_event(kind,value) VALUES(3,150)");
    const auto before = bytes(file);
    expectFailure([&] { Store db(file); }, "Impossible upgrade accepted");
    require(!before.empty() && bytes(file) == before, "Malformed save was modified");
}

void interruptedWrite(const fs::path &file) {
    Store db(file);
    const auto garage = db.choose(Choice::Promote);
    sqlite::Database(file).exec("CREATE TRIGGER interrupt AFTER INSERT ON career_event "
                                "BEGIN SELECT RAISE(FAIL,'interrupt'); END");
    expectFailure([&] { db.finish(Stage::Garage, 25, false); }, "Injected write failure ignored");
    require(db.load() == garage, "Uncommitted reward survived rollback");
    sqlite::Database(file).exec("DROP TRIGGER interrupt");
    require(db.finish(Stage::Garage, 25, false).cash == 150 && db.upgrade().cash == 0, "Retry exact price");
}

void isolated(auto test) {
    // Only remove this test's own file, after the last Store has gone out of scope.
    const auto dir = fs::current_path() / ("career-test-" + std::to_string(GetCurrentProcessId()) + "-" +
                                           std::to_string(GetTickCount64()));
    require(fs::create_directory(dir), "Temporary directory already exists");
    const auto file = dir / L"Garagem São Paulo.sqlite3";
    try {
        test(file);
    } catch (...) {
        std::error_code ec;
        fs::remove(file, ec);
        fs::remove(dir, ec);
        throw;
    }
    require(fs::remove(file) && fs::remove(dir), "Temporary save still in use");
}
} // namespace

int main() {
    try {
        isolated(rehearsal);
        isolated(promotion);
        isolated(futureVersion);
        isolated(malformed);
        isolated(interruptedWrite);
        std::cout << "Career OK: both routes, reload, idempotence, rollback, preserved saves\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
