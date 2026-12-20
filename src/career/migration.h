#pragma once
#include "legacy.h"
#include <fstream>
#include <vector>

// Disposable migration rehearsal. No game path, live save, activation switch or
// schema upgrade in place. The caller supplies a previously validated v1 plan.
namespace career::migration {
enum class Stop { None, BeforeCommit, AfterCommit };
struct Interrupted : std::runtime_error {
    Stop point;
    explicit Interrupted(Stop at)
        : std::runtime_error(at == Stop::BeforeCommit ? "Interrupção simulada antes da confirmação."
                                                      : "Interrupção simulada após a confirmação."),
          point(at) {}
};

struct Ticket {
    std::filesystem::path folder;
    std::array<int, 4> key{};
};

struct Report {
    int slot = 0;
    std::string careerId, bandId, musicianId;
    State chapter;
    std::vector<itinerary::Record> events;
    int cashCents = 0;
    bool operator==(const Report &) const = default;
};

namespace detail {
inline void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

// Roles 1, 2 and 3 are career, band and musician. Generate a fresh UUID v4 per
// row only on first import. Duplicate v1 decisions never determine identity.
inline constexpr char schema[] = R"sql(
CREATE TABLE identity (
    role INTEGER PRIMARY KEY CHECK(role BETWEEN 1 AND 3),
    uuid TEXT UNIQUE NOT NULL CHECK(length(uuid)=36 AND substr(uuid,15,1)='4'
                                   AND substr(uuid,20,1) IN ('8','9','a','b'))
);
INSERT INTO identity(role,uuid)
SELECT column1, lower(hex(randomblob(4)) || '-' || hex(randomblob(2)) || '-4' ||
       substr(hex(randomblob(2)),2) || '-' || substr('89ab',(random() & 3)+1,1) ||
       substr(hex(randomblob(2)),2) || '-' || hex(randomblob(6)))
FROM (VALUES(1),(2),(3));

CREATE TABLE origin (
    slot INTEGER PRIMARY KEY CHECK(slot BETWEEN 0 AND 2),
    source_version INTEGER NOT NULL CHECK(source_version=1),
    rules_version INTEGER NOT NULL CHECK(rules_version=1),
    career TEXT UNIQUE NOT NULL REFERENCES identity(uuid),
    trial_a INTEGER NOT NULL, trial_b INTEGER NOT NULL,
    trial_c INTEGER NOT NULL, trial_d INTEGER NOT NULL
);
CREATE TABLE milestone (
    ordinal INTEGER PRIMARY KEY CHECK(ordinal BETWEEN 1 AND 4),
    career TEXT NOT NULL REFERENCES origin(career),
    kind INTEGER NOT NULL CHECK(kind BETWEEN 1 AND 4),
    value INTEGER NOT NULL,
    UNIQUE(career,kind)
);
CREATE TABLE ledger (
    ordinal INTEGER PRIMARY KEY REFERENCES milestone(ordinal),
    cents INTEGER NOT NULL CHECK(cents<>0 AND cents%100=0)
);
PRAGMA application_id=0x52494646;
PRAGMA user_version=2;
)sql";

// A detached supervisor keeps a committed reservation in the trial itself.
// A zero-length file, including a truncated v2, is never a reservation.
using Claim = std::vector<int>;
inline constexpr int pendingId = 0x52303754; // R07T

inline bool checkClaim(const sqlite::Database &db, const Claim &expected) {
    const int app = sqlite::scalar(db, "PRAGMA application_id");
    const int version = sqlite::scalar(db, "PRAGMA user_version");
    const bool pending = app == pendingId && version == 0;
    require(pending || (app == 0x52494646 && version == 2), "Formato de ensaio desconhecido.");
    require(
        sqlite::scalar(db, "SELECT count(*) FROM sqlite_master WHERE type='table' AND name='trial_owner'") ==
                1 &&
            sqlite::scalar(db, "SELECT count(*) FROM pragma_integrity_check WHERE integrity_check='ok'") == 1,
        "Reserva sem identificação íntegra.");
    if (pending)
        require(sqlite::scalar(db, "SELECT count(*) FROM sqlite_master") == 1,
                "A reserva contém objetos desconhecidos.");
    sqlite::Statement rows(db, "SELECT part,value FROM trial_owner ORDER BY part");
    for (std::size_t i = 0; i < expected.size(); ++i)
        require(rows.row() && rows.integer(0) == int(i) && rows.integer(1) == expected[i],
                "Origem, vaga ou arquivo da reserva divergente.");
    require(!rows.row(), "Dados adicionais na reserva.");
    return pending;
}

inline void write(const std::filesystem::path &file, const Ticket &ticket, int slot,
                  const itinerary::Plan &plan, Stop stop, const Claim *claim = nullptr) {
    sqlite::Database db(file, sqlite::Open::Existing);
    db.exec("PRAGMA foreign_keys=ON");
    sqlite::Transaction tx(db);
    if (claim)
        require(checkClaim(db, *claim), "Reserva já convertida.");
    db.exec(schema);
    sqlite::Statement origin(db,
                             "INSERT INTO origin SELECT ?1,1,1,uuid,?2,?3,?4,?5 FROM identity WHERE role=1");
    origin.bind(1, slot);
    for (int i = 0; i < 4; ++i)
        origin.bind(i + 2, ticket.key[i]);
    require(!origin.row(), "Falha ao registrar a origem.");
    int ordinal = 0;
    for (const auto &m : plan.milestones()) {
        sqlite::Statement event(db, "INSERT INTO milestone SELECT ?1,career,?2,?3 FROM origin");
        event.bind(1, ++ordinal);
        event.bind(2, int(m.record.kind));
        event.bind(3, m.record.value);
        require(!event.row(), "Falha ao importar um marco.");
        if (m.cashChange) {
            sqlite::Statement amount(db, "INSERT INTO ledger VALUES(?1,?2)");
            amount.bind(1, ordinal);
            amount.bind(2, 100 * m.cashChange);
            require(!amount.row(), "Falha ao converter o caixa.");
        }
    }
    require(sqlite::scalar(db, "SELECT coalesce(sum(cents),0) FROM ledger") == 100 * plan.chapter().cash,
            "O saldo convertido não confere.");
    if (stop == Stop::BeforeCommit)
        throw Interrupted(stop);
    tx.commit();
    if (stop == Stop::AfterCommit)
        throw Interrupted(stop);
}

// The database wrapper only exposes integer columns. Read the UUIDs as text on
// a read-only connection while the verifier holds its transaction.
inline void readIds(const std::filesystem::path &file, Report &result) {
    sqlite::Api api;
    auto db = backup_detail::connect(api, file, SQLITE_OPEN_READONLY);
    struct Names {
        char words[3][37]{};
        int count = 0;
    } names;
    auto read = [](void *context, int count, char **values, char **) {
        auto &out = *static_cast<Names *>(context);
        if (count != 1 || !values[0] || std::strlen(values[0]) != 36 || out.count >= 3)
            return 1;
        std::memcpy(out.words[out.count++], values[0], 36);
        return 0;
    };
    require(api.exec(db.get(), "SELECT uuid FROM identity ORDER BY role", read, &names, nullptr) ==
                    SQLITE_OK &&
                names.count == 3,
            "Identidades incompletas.");
    result.careerId = names.words[0];
    result.bandId = names.words[1];
    result.musicianId = names.words[2];
}

inline void standalone(const std::filesystem::path &file) {
    for (const auto suffix : {L"-journal", L"-wal", L"-shm"})
        require(backup_detail::attributes(file.native() + suffix) == INVALID_FILE_ATTRIBUTES,
                "A retomada requer um ensaio sem arquivos auxiliares.");
}

inline Report verify(const std::filesystem::path &file, const Ticket &ticket, int slot) {
    require(backup_detail::databaseExists(file), "Banco de ensaio ausente.");
    // Direct reopen and run retries can reach this verifier without a
    // Reservation. A read-write SQLite open could recover a hot journal.
    standalone(file);
    sqlite::Database db(file, sqlite::Open::Existing);
    sqlite::Transaction lock(db);
    require(sqlite::scalar(db, "PRAGMA application_id") == 0x52494646 &&
                sqlite::scalar(db, "PRAGMA user_version") == 2 &&
                sqlite::scalar(
                    db, "SELECT count(*) FROM pragma_integrity_check WHERE integrity_check='ok'") == 1 &&
                sqlite::scalar(db, "SELECT count(*) FROM pragma_foreign_key_check") == 0,
            "Banco de ensaio v2 inválido.");
    require(sqlite::scalar(db, "SELECT count(*) FROM origin") == 1 &&
                sqlite::scalar(db, "SELECT slot FROM origin JOIN identity ON uuid=career "
                                   "WHERE role=1 AND source_version=1 AND rules_version=1") == slot,
            "A vaga ou a versão de origem não confere.");
    sqlite::Statement identity(db, "SELECT trial_a, trial_b, trial_c, trial_d FROM origin");
    require(identity.row(), "Identidade de ensaio ausente.");
    for (int i = 0; i < 4; ++i)
        require(identity.integer(i) == ticket.key[i], "A cópia pertence a outro ensaio.");
    require(!identity.row(), "Identidade de ensaio repetida.");
    Report report;
    report.slot = slot;
    readIds(file, report);
    sqlite::Statement events(db, "SELECT ordinal,kind,value,coalesce(cents,0) FROM milestone "
                                 "LEFT JOIN ledger USING(ordinal) ORDER BY ordinal");
    while (events.row()) {
        require(events.integer(0) == int(report.events.size()) + 1, "Ordem de eventos inválida.");
        itinerary::Record event{v1::Event(events.integer(1)), events.integer(2)};
        const int before = report.chapter.cash;
        v1::apply(report.chapter, event.kind, event.value);
        const int amount = events.integer(3);
        require(amount == 100 * (report.chapter.cash - before), "Lançamento duplicado ou ausente.");
        report.cashCents += amount;
        report.events.push_back(event);
    }
    require(report.cashCents == report.chapter.cash * 100, "Caixa v2 inconsistente.");
    lock.commit();
    return report;
}

inline void compare(const Report &report, const itinerary::Plan &plan) {
    const auto rows = plan.milestones();
    require(report.chapter == plan.chapter() && report.events.size() == rows.size(),
            "A origem mudou desde a primeira importação.");
    for (std::size_t i = 0; i < rows.size(); ++i)
        require(report.events[i] == rows[i].record, "Histórico de origem divergente.");
}

inline std::string label(const Ticket &ticket) {
    std::string name = ".riff-c07";
    for (auto part : ticket.key)
        name += "-" + std::to_string(static_cast<unsigned>(part));
    return name;
}

inline std::filesystem::path marker(const Ticket &ticket) {
    return ticket.folder / "DISPOSABLE-TEST";
}

inline std::string signature(const Ticket &ticket) {
    return "RiffStorm migration rehearsal only\n" + label(ticket) + "\n";
}

// Reserve the marker and trial files exclusively. Never truncate an existing
// file, even when it happens to have the expected test filename.
inline void reserve(const std::filesystem::path &file, const std::string &contents = {}) {
    HANDLE h =
        CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    require(h != INVALID_HANDLE_VALUE, "Não foi possível reservar um arquivo do ensaio.");
    DWORD written = 0;
    const bool ok =
        contents.empty() || (WriteFile(h, contents.data(), DWORD(contents.size()), &written, nullptr) &&
                             written == contents.size());
    CloseHandle(h);
    if (!ok) {
        std::filesystem::remove(file);
        throw std::runtime_error("Falha ao identificar o ensaio.");
    }
}

inline void validate(const Ticket &ticket) {
    namespace fs = std::filesystem;
    require(ticket.folder.is_absolute() && ticket.folder == ticket.folder.lexically_normal() &&
                ticket.folder.filename() == label(ticket) && backup_detail::plainPath(ticket.folder),
            "A pasta não pertence ao ensaio.");
    const auto file = marker(ticket);
    const auto expected = signature(ticket);
    require(backup_detail::plainPath(file) && fs::is_regular_file(file) && fs::hard_link_count(file) == 1 &&
                fs::file_size(file) == expected.size(),
            "Marcador de ensaio ausente ou inválido.");
    std::string actual(expected.size(), '\0');
    std::ifstream in(file, std::ios::binary);
    require(in.read(actual.data(), std::streamsize(actual.size())) && actual == expected,
            "O marcador não corresponde ao ensaio.");
}

inline Ticket allocate(const std::filesystem::path &testFolder) {
    namespace fs = std::filesystem;
    const auto parent = fs::absolute(testFolder).lexically_normal();
    require(backup_detail::plainPath(parent) && fs::is_directory(parent), "Pasta de ensaio ausente.");
    sqlite::Api api;
    const auto fill = api.library.resolve<decltype(&sqlite3_randomness)>("sqlite3_randomness");
    Ticket ticket;
    fill(int(sizeof(ticket.key)), ticket.key.data());
    ticket.folder = parent / label(ticket);
    require(fs::create_directory(ticket.folder), "Pasta de ensaio já existe.");
    try {
        reserve(marker(ticket), signature(ticket));
    } catch (...) {
        std::error_code ignored;
        fs::remove(ticket.folder, ignored);
        throw;
    }
    return ticket;
}
// The source is the private, consolidated v1 copy. Keep the resolved files
// open without delete sharing until all verifications and the import finish.
class Pinned {
    std::unique_ptr<void, decltype(&CloseHandle)> handle{nullptr, CloseHandle};
    BY_HANDLE_FILE_INFORMATION info{};

