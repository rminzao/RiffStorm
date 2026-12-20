#pragma once
#include "betim_events.h"
#include "migration.h"
#include <algorithm>
#include <string_view>

// Disposable, confirmed C07 trials only. No profile paths, database creation,
// migration, or activation are accepted by this adapter.
namespace career::betim::trial {
using events::Event;
using events::History;
using Revision = std::int64_t;
enum class Stop { None, BeforeCommit };

struct Conflict : std::runtime_error {
    Conflict() : std::runtime_error("A banda já avançou com outra decisão.") {}
};
struct Interrupted : std::runtime_error {
    Interrupted() : std::runtime_error("Confirmação de Betim interrompida no ensaio.") {}
};

namespace detail {
using migration::detail::require;

// Resolve the extra SQLite functions on the same system module as the v1
// wrapper. Nullable arguments and 64-bit amounts must survive a round trip.
struct Api : sqlite::Api {
    decltype(&sqlite3_bind_int64) bind64 = library.resolve<decltype(bind64)>("sqlite3_bind_int64");
    decltype(&sqlite3_bind_null) bindNull = library.resolve<decltype(bindNull)>("sqlite3_bind_null");
    decltype(&sqlite3_column_text) text = library.resolve<decltype(text)>("sqlite3_column_text");
    decltype(&sqlite3_column_bytes) bytes = library.resolve<decltype(bytes)>("sqlite3_column_bytes");
};

struct Connection {
    Api api;
    std::unique_ptr<sqlite3, decltype(api.close_v2)> db;
    explicit Connection(const std::filesystem::path &file)
        : db(backup_detail::connect(api, file, SQLITE_OPEN_READWRITE)) {
        exec("PRAGMA foreign_keys=ON; PRAGMA synchronous=FULL;");
    }
    void exec(const char *sql) const {
        require(api.exec(db.get(), sql, nullptr, nullptr, nullptr) == SQLITE_OK,
                "Falha na transação do ensaio de Betim.");
    }
};

class Statement {
    const Api &api;
    std::unique_ptr<sqlite3_stmt, decltype(api.finalize)> stmt;

  public:
    Statement(const Connection &db, const char *sql) : api(db.api), stmt(nullptr, api.finalize) {
        sqlite3_stmt *raw = nullptr;
        const int status = api.prepare_v2(db.db.get(), sql, -1, &raw, nullptr);
        stmt.reset(raw);
        require(status == SQLITE_OK, "Estrutura da carreira incompatível.");
    }
    bool row() const {
        const int status = api.step(stmt.get());
        require(status == SQLITE_ROW || status == SQLITE_DONE, "Não foi possível processar o evento.");
        return status == SQLITE_ROW;
    }
    void bind(int i, std::int64_t value) const {
        require(api.bind64(stmt.get(), i, value) == SQLITE_OK, "Número inválido no ensaio.");
    }
    void bindOptional(int i, std::optional<int> value) const {
        if (value)
            bind(i, *value);
        else
            require(api.bindNull(stmt.get(), i) == SQLITE_OK, "Falha ao salvar argumento ausente.");
    }
    std::int64_t number(int i) const {
        require(api.column_type(stmt.get(), i) == SQLITE_INTEGER, "Valor não inteiro no ensaio.");
        return api.column_int64(stmt.get(), i);
    }
    int integer(int i) const {
        const auto value = number(i);
        require(value >= INT_MIN && value <= INT_MAX, "Número de evento fora da faixa.");
        return int(value);
    }
    std::optional<int> optional(int i) const {
        if (api.column_type(stmt.get(), i) == SQLITE_NULL)
            return std::nullopt;
        return integer(i);
    }
    bool matches(int i, std::string_view expected) const {
        if (api.column_type(stmt.get(), i) != SQLITE_TEXT)
            return false;
        const auto *value = api.text(stmt.get(), i);
        return value && std::string_view(reinterpret_cast<const char *>(value),
                                         std::size_t(api.bytes(stmt.get(), i))) == expected;
    }
};

inline std::int64_t scalar(const Connection &db, const char *sql) {
    Statement result(db, sql);
    require(result.row(), "Registro ausente no ensaio.");
    const auto value = result.number(0);
    require(!result.row(), "Registro repetido no ensaio.");
    return value;
}

inline constexpr char schema[] = R"sql(
CREATE TABLE betim_owner(
    singleton INTEGER PRIMARY KEY CHECK(singleton=1),
    slot INTEGER NOT NULL REFERENCES origin(slot),
    career TEXT NOT NULL REFERENCES origin(career),
    band TEXT NOT NULL REFERENCES identity(uuid),
    musician TEXT NOT NULL REFERENCES identity(uuid),
    revision INTEGER NOT NULL CHECK(revision>=0)
);
INSERT INTO betim_owner
SELECT 1,slot,career,(SELECT uuid FROM identity WHERE role=2),
       (SELECT uuid FROM identity WHERE role=3),0 FROM origin;
CREATE TABLE betim_event(
    owner INTEGER NOT NULL REFERENCES betim_owner(singleton),
    ordinal INTEGER PRIMARY KEY CHECK(ordinal>=1),
    rules INTEGER NOT NULL,
    id INTEGER NOT NULL UNIQUE,
    first_arg INTEGER, second_arg INTEGER, third_arg INTEGER,
    delta INTEGER NOT NULL CHECK(typeof(delta)='integer'),
    balance INTEGER NOT NULL CHECK(typeof(balance)='integer' AND balance>=0)
);
)sql";

inline std::filesystem::path destination(const migration::Ticket &ticket, const migration::Report &report) {
    require(report.slot >= 0 && report.slot < 3, "Vaga de ensaio desconhecida.");
    migration::detail::validate(ticket);
    return ticket.folder / ("slot-" + std::to_string(report.slot) + ".trial");
}
// A raw event connection is opened only after the C07 verifier has
// accepted a complete migration and the physical reservation.
inline std::filesystem::path verified(const migration::Ticket &ticket, const migration::Report &source,
                                      const migration::detail::Reservation &proof) {
    const auto file = destination(ticket, source);
    {
        sqlite::Database probe(file, sqlite::Open::Existing);
        sqlite::Transaction lock(probe);
        require(!migration::detail::checkClaim(probe, proof.claim), "Importação ainda não confirmada.");
        lock.commit();
    }
    require(migration::Trial(ticket).reopen(source.slot) == source,
            "A importação confirmada não corresponde ao ensaio.");
    migration::detail::compare(source, proof.plan);
    (void)History(proof.plan);
    return file;
}
} // namespace detail

