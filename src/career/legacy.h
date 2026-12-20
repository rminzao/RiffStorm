#pragma once
#include "backup.h"
#include "itinerary.h"

namespace career::legacy {
// Collect records only in local storage. A malformed final event or a failure
// while reading cannot expose a partial itinerary to the caller.
inline itinerary::Plan read(const std::filesystem::path &file) {
    if (!backup_detail::databaseExists(file))
        throw std::invalid_argument("Não há uma carreira v1 neste caminho.");
    std::array<itinerary::Record, 4> events{};
    std::size_t count = 0;
    const State verified =
        backup_detail::inspect(file, [&](v1::Event kind, int value) { events.at(count++) = {kind, value}; });
    itinerary::Plan plan(std::span<const itinerary::Record>{events}.first(count));
    if (plan.chapter() != verified)
        throw std::runtime_error("A projeção não confere com a carreira v1.");
    return plan;
}
} // namespace career::legacy