  public:
    enum class Access { Directory, Read, Create, Update };
    Pinned(const std::filesystem::path &file, Access access) {
        const bool create = access == Access::Create;
        const bool directory = access == Access::Directory;
        require(backup_detail::plainPath(file) != create, "Caminho de ensaio inesperado.");
        const DWORD sharing = FILE_SHARE_READ | (access == Access::Read ? 0 : FILE_SHARE_WRITE);
        HANDLE raw = CreateFileW(file.c_str(), create ? GENERIC_WRITE : FILE_READ_ATTRIBUTES, sharing,
                                 nullptr, create ? CREATE_NEW : OPEN_EXISTING,
                                 FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        require(raw != INVALID_HANDLE_VALUE, "Não foi possível fixar o arquivo de ensaio.");
        handle.reset(raw);
        require(GetFileInformationByHandle(raw, &info) &&
                    !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
                    bool(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == directory &&
                    (directory || info.nNumberOfLinks == 1) && (info.nFileIndexHigh || info.nFileIndexLow),
                "Identidade física da reserva indisponível.");
    }

    void identify(Claim &claim, bool includeRevision = false) const {
        for (DWORD word : {info.dwVolumeSerialNumber, info.nFileIndexHigh, info.nFileIndexLow,
                           info.ftCreationTime.dwHighDateTime, info.ftCreationTime.dwLowDateTime})
            claim.push_back(std::bit_cast<int>(word));
        if (includeRevision)
            for (DWORD word : {info.nFileSizeHigh, info.nFileSizeLow, info.ftLastWriteTime.dwHighDateTime,
                               info.ftLastWriteTime.dwLowDateTime})
                claim.push_back(std::bit_cast<int>(word));
    }
};

// Reject unknown files and WAL mode before asking SQLite to open for writing.
inline void header(const std::filesystem::path &file, bool source) {
    standalone(file);
    std::array<unsigned char, 100> bytes{};
    std::ifstream in(file, std::ios::binary);
    require(in.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(bytes.size())) &&
                std::memcmp(bytes.data(), "SQLite format 3", 16) == 0 && bytes[18] == 1 && bytes[19] == 1,
            "O arquivo não é uma cópia consolidada.");
    const bool riff = std::memcmp(bytes.data() + 68, "RIFF", 4) == 0;
    const bool pending = std::memcmp(bytes.data() + 68, "R07T", 4) == 0;
    require(source ? riff : (riff || pending), "Arquivo alheio ao ensaio.");
}

struct Reservation {
    Pinned folder, markerFile, source;
    itinerary::Plan plan;
    Claim claim;
    Pinned destination;

