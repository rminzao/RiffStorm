#pragma once
#include "chapter.h"
#include "sqlite.h"
#include <optional>

namespace career {
class Store {
    sqlite::Database db;
    std::optional<State> expected;

    void initialize() {
        sqlite::Transaction tx(db);
        const int version = sqlite::scalar(db, "PRAGMA user_version");
        const int app = sqlite::scalar(db, "PRAGMA application_id");
        if (version > 1)
            throw std::runtime_error("Esta carreira exige uma versão mais recente do RiffStorm.");
        if (!expected && !version && !app && !sqlite::scalar(db, "SELECT count(*) FROM sqlite_master")) {
            db.exec("CREATE TABLE career_event ("
                    "kind INTEGER PRIMARY KEY CHECK(kind BETWEEN 1 AND 4),"
                    "value INTEGER NOT NULL CHECK(typeof(value)='integer'),"
                    "CHECK((kind=1 AND value IN (1,2)) OR (kind IN (2,4) AND value BETWEEN 0 AND 100)"
                    " OR (kind=3 AND value=150)));"
                    "PRAGMA application_id=0x52494646;"
                    "PRAGMA user_version=1;");
        } else if (app != 0x52494646 || version != 1) {
            throw std::runtime_error("O arquivo não pertence a uma carreira do RiffStorm.");
        }
        load();
        tx.commit();
    }

    State append(v1::Event event, int value) {
        // Take the write lock before reading. A stale result screen or a second
        // game process can never pay for the same stage a second time.
        sqlite::Transaction tx(db);
        State state = load();
        // Reopen a running show only against the band that started it. Allow a retry
        // after an interrupted confirmation if that exact result was already paid.
        if (expected) {
            auto target = *expected;
            v1::apply(target, event, value);
            if (state == target) {
                tx.commit();
                return state;
            }
            if (state != *expected)
                throw std::runtime_error("A carreira mudou durante o show. Reabra a banda.");
        }
        if (v1::allowed(state, event)) {
            v1::apply(state, event, value);
            sqlite::Statement insert(db, "INSERT INTO career_event(kind,value) VALUES(?1,?2)");
            insert.bind(1, int(event));
            insert.bind(2, value);
            if (insert.row() || load() != state)
                throw std::runtime_error("Não foi possível confirmar o progresso da carreira.");
        }
        tx.commit();
        return state;
    }

  public:
    explicit Store(const std::filesystem::path &path) : db(path) { initialize(); }

    Store(const std::filesystem::path &path, const State &before)
        : db(path, sqlite::Open::Existing), expected(before) {
        initialize();
    }

    State load() const {
        State state;
        sqlite::Statement query(db, "SELECT kind,value FROM career_event ORDER BY kind");
        while (query.row())
            v1::apply(state, v1::Event(query.integer(0)), query.integer(1));
        return state;
    }

    State choose(Choice choice) {
        if (choice != Choice::Rehearse && choice != Choice::Promote)
            throw std::invalid_argument("Escolha de carreira inválida.");
        return append(v1::Event::Decision, int(choice));
    }

    State finish(Stage show, int accuracy, bool failed) {
        if (show != Stage::Garage && show != Stage::Club)
            throw std::invalid_argument("Show de carreira inválido.");
        if (accuracy < 0 || accuracy > 100)
            throw std::invalid_argument("Porcentagem de acertos inválida.");
        if (failed)
            return load();
        return append(show == Stage::Garage ? v1::Event::Garage : v1::Event::Club, accuracy);
    }

    State upgrade() { return append(v1::Event::Upgrade, upgradeCost); }
};
} // namespace career
