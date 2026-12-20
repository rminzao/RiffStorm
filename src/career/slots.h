#pragma once
#include "backup.h"
#include <optional>
#include <utility>

namespace career {
class Slots {
    using Path = std::filesystem::path;
    Path root;

    static int milestone(const State &state) {
        switch (state.stage) {
        case Stage::Decision:
            return 0;
        case Stage::Garage:
            return 1;
        case Stage::Club:
            return state.guitar == 2 ? 3 : 2;
        case Stage::Complete:
            return 4;
        }
        throw std::runtime_error("Etapa da carreira inválida.");
    }

    Path primary(int index) const {
        if (index < 0 || index >= count)
            throw std::out_of_range("Vaga de carreira inválida.");
        Path folder = root;
        if (index)
            folder /= index == 1 ? "Banda2" : "Banda3";
        return folder / "carreira.sqlite3";
    }

    Path checkpointPath(int index, int mark) const {
        constexpr const char *names[] = {"01-decisao.sqlite3", "02-garagem.sqlite3", "03-guitarra.sqlite3",
                                         "04-bar.sqlite3"};
        return primary(index).parent_path() / "Backups" / names[mark - 1];
    }

    struct Checkpoint {
        Path file;
        State state;
    };

    // Prefer progress order to file modification times. A corrupt or foreign
    // checkpoint is never edited, and an older valid one is still usable.
    std::optional<Checkpoint> latest(int index, bool reportDamage) const {
        bool foundFile = false;
        for (int mark = 4; mark > 0; --mark) {
            const auto file = checkpointPath(index, mark);
            if (!backup_detail::databaseExists(file))
                continue;
            foundFile = true;
            try {
                const auto state = backup_detail::inspect(file);
                if (milestone(state) == mark)
                    return Checkpoint{file, state};
            } catch (const std::runtime_error &) {
                continue;
            } catch (const std::invalid_argument &) {
                continue;
            }
        }
        if (reportDamage && foundFile && !exists(index))
            throw std::runtime_error(
                "Há arquivos desta banda, mas nenhuma cópia válida. A vaga foi preservada.");
        return std::nullopt;
    }

    State restoreChecked(int index, const State *expected) const {
        const auto destination = primary(index);
        backup_detail::requireUnused(destination);
        const auto backup = latest(index, true);
        if (!backup)
            throw std::runtime_error("Nenhuma cópia válida para esta banda.");
        if (expected && backup->state != *expected)
            throw std::runtime_error("A cópia mudou. Confira os dados da banda novamente.");
        return restoreBackup(backup->file, destination, backup->state);
    }

  public:
    static constexpr int count = 3;

    explicit Slots(Path profile) : root(std::move(profile)) {}

    Path path(int index) const {
        const auto file = primary(index);
        backup_detail::databaseExists(file);
        return file;
    }

    bool exists(int index) const { return backup_detail::databaseExists(primary(index)); }

    std::optional<State> preview(int index) const {
        if (const auto copy = latest(index, true))
            return copy->state;
        return std::nullopt;
    }

    bool hasBackup(int index) const { return latest(index, false).has_value(); }

    State load(int index) const {
        const auto file = primary(index);
        if (!backup_detail::databaseExists(file))
            return {};
        return backup_detail::inspect(file);
    }

    bool checkpoint(int index) const {
        const auto state = load(index);
        const int mark = milestone(state);
        if (!mark)
            return false;
        const auto destination = checkpointPath(index, mark);
        if (backup_detail::databaseExists(destination)) {
            if (backup_detail::inspect(destination) != state)
                throw std::runtime_error("A cópia existente não corresponde ao progresso desta banda.");
            return false;
        }
        const auto source = path(index);
        // A second instance cannot advance the chapter while we name and copy
        // this milestone. An empty transaction never changes the primary.
        sqlite::Database db(source, sqlite::Open::Existing);
        sqlite::Transaction tx(db);
        if (sqlite::scalar(db, "SELECT coalesce(max(kind),0) FROM career_event") != mark)
            throw std::runtime_error("A banda avançou em outra janela. Atualize a carreira.");
        createBackup(source, destination);
        tx.commit();
        return true;
    }

    State restore(int index) const { return restoreChecked(index, nullptr); }
    State restore(int index, const State &expected) const { return restoreChecked(index, &expected); }
};
} // namespace career