    static itinerary::Plan readCopy(const std::filesystem::path &copy) {
        header(copy, true);
        return legacy::read(copy);
    }

    Reservation(const Ticket &ticket, int slot, const std::filesystem::path &target, bool create)
        : folder(ticket.folder, Pinned::Access::Directory), markerFile(marker(ticket), Pinned::Access::Read),
          source(ticket.folder / "input-v1.trial", Pinned::Access::Read),
          plan(readCopy(ticket.folder / "input-v1.trial")),
          destination(target, create ? Pinned::Access::Create : Pinned::Access::Update) {
        validate(ticket);
        if (!create)
            header(target, false);
        claim = {1, slot};
        claim.insert(claim.end(), ticket.key.begin(), ticket.key.end());
        // Renaming the whole directory can preserve both file and directory IDs.
        claim.push_back(int(ticket.folder.native().size()));
        for (wchar_t letter : ticket.folder.native())
            claim.push_back(int(letter));
        folder.identify(claim);
        markerFile.identify(claim);
        source.identify(claim, true);
        destination.identify(claim);
        for (const auto &event : plan.milestones()) {
            claim.push_back(int(event.record.kind));
            claim.push_back(event.record.value);
        }
    }

    void persist(const std::filesystem::path &target) const {
        sqlite::Database db(target, sqlite::Open::Existing);
        sqlite::Transaction tx(db);
        db.exec("PRAGMA application_id=0x52303754;"
                "CREATE TABLE trial_owner(part INTEGER PRIMARY KEY, value INTEGER NOT NULL)");
        for (std::size_t i = 0; i < claim.size(); ++i) {
            sqlite::Statement row(db, "INSERT INTO trial_owner VALUES(?1,?2)");
            row.bind(1, int(i));
            row.bind(2, claim[i]);
            require(!row.row(), "Falha ao gravar a reserva.");
        }
        require(checkClaim(db, claim), "Falha ao conferir a reserva.");
        tx.commit();
    }
};
} // namespace detail

class Trial {
    Ticket ticket;
    bool owner;

