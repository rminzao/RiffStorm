#pragma once
#include <windows.h>
#include <winsqlite/winsqlite3.h>
#include <bit>
#include <climits>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>

namespace career::sqlite {
// The campaign is optional. Loading the system copy here keeps the menus,
// editor and quick play usable even if Windows cannot provide SQLite.
class Library {
    HMODULE module = LoadLibraryExW(L"winsqlite3.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);

  public:
    Library() {
        if (!module)
            throw std::runtime_error("O SQLite do Windows não está disponível.");
    }
    Library(const Library &) = delete;
    Library &operator=(const Library &) = delete;
    ~Library() { FreeLibrary(module); }

    template <class Fn> Fn resolve(const char *name) const {
        FARPROC address = GetProcAddress(module, name);
        if (!address)
            throw std::runtime_error("Versão incompatível do SQLite do Windows.");
        return std::bit_cast<Fn>(address);
    }
};

struct Api {
    Library library;
#define RIFF_SQLITE(name)                                                                                    \
    decltype(&sqlite3_##name) name = library.resolve<decltype(&sqlite3_##name)>("sqlite3_" #name)
    RIFF_SQLITE(open16);
    RIFF_SQLITE(open_v2);
    RIFF_SQLITE(close_v2);
    RIFF_SQLITE(busy_timeout);
    RIFF_SQLITE(errmsg);
    RIFF_SQLITE(exec);
    RIFF_SQLITE(prepare_v2);
    RIFF_SQLITE(bind_int);
    RIFF_SQLITE(step);
    RIFF_SQLITE(column_int64);
    RIFF_SQLITE(column_type);
    RIFF_SQLITE(finalize);
#undef RIFF_SQLITE
};

enum class Open { Create, Existing };

class Database {
    friend class Statement;
    friend class Transaction;
    Api api;
    std::unique_ptr<sqlite3, decltype(api.close_v2)> handle{nullptr, api.close_v2};

    void check(int code) const {
        if (code != SQLITE_OK) {
            const char *message = handle ? api.errmsg(handle.get()) : "Falha ao abrir o arquivo";
            throw std::runtime_error(std::string("Carreira: ") + message);
        }
    }

  public:
    explicit Database(const std::filesystem::path &path, Open mode = Open::Create) {
        if (path.empty() || path.native().find(L'\0') != std::wstring::npos)
            throw std::invalid_argument("Caminho da carreira inválido.");
        if (mode == Open::Create && path.has_parent_path())
            std::filesystem::create_directories(path.parent_path());
        sqlite3 *raw = nullptr;
        int status;
        if (mode == Open::Existing) {
            const auto bytes = path.u8string();
            status = api.open_v2(reinterpret_cast<const char *>(bytes.c_str()), &raw, SQLITE_OPEN_READWRITE,
                                 nullptr);
        } else {
            status = api.open16(path.c_str(), &raw);
        }
        handle.reset(raw);
        check(status);
        check(api.busy_timeout(raw, 1500));
        exec("PRAGMA temp_store=MEMORY; PRAGMA synchronous=FULL; PRAGMA trusted_schema=OFF;");
    }

    void exec(const char *sql) const { check(api.exec(handle.get(), sql, nullptr, nullptr, nullptr)); }
};

class Statement {
    const Database &db;
    std::unique_ptr<sqlite3_stmt, decltype(db.api.finalize)> stmt;

  public:
    Statement(const Database &database, const char *sql) : db(database), stmt(nullptr, db.api.finalize) {
        sqlite3_stmt *raw = nullptr;
        const int status = db.api.prepare_v2(db.handle.get(), sql, -1, &raw, nullptr);
        stmt.reset(raw);
        db.check(status);
    }

    void bind(int index, int value) const { db.check(db.api.bind_int(stmt.get(), index, value)); }

    bool row() const {
        const int code = db.api.step(stmt.get());
        if (code == SQLITE_ROW)
            return true;
        if (code != SQLITE_DONE)
            db.check(code);
        return false;
    }

    int integer(int index) const {
        if (db.api.column_type(stmt.get(), index) != SQLITE_INTEGER)
            throw std::runtime_error("Tipo de dado inválido na carreira.");
        const auto value = db.api.column_int64(stmt.get(), index);
        if (value < INT_MIN || value > INT_MAX)
            throw std::runtime_error("Valor fora da faixa na carreira.");
        return int(value);
    }
};

inline int scalar(const Database &db, const char *sql) {
    Statement query(db, sql);
    if (!query.row())
        throw std::runtime_error("Cabeçalho da carreira ausente.");
    return query.integer(0);
}

class Transaction {
    const Database &db;
    bool pending = true;

  public:
    explicit Transaction(const Database &database) : db(database) { db.exec("BEGIN IMMEDIATE"); }
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;
    void commit() {
        db.exec("COMMIT");
        pending = false;
    }
    ~Transaction() {
        if (pending)
            db.api.exec(db.handle.get(), "ROLLBACK", nullptr, nullptr, nullptr);
    }
};
} // namespace career::sqlite