class Ledger {
    migration::Ticket ticket;
    migration::Report source;
    migration::detail::Reservation proof;
    detail::Connection db;

    // The metadata in the migrated file must still describe the pinned
    // snapshot, physical trial, slot and the three originally accepted UUIDs.
    void verifyOrigin() const {
        using detail::require;
        migration::detail::validate(ticket);
        require(detail::scalar(db, "PRAGMA application_id") == 0x52494646 &&
                    detail::scalar(db, "PRAGMA user_version") == 2 &&
                    !detail::Statement(db, "PRAGMA foreign_key_check").row() &&
                    detail::scalar(db, "SELECT count(*) FROM sqlite_master WHERE type='trigger'") == 0,
                "Base do ensaio incompatível.");
        detail::Statement claim(db, "SELECT part,value FROM trial_owner ORDER BY part");
        for (std::size_t i = 0; i < proof.claim.size(); ++i)
            require(claim.row() && claim.number(0) == std::int64_t(i) && claim.integer(1) == proof.claim[i],
                    "Proveniência do ensaio divergente.");
        require(!claim.row(), "Reserva de outra origem.");
        detail::Statement origin(db, "SELECT slot,career,trial_a,trial_b,trial_c,trial_d FROM origin "
                                     "WHERE source_version=1 AND rules_version=1");
        require(origin.row() && origin.integer(0) == source.slot && origin.matches(1, source.careerId),
                "Origem da carreira divergente.");
        for (int i = 0; i < 4; ++i)
            require(origin.integer(2 + i) == ticket.key[i], "Outro ensaio está ativo.");
        require(!origin.row() && detail::scalar(db, "SELECT count(*) FROM origin") == 1, "Origem repetida.");
        detail::Statement ids(db, "SELECT uuid FROM identity ORDER BY role");
        require(ids.row() && ids.matches(0, source.careerId) && ids.row() && ids.matches(0, source.bandId) &&
                    ids.row() && ids.matches(0, source.musicianId) && !ids.row(),
                "Formação divergente.");
        detail::Statement original(db, "SELECT ordinal,kind,value,coalesce(cents,0) FROM milestone "
                                       "LEFT JOIN ledger USING(ordinal) ORDER BY ordinal");
        int ordinal = 0;
        for (const auto &row : proof.plan.milestones())
            require(original.row() && original.integer(0) == ++ordinal &&
                        original.integer(1) == int(row.record.kind) &&
                        original.integer(2) == row.record.value &&
                        original.number(3) == booking::Cents{row.cashChange} * 100,
                    "Os marcos importados foram alterados.");
        require(!original.row(), "Foram acrescentados marcos à origem.");
    }