    std::filesystem::path file(int slot) const {
        if (slot < 0 || slot >= 3)
            throw std::out_of_range("Vaga inválida.");
        detail::validate(ticket);
        auto path = ticket.folder / ("slot-" + std::to_string(slot) + ".trial");
        if (backup_detail::databaseExists(path))
            detail::require(std::filesystem::hard_link_count(path) == 1, "Vínculo inválido no ensaio.");
        return path;
    }

  public:
    explicit Trial(const std::filesystem::path &testFolder)
        : ticket(detail::allocate(testFolder)), owner(true) {}
    explicit Trial(const Ticket &existing) : ticket(existing), owner(false) { detail::validate(ticket); }
    Trial(const Trial &) = delete;
    Trial &operator=(const Trial &) = delete;
    Ticket handoff() const { return ticket; }

    // Explicit handoff, with no disk search and no implicit adoption of files.
    // Only the test harness keeps this ticket across supervisor lifetimes.
    Ticket detach() {
        detail::validate(ticket);
        owner = false;
        return ticket;
    }

    void prepare(int slot) {
        const auto path = file(slot);
        backup_detail::requireUnused(path);
        // From the first reservation onward cleanup belongs to the harness.
        // Even an exception during setup must not erase an uncertain candidate.
        owner = false;
        detail::Reservation proof(ticket, slot, path, true);
        proof.persist(path);
    }

