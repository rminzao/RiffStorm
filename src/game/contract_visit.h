#pragma once
#include "contract_arrangement.h"
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

namespace tour::contract {
// A movable rehearsal owned by one host Run. The set controller itself is
// non-copyable so a live attempt and its proof cannot fork into two shows.
class Visit {
    using History = career::betim::events::History;
    using Record = career::betim::festival::Record;
    using Gate = career::sete::Gate;
    std::optional<Record> afternoon;
    std::optional<Gate> tickets;
    std::unique_ptr<setlist::Controller> performance;
    setlist::Attempt active;
    std::optional<settlement::Controller> desk;

    static setlist::Program program(const History &arrival, const std::optional<Gate> &gate) {
        const auto band = arrival.visit();
        const auto date = band ? band->date() : std::nullopt;
        if (!date || !date->route() || !date->departed() || date->receipt())
            throw std::invalid_argument("Chegue à cidade com uma data em aberto antes de iniciar o show.");
        return arrangement::program(*date->route(), gate ? &*gate : nullptr);
    }

  public:
    explicit Visit(const History &arrival, std::optional<Record> record = std::nullopt,
                   std::optional<Gate> gate = std::nullopt)
        : afternoon(std::move(record)), tickets(std::move(gate)),
          performance(std::make_unique<setlist::Controller>(arrival, program(arrival, tickets), afternoon)) {}

    const setlist::Controller &set() const { return *performance; }
    const std::optional<Record> &record() const { return afternoon; }
    const History &history() const { return desk ? desk->history() : set().history(); }
    bool hasSettlement() const { return desk.has_value(); }
    settlement::Controller &settlement() { return desk.value(); }
    const settlement::Controller &settlement() const { return desk.value(); }

    [[nodiscard]] setlist::Attempt start(setlist::Catalog playable) {
        active = performance->start(playable);
        return active;
    }
    setlist::Attempt current() const { return active; }

    // The playback owner returns its original token AND the actual played
    // catalog ID. An old completion cannot finish a retry of the same song.
    void report(const setlist::Report &result, setlist::Catalog playable) {
        performance->report(result, playable);
        active.reset();
        if (set().phase() == setlist::Phase::Complete)
            desk.emplace(set().history(), set().proof().value(), tickets);
    }

    // A load error has no decoded song ID. Discard only the affected
    // attempt, leaving the same track ready even if the catalog changed.
    void audioFailed(const setlist::Attempt &attempt) {
        if (!attempt || attempt != active)
            throw std::invalid_argument("A falha de áudio veio de outra tentativa.");
        report({attempt, attempt->id, settlement::Outcome::Failed}, {});
    }

    [[nodiscard]] setlist::Attempt restart(setlist::Catalog playable) {
        audioFailed(active);
        return start(playable);
    }

    bool exit() {
        if (desk)
            return desk->back();
        active.reset();
        return performance->exit();
    }
};
} // namespace tour::contract