    History read() const {
        using detail::require;
        detail::Statement owner(
            db, "SELECT slot,career,band,musician,revision FROM betim_owner WHERE singleton=1");
        require(owner.row() && owner.integer(0) == source.slot && owner.matches(1, source.careerId) &&
                    owner.matches(2, source.bandId) && owner.matches(3, source.musicianId),
                "Histórico de Betim pertence a outra formação.");
        const auto revision = owner.number(4);
        require(!owner.row() && revision >= 0 && revision <= int(events::Id::Rematch),
                "Revisão fora da faixa do ensaio.");
        std::vector<Event> rows;
        detail::Statement data(db, "SELECT rules,ordinal,id,first_arg,second_arg,third_arg,delta,balance "
                                   "FROM betim_event ORDER BY ordinal");
        while (data.row()) {
            require(std::int64_t(rows.size()) < revision, "Evento sem revisão correspondente.");
            rows.push_back(
                {data.integer(0),
                 data.number(1),
                 {events::Id(data.integer(2)), data.optional(3), data.optional(4), data.optional(5)},
                 data.number(6),
                 data.number(7)});
        }
        auto history = History(proof.plan).resume(rows);
        require(std::int64_t(history.events().size()) == revision, "Revisão incompleta no ensaio.");
        return history;
    }

    void insert(const Event &row) const {
        detail::Statement statement(db, "INSERT INTO betim_event(owner,ordinal,rules,id,first_arg,second_arg,"
                                        "third_arg,delta,balance) VALUES(1,?1,?2,?3,?4,?5,?6,?7,?8)");
        statement.bind(1, row.ordinal);
        statement.bind(2, row.rules);
        statement.bind(3, int(row.command.id));
        statement.bindOptional(4, row.command.first);
        statement.bindOptional(5, row.command.second);
        statement.bindOptional(6, row.command.third);
        statement.bind(7, row.delta);
        statement.bind(8, row.balance);
        detail::require(!statement.row(), "Inserção inesperada.");
    }

    template <class Work> History locked(Work work) const {
        db.exec("BEGIN IMMEDIATE");
        try {
            verifyOrigin();
            auto result = work();
            db.exec("COMMIT");
            return result;
        } catch (...) {
            db.api.exec(db.db.get(), "ROLLBACK", nullptr, nullptr, nullptr);
            throw;
        }
    }

  public:
    Ledger(const migration::Ticket &existing, const migration::Report &confirmed)
        : ticket(existing), source(confirmed),
          proof(ticket, source.slot, detail::destination(ticket, source), false),
          db(detail::verified(ticket, source, proof)) {}

    History initialize() const {
        return locked([&] {
            if (detail::scalar(db, "SELECT count(*) FROM sqlite_master WHERE name IN "
                                   "('betim_owner','betim_event')") == 0)
                db.exec(detail::schema);
            return read();
        });
    }

    History load() const {
        return locked([&] { return read(); });
    }

    // A retry can acknowledge a fully committed prefix. Mixing an old retry
    // with new work requires the caller to read the latest revision first.
    History append(Revision expectedRevision, std::span<const Event> suffix, Stop stop = Stop::None) const {
        detail::require(stop == Stop::None || stop == Stop::BeforeCommit, "Interrupção de ensaio inválida.");
        return locked([&] {
            const auto previous = read();
            const auto old = previous.events();
            if (expectedRevision < 0 || expectedRevision > Revision(old.size()))
                throw Conflict();
            const auto start = std::size_t(expectedRevision);
            if (start < old.size()) {
                if (suffix.empty() || suffix.size() > old.size() - start ||
                    !std::ranges::equal(suffix, old.subspan(start, suffix.size())))
                    throw Conflict();
                return previous;
            }
            if (suffix.empty())
                return previous;
            const auto next = previous.resume(suffix);
            if (!std::ranges::equal(next.events().subspan(start), suffix))
                throw Conflict();
            for (const auto &row : suffix)
                insert(row);
            detail::Statement advance(db,
                                      "UPDATE betim_owner SET revision=?1 WHERE singleton=1 AND revision=?2");
            advance.bind(1, Revision(next.events().size()));
            advance.bind(2, expectedRevision);
            detail::require(!advance.row() && detail::scalar(db, "SELECT changes()") == 1,
                            "Revisão alterada durante a confirmação.");
            auto verified = read();
            detail::require(std::ranges::equal(verified.events(), next.events()), "A gravação não confere.");
            if (stop == Stop::BeforeCommit)
                throw Interrupted();
            return verified;
        });
    }
};
} // namespace career::betim::trial
