#pragma once
#include "store.h"
#include <atomic>
#include <cstring>

namespace career {
namespace backup_detail {
namespace fs = std::filesystem;

inline auto connect(const sqlite::Api &api, const fs::path &path, int flags) {
    sqlite3 *raw = nullptr;
    const auto utf8 = path.u8string();
    const int code = api.open_v2(reinterpret_cast<const char *>(utf8.c_str()), &raw,
                                 flags | SQLITE_OPEN_PRIVATECACHE, nullptr);
    std::unique_ptr<sqlite3, decltype(api.close_v2)> db(raw, api.close_v2);
    if (code != SQLITE_OK || api.busy_timeout(raw, 1500) != SQLITE_OK ||
        api.exec(raw, "PRAGMA temp_store=MEMORY; PRAGMA trusted_schema=OFF;", nullptr, nullptr, nullptr) !=
            SQLITE_OK)
        throw std::runtime_error("Não foi possível abrir o banco da carreira para cópia.");
    return db;
}

// Load the optional online backup API only when a snapshot is requested. Normal
// campaign loading must remain available if a Windows build lacks these symbols.
inline void snapshot(const fs::path &source, const fs::path &staged) {
    sqlite::Api api;
    const auto start = api.library.resolve<decltype(&sqlite3_backup_init)>("sqlite3_backup_init");
    const auto step = api.library.resolve<decltype(&sqlite3_backup_step)>("sqlite3_backup_step");
    const auto finish = api.library.resolve<decltype(&sqlite3_backup_finish)>("sqlite3_backup_finish");
    // A file copy would miss committed pages still held in the WAL.
    auto reader = connect(api, source, SQLITE_OPEN_READONLY);
    auto writer = connect(api, staged, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
    sqlite3_backup *job = start(writer.get(), "main", reader.get(), "main");
    if (!job)
        throw std::runtime_error("Não foi possível iniciar a cópia da carreira.");
    const int status = step(job, -1);
    const int done = finish(job);
    if (status != SQLITE_DONE || done != SQLITE_OK)
        throw std::runtime_error("Falha ao copiar a carreira. Verifique o arquivo e o espaço disponível.");

    // Force a single self-contained database before moving it to the final path.
    if (api.exec(writer.get(), "PRAGMA journal_mode=DELETE", nullptr, nullptr, nullptr) != SQLITE_OK)
        throw std::runtime_error("Não foi possível consolidar o banco da carreira.");
}

// A preview must never initialize a missing database or acquire the writer lock.
// Validate the header, pages and event order in one read-only transaction.
template <class Visitor> inline State inspect(const fs::path &file, Visitor visit) {
    sqlite::Api api;
    auto db = connect(api, file, SQLITE_OPEN_READONLY);
    if (api.exec(db.get(), "BEGIN", nullptr, nullptr, nullptr) != SQLITE_OK)
        throw std::runtime_error("Não foi possível ler a carreira.");
    auto query = [&](const char *sql) {
        sqlite3_stmt *raw = nullptr;
        const int status = api.prepare_v2(db.get(), sql, -1, &raw, nullptr);
        std::unique_ptr<sqlite3_stmt, decltype(api.finalize)> stmt(raw, api.finalize);
        if (status != SQLITE_OK)
            throw std::runtime_error("Estrutura de carreira inválida.");
        return stmt;
    };
    auto integer = [&](sqlite3_stmt *stmt, int column) {
        if (api.column_type(stmt, column) != SQLITE_INTEGER)
            throw std::runtime_error("Tipo inválido na cópia da carreira.");
        const auto value = api.column_int64(stmt, column);
        if (value < INT_MIN || value > INT_MAX)
            throw std::runtime_error("Valor inválido na cópia da carreira.");
        return int(value);
    };
    auto scalar = [&](const char *sql) {
        auto stmt = query(sql);
        if (api.step(stmt.get()) != SQLITE_ROW)
            throw std::runtime_error("Cabeçalho da carreira ausente.");
        return integer(stmt.get(), 0);
    };
    if (scalar("PRAGMA application_id") != 0x52494646 || scalar("PRAGMA user_version") != 1 ||
        scalar("SELECT count(*) FROM sqlite_master WHERE type='table' AND name='career_event'") != 1)
        throw std::runtime_error("A cópia não corresponde a uma carreira do RiffStorm v1.");
    int rows = 0;
    auto integrity = [](void *result, int n, char **values, char **) {
        if (n != 1 || !values[0] || std::strcmp(values[0], "ok") != 0)
            return 1;
        ++*static_cast<int *>(result);
        return 0;
    };
    if (api.exec(db.get(), "PRAGMA integrity_check(1)", integrity, &rows, nullptr) != SQLITE_OK || rows != 1)
        throw std::runtime_error("A cópia da carreira não passou na verificação de integridade.");
    State state;
    auto events = query("SELECT kind,value FROM career_event ORDER BY kind");
    int status;
    while ((status = api.step(events.get())) == SQLITE_ROW) {
        const auto kind = v1::Event(integer(events.get(), 0));
        const int value = integer(events.get(), 1);
        v1::apply(state, kind, value);
        visit(kind, value);
    }
    if (status != SQLITE_DONE)
        throw std::runtime_error("Falha ao ler o histórico da carreira.");
    return state;
}

inline State inspect(const fs::path &file) {
    return inspect(file, [](v1::Event, int) {});
}

// Inspect the directory entry itself, including dangling links. Check ancestors
// from the root first so that no operation follows a junction to another profile.
inline DWORD attributes(const fs::path &entry) {
    HANDLE h = CreateFileW(entry.c_str(), FILE_READ_ATTRIBUTES,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND)
            return INVALID_FILE_ATTRIBUTES;
        throw std::runtime_error("Não foi possível verificar o caminho da carreira.");
    }
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandle(h, &info) != FALSE;
    CloseHandle(h);
    if (!ok || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
        throw std::runtime_error("Caminho de carreira com link ou junção não permitido.");
    return info.dwFileAttributes;
}

inline bool plainPath(const fs::path &path) {
    if (path.empty() || path.native().find(L'\0') != std::wstring::npos)
        throw std::invalid_argument("Caminho da carreira inválido.");
    const auto full = fs::absolute(path);
    auto prefix = full.root_path();
    DWORD flags = attributes(prefix);
    for (const auto &part : full.relative_path()) {
        prefix /= part;
        flags = attributes(prefix);
    }
    return flags != INVALID_FILE_ATTRIBUTES;
}

inline bool databaseExists(const fs::path &path) {
    const bool present = plainPath(path);
    auto auxiliary = [&](const wchar_t *suffix) {
        const DWORD flags = attributes(path.native() + suffix);
        if (flags == INVALID_FILE_ATTRIBUTES)
            return false;
        if (!present || (flags & FILE_ATTRIBUTE_DIRECTORY))
            throw std::runtime_error("Arquivo auxiliar órfão na pasta da carreira.");
        return true;
    };
    const bool wal = auxiliary(L"-wal");
    const bool shared = auxiliary(L"-shm");
    const bool journal = auxiliary(L"-journal");
    if ((shared && !wal) || (journal && wal))
        throw std::runtime_error("Arquivos de transação incompatíveis na pasta da carreira.");
    if (present && !fs::is_regular_file(path))
        throw std::runtime_error("O caminho da carreira não é um arquivo regular.");
    return present;
}

inline void requireUnused(const fs::path &path) {
    if (databaseExists(path))
        throw std::runtime_error("O destino já tem um banco da carreira.");
}

// Create the staging directory exclusively beside the destination, so publication
// is a same-volume rename. Cleanup is limited to files this operation owns.
class Staging {
    static fs::path directory(const fs::path &parent) {
        static std::atomic<unsigned> serial{0};
        return parent / (L".riff-backup-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                         std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(serial++));
    }
    fs::path dir;

  public:
    const fs::path file;
    explicit Staging(const fs::path &parent) : dir(directory(parent)), file(dir / L"snapshot.sqlite3") {
        if (!fs::create_directory(dir))
            throw std::runtime_error("Não foi possível reservar a pasta temporária da carreira.");
    }
    Staging(const Staging &) = delete;
    Staging &operator=(const Staging &) = delete;
    ~Staging() {
        std::error_code ignored;
        try {
            if (plainPath(file))
                fs::remove(file, ignored);
            if (plainPath(dir))
                fs::remove(dir, ignored);
        } catch (...) {
            // Never follow a link substituted during cleanup.
        }
    }
};

inline State copyNew(const fs::path &source, const fs::path &destination, const State *expected = nullptr) {
    if (destination.filename().empty() || !databaseExists(source))
        throw std::invalid_argument("Arquivo de origem ausente ou caminho de cópia inválido.");
    requireUnused(destination);
    if (destination.has_parent_path())
        fs::create_directories(destination.parent_path());
    requireUnused(destination);
    Staging staged(destination.parent_path());
    requireUnused(staged.file);
    snapshot(source, staged.file);
    if (!databaseExists(staged.file))
        throw std::runtime_error("A cópia temporária desapareceu.");
    const State state = inspect(staged.file);
    // The backup may have changed after selection. Compare the snapshot being
    // published, not just the file that was inspected in the menu.
    if (expected && state != *expected)
        throw std::runtime_error("A cópia mudou. Confira os dados da banda novamente.");
    if (Store(staged.file, state).load() != state)
        throw std::runtime_error("O estado da cópia diverge da carreira.");
    if (!databaseExists(source) || !databaseExists(staged.file))
        throw std::runtime_error("A origem da cópia não está mais disponível.");
    requireUnused(destination);
    // Deliberately omit MOVEFILE_REPLACE_EXISTING, even after the existence check.
    if (!MoveFileExW(staged.file.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("Não foi possível publicar a carreira no destino escolhido.");
    return state;
}
} // namespace backup_detail

inline State createBackup(const std::filesystem::path &save, const std::filesystem::path &backup) {
    return backup_detail::copyNew(save, backup);
}

inline State restoreBackup(const std::filesystem::path &backup, const std::filesystem::path &save) {
    return backup_detail::copyNew(backup, save);
}

inline State restoreBackup(const std::filesystem::path &backup, const std::filesystem::path &save,
                           const State &expected) {
    return backup_detail::copyNew(backup, save, &expected);
}
} // namespace career
