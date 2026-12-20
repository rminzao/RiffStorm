#pragma once
#include "../src/career/betim_trial.h"
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>

// Disposable fixtures below the native test's own working directory.
// Only remove the known files created by this instance.
namespace betim_fixture {
namespace fs = std::filesystem;
namespace migration = career::migration;
namespace trial = career::betim::trial;
using career::Choice;
using career::createBackup;
using career::Stage;
using career::Store;

inline void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

template <class Error> void rejects(auto work) {
    try {
        work();
    } catch (const Error &) {
        return;
    }
    throw std::runtime_error("Expected transaction refusal");
}

inline std::string bytes(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    check(bool(in), "Missing trial file");
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

struct TrialFiles {
    const fs::path root = fs::current_path() / ("betim-test-" + std::to_string(GetCurrentProcessId()) + "-" +
                                                std::to_string(GetTickCount64()));
    const fs::path seed = root / "seed.trial";
    migration::Ticket ticket;
    migration::Report report;
    std::string v1, copy;
    fs::path input() const { return ticket.folder / "input-v1.trial"; }
    fs::path target() const { return ticket.folder / "slot-0.trial"; }

    TrialFiles() { check(fs::create_directory(root), "Existing fixture folder"); }
    TrialFiles(const TrialFiles &) = delete;
    TrialFiles &operator=(const TrialFiles &) = delete;
    void prepare(bool rehearsed) {
        Store(seed).choose(rehearsed ? Choice::Rehearse : Choice::Promote);
        Store(seed).finish(Stage::Garage, 80, false);
        if (rehearsed)
            Store(seed).upgrade();
        Store(seed).finish(Stage::Club, 90, false);
        migration::Trial owner(root);
        ticket = owner.handoff();
        createBackup(seed, input());
        v1 = bytes(seed);
        copy = bytes(input());
        owner.prepare(0);
        owner.detach();
        report = owner.resume(0);
    }

    void cleanup() const {
        std::error_code ignored;
        if (!ticket.folder.empty()) {
            fs::remove(target(), ignored);
            fs::remove(input(), ignored);
            fs::remove(ticket.folder / "DISPOSABLE-TEST", ignored);
            fs::remove(ticket.folder, ignored);
        }
        fs::remove(seed, ignored);
        fs::remove(root, ignored);
    }
    ~TrialFiles() { cleanup(); }

    trial::Ledger open() const { return trial::Ledger(ticket, report); }
    void verify() const {
        check(migration::Trial(ticket).resume(0) == report && bytes(seed) == v1 && bytes(input()) == copy,
              "Test rewrote its input, import or identities");
    }
};

template <class Screen, class Key> bool visible(const Screen &table, Key command) {
    for (int row = 0; row < table.count(); ++row)
        if (table.command(row) == command)
            return true;
    return false;
}

template <class Screen, class Key> void follow(Screen &table, std::initializer_list<Key> keys) {
    for (const auto key : keys) {
        check(visible(table, key), "Unavailable navigation command");
        check(table.choose(table.command(0) == key ? 0 : 1), "Rejected a visible row");
    }
}

} // namespace betim_fixture
