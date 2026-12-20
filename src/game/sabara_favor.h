#pragma once
#include "../stage/sabara_reunion.h"
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

namespace tour::sabara {
enum class Page { Offer, Review, Done, Exit };

// The offer belongs to one settled trip. Deferring it only closes this menu.
// Opening another menu on that same history will offer the pending favor again.
class Menu {
    using History = career::betim::events::History;
    using Record = career::betim::festival::Record;
    using Reunion = riffstorm::stage::betim::sabara::Reunion;
    History log;
    std::optional<Record> afternoon;
    Reunion encounter;
    Page current = Page::Exit;

  public:
    explicit Menu(const History &history, std::optional<Record> memory = std::nullopt)
        : log(history), afternoon(std::move(memory)),
          encounter(riffstorm::stage::betim::sabara::reunion(log, afternoon)) {
        if (encounter.rejectedMemory)
            throw std::invalid_argument("A passagem de som não confere com a viagem até Sabará.");
        // Before settlement the stage returns an empty scene without
        // checking a Record. Do not pass an unrelated or unconfirmed
        // soundcheck through record() on a closed menu either.
        if (afternoon && !encounter.visible()) {
            const auto restored = career::betim::festival::Session::resume(log, *afternoon);
            if (!std::ranges::equal(log.events(), restored.history().events()))
                throw std::invalid_argument("A montagem com Jô não consta na viagem.");
        }
        if (encounter.help())
            current = Page::Offer;
    }

    const History &history() const { return log; }
    const std::optional<Record> &record() const { return afternoon; }
    const Reunion &scene() const { return encounter; }
    Page page() const { return current; }
    bool finished() const { return current == Page::Exit; }
    int count() const { return finished() ? 0 : current == Page::Done ? 1 : 2; }

    bool back() {
        if (finished())
            return false;
        current = current == Page::Review ? Page::Offer : Page::Exit;
        return true;
    }

    bool choose(int row) {
        if (row < 0 || row >= count())
            return false;
        if (current == Page::Offer) {
            if (row == 1)
                return back();
            current = Page::Review;
            return true;
        }
        if (row == 0)
            return back();

        // Only the second row on Review reaches this point. Rehearsal and
        // payment belong to the previous city and cannot be emitted here.
        auto helped = log.record(encounter.help().value());
        const auto done = riffstorm::stage::betim::sabara::reunion(helped, afternoon);
        log = std::move(helped);
        encounter = done;
        current = Page::Done;
        return true;
    }
};
} // namespace tour::sabara
