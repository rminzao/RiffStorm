#pragma once
#include "betim.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <unordered_map>

namespace career::betim::calendar {
using CivilDate = std::chrono::year_month_day;
enum class Kind { OriginalDuel = 1, CompletedShow, Rehearsal, Duel, Abandoned, Travel };

// One career's ordered campaign history. A completed show's key is its stable
// performance ID. Travel and unsuccessful attempts have separate event IDs.
// Sequence breaks ties on the same civil date and is never inferred from IDs.
struct Entry {
    std::int64_t id{};
    Kind kind{};
    CivilDate day{};
    bool operator==(const Entry &) const = default;
};

class Calendar {
    std::optional<SinceDuel> elapsedTime;

    // Anchor every anniversary to the original day. Clamp only in a month
    // that lacks that day. Jan 31 -> Feb 28/29 -> Mar 31 -> Apr 30.
    static int fullMonths(CivilDate from, CivilDate to) {
        const auto start = from.year() / from.month();
        const auto end = to.year() / to.month();
        const auto anniversary = (std::min)(from.day(), (end / std::chrono::last).day());
        return int((end - start).count()) - (to.day() < anniversary ? 1 : 0);
    }

  public:
    Calendar(std::optional<CivilDate> today, std::span<const Entry> entries) {
        if (today && !today->ok())
            throw std::invalid_argument("Data atual da turnê inválida.");
        std::unordered_map<std::int64_t, Entry> seen;
        std::optional<CivilDate> duel, previous;
        int shows = 0;
        for (const auto &entry : entries) {
            if (entry.id <= 0 || !entry.day.ok() || (today && entry.day > *today))
                throw std::invalid_argument("Evento sem identificação ou fora do calendário.");
            const auto [found, added] = seen.emplace(entry.id, entry);
            if (!added) {
                if (found->second != entry)
                    throw std::invalid_argument("O mesmo evento recebeu datas ou resultados diferentes.");
                continue;
            }
            if (previous && entry.day < *previous)
                throw std::invalid_argument("A cronologia da turnê está fora de ordem.");
            previous = entry.day;
            switch (entry.kind) {
            case Kind::OriginalDuel:
                if (duel)
                    throw std::invalid_argument("O duelo original já consta no calendário.");
                duel = entry.day;
                break;
            case Kind::CompletedShow:
                if (duel) {
                    if (shows == (std::numeric_limits<int>::max)())
                        throw std::overflow_error("Quantidade de apresentações acima do limite.");
                    ++shows;
                }
                break;
            case Kind::Rehearsal:
            case Kind::Duel:
            case Kind::Abandoned:
            case Kind::Travel:
                break;
            default:
                throw std::invalid_argument("Tipo de evento de turnê desconhecido.");
            }
        }
        if (duel && today)
            elapsedTime = SinceDuel{fullMonths(*duel, *today), shows};
    }

    std::optional<SinceDuel> elapsed() const { return elapsedTime; }
    bool canRematch(const Visit &visit) const { return elapsedTime && visit.canRematch(*elapsedTime); }

    [[nodiscard]] Visit rematch(const Visit &visit, Result result) const {
        if (!elapsedTime)
            throw std::invalid_argument("Aguardando as datas do duelo e da turnê.");
        return visit.rematch(*elapsedTime, result);
    }
};
} // namespace career::betim::calendar
