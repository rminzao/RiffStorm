#include "../src/career/store.h"
#include <array>
#include <barrier>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <thread>

namespace {
namespace fs = std::filesystem;
using namespace career;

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

std::string bytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    require(bool(in), "Cannot inspect fixture");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct Fixture {
    const fs::path root = fs::current_path() / ("career-existing-" + std::to_string(GetCurrentProcessId()) +
                                                "-" + std::to_string(GetTickCount64()));
    const fs::path file = root / L"São João" / L"carreira.sqlite3";
    const fs::path second = root / L"outra.sqlite3";
    Fixture() { require(fs::create_directory(root), "Fixture path already in use"); }
    Fixture(const Fixture &) = delete;
    Fixture &operator=(const Fixture &) = delete;
    void cleanup() const {
        std::error_code ec;
        fs::remove(file, ec);
        fs::remove(file.parent_path(), ec);
        fs::remove(second, ec);
        fs::remove(root, ec);
    }
    ~Fixture() { cleanup(); }
};

void isolated(auto operation) {
    Fixture f;
    operation(f);
    f.cleanup();
    require(!fs::exists(f.root), "Fixture or database handle left behind");
}

void missing(const Fixture &f) {
    reject([&] { Store(f.file, State{}).choose(Choice::Rehearse); }, "Expected state created a new profile");
    require(!fs::exists(f.file.parent_path()), "Missing parent directory was created");
    const auto garage = Store(f.file).choose(Choice::Rehearse);
    require(fs::remove(f.file), "Cannot simulate missing database");
    auto settle = [&] { Store(f.file, garage).finish(Stage::Garage, 80, false); };
    reject(settle, "Paid a show after save disappeared");
    require(!fs::exists(f.file), "Recreated a missing save");
    std::ofstream(f.file, std::ios::binary).close();
    reject(settle, "Initialized an empty save");
    require(fs::file_size(f.file) == 0, "Empty save was changed");
    require(fs::remove(f.file), "Remove empty fixture");
    Store(f.file).choose(Choice::Rehearse);
    const auto club = Store(f.file, garage).finish(Stage::Garage, 80, false);
    require(fs::remove(f.file), "Remove upgrade fixture");
    reject([&] { Store(f.file, club).upgrade(); }, "Bought equipment after save disappeared");
    require(!fs::exists(f.file), "Upgrade recreated a missing save");
}

void replay(const Fixture &f) {
    const State empty = Store(f.file).load();
    const auto garage = Store(f.file, empty).choose(Choice::Rehearse);
    require(Store(f.file, empty).choose(Choice::Rehearse) == garage, "Decision retry");
    reject([&] { Store(f.file, empty).choose(Choice::Promote); }, "Replaced a decision");
    require(Store(f.file, garage).finish(Stage::Garage, 90, true) == garage, "Reward on loss");
    const auto club = Store(f.file, garage).finish(Stage::Garage, 80, false);
    const auto saved = bytes(f.file);
    require(club.cash == 180 && Store(f.file, garage).finish(Stage::Garage, 80, false) == club,
            "Garage retry");
    reject([&] { Store(f.file, garage).finish(Stage::Garage, 81, false); }, "Changed a paid result");
    reject([&] { Store(f.file, garage).finish(Stage::Club, 90, false); }, "Skipped expected stage");
    require(bytes(f.file) == saved, "Retry changed paid event");
    const auto upgraded = Store(f.file, club).upgrade();
    require(upgraded.cash == 30 && Store(f.file, club).upgrade() == upgraded, "Charged twice");
    reject([&] { Store(f.file, club).finish(Stage::Club, 90, false); }, "Ignored changed equipment");
    const auto done = Store(f.file, upgraded).finish(Stage::Club, 90, false);
    require(done.cash == 629 && Store(f.file, upgraded).finish(Stage::Club, 90, false) == done, "Club retry");
    reject([&] { Store(f.file, garage).finish(Stage::Garage, 80, false); }, "Accepted superseded reward");
    require(Store(f.file).load() == done, "Final state lost on reopen");
}

void wrongBand(const Fixture &f) {
    const auto a = Store(f.file).choose(Choice::Rehearse);
    const auto b = Store(f.second).choose(Choice::Promote);
    const auto before = bytes(f.second);
    reject([&] { Store(f.second, a).finish(Stage::Garage, 95, false); }, "Paid a different band");
    require(bytes(f.second) == before && Store(f.second).load() == b, "Changed the other band");
    require(Store(f.file).load() == a, "Changed the first band");
}

// Both connections observe the same starting state before the barrier. Exercise
// the transaction's comparison against the latest committed row, in either order.
void concurrent(const Fixture &f, bool sameResult) {
    const auto before = Store(f.file).choose(Choice::Rehearse);
    Store first(f.file, before), second(f.file, before);
    const std::array<int, 2> accuracy{80, sameResult ? 80 : 91};
    std::array<std::optional<State>, 2> results{};
    std::array<std::exception_ptr, 2> errors{};
    std::barrier gate(2);
    auto run = [&](int index, Store &connection) {
        gate.arrive_and_wait();
        try {
            results[index] = connection.finish(Stage::Garage, accuracy[index], false);
        } catch (...) {
            errors[index] = std::current_exception();
        }
    };
    {
        std::jthread worker([&] { run(0, first); });
        run(1, second);
    }
    const auto actual = Store(f.file).load();
    require(actual.stage == Stage::Club && actual.cash == 100 + actual.lastAccuracy,
            "Wrong concurrent payout");
    for (int i = 0; i < 2; ++i) {
        if (actual.lastAccuracy == accuracy[i]) {
            if (errors[i])
                std::rethrow_exception(errors[i]);
            require(results[i] == actual, "Duplicate confirmation did not return committed state");
        } else {
            require(!results[i] && errors[i], "Stale payment accepted");
            reject([&] { Store(f.file, before).finish(Stage::Garage, accuracy[i], false); },
                   "Stale retry accepted");
        }
    }
    sqlite::Database db(f.file, sqlite::Open::Existing);
    require(sqlite::scalar(db, "SELECT count(*) FROM career_event") == 2, "Unexpected event count");
}
} // namespace

int main() {
    try {
        isolated(missing);
        isolated(replay);
        isolated(wrongBand);
        for (bool same : {true, false})
            isolated([&](const Fixture &f) { concurrent(f, same); });
        std::cout << "Career existing OK: missing, empty, retries, wrong band and concurrent payouts\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