    Report resume(int slot, Stop stop = Stop::None) {
        const auto path = file(slot);
        detail::Reservation proof(ticket, slot, path, false);
        bool pending;
        {
            sqlite::Database db(path, sqlite::Open::Existing);
            sqlite::Transaction tx(db);
            pending = detail::checkClaim(db, proof.claim);
            tx.commit();
        }
        if (pending)
            detail::write(path, ticket, slot, proof.plan, stop, &proof.claim);
        Report result = reopen(slot);
        detail::compare(result, proof.plan);
        return result;
    }

    ~Trial() {
        if (!owner)
            return;
        try {
            // Helpers never own cleanup. The parent removes only verified trial
            // files, after every helper has exited and closed its connections.
            for (int slot = 0; slot < 3; ++slot) {
                const auto path = file(slot);
                if (backup_detail::databaseExists(path)) {
                    detail::verify(path, ticket, slot);
                    std::filesystem::remove(path);
                }
            }
            detail::validate(ticket);
            std::filesystem::remove(detail::marker(ticket));
            std::filesystem::remove(ticket.folder);
        } catch (...) {
            // If the folder's identity changed, do not delete unverified files.
        }
    }

    Report reopen(int slot) const { return detail::verify(file(slot), ticket, slot); }

    Report run(int slot, const itinerary::Plan &plan, Stop stop = Stop::None) {
        detail::require(!plan.transport(), "Transporte já escolhido não pertence à carreira v1.");
        const auto path = file(slot);
        if (backup_detail::databaseExists(path)) {
            Report prior = reopen(slot);
            detail::compare(prior, plan);
            return prior;
        }
        detail::reserve(path);
        try {
            detail::write(path, ticket, slot, plan, stop);
        } catch (const Interrupted &failure) {
            if (failure.point == Stop::AfterCommit)
                throw;
            {
                sqlite::Database rolledBack(path, sqlite::Open::Existing);
                detail::require(sqlite::scalar(rolledBack, "PRAGMA user_version") == 0 &&
                                    sqlite::scalar(rolledBack, "PRAGMA application_id") == 0 &&
                                    sqlite::scalar(rolledBack, "SELECT count(*) FROM sqlite_master") == 0,
                                "A interrupção deixou uma importação parcial.");
            }
            std::filesystem::remove(file(slot));
            throw;
        }
        Report result = reopen(slot);
        detail::compare(result, plan);
        return result;
    }
};
} // namespace career::migration
