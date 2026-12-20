#pragma once
#include "contract_arrangement.h"
#include "../rhythm/session.h"
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace tour::garage {
using History = career::betim::events::History;
using setlist::Cut;
enum class Phase { Ready, Playing, Finished, Failed, Exited };

// The route is only a lookup key into the existing audio edits. A Take
// never starts a city visit, opens a box office or issues a show proof.
namespace detail {
constexpr career::booking::Route source(Cut cut) {
    using enum career::booking::Route;
    switch (cut) {
    case Cut::ShortNoLongSolo:
        return BeloHorizonte;
    case Cut::LongFullSolo:
        return SeteLagoas;
    default:
        throw std::invalid_argument("Escolha a versão curta ou a com solo.");
    }
}
} // namespace detail

[[nodiscard]] constexpr arrangement::Bounds bounds(Cut cut) {
    return arrangement::bounds(detail::source(cut), 0);
}

struct Take {
    Cut cut;
    setlist::Play music;
};
using Attempt = std::shared_ptr<const Take>;

class Controller {
    History origin;
    Phase state = Phase::Ready;
    std::optional<Cut> choice;
    Attempt active;
    const rhythm::Session *bound = nullptr;
    std::uint64_t lastGeneration = 0;

    Attempt begin(Cut cut, setlist::Catalog catalog) {
        setlist::Play track{detail::source(cut), 0, std::string(bounds(cut).id)};
        if (std::ranges::count(catalog, track.id) != 1)
            throw std::invalid_argument("Asfalto está ausente ou repetida no catálogo.");
        active = std::make_shared<const Take>(Take{cut, std::move(track)});
        bound = nullptr;
        choice = cut;
        state = Phase::Playing;
        return active;
    }

    void verify(const Attempt &attempt) const {
        if (state != Phase::Playing || !attempt || attempt != active)
            throw std::invalid_argument("A tomada não está mais em andamento.");
    }

  public:
    explicit Controller(const History &declined) : origin(declined) {
        const auto visit = origin.visit();
        const auto date = visit ? visit->date() : std::nullopt;
        if (!date || date->route() != career::booking::Route::Decline || date->departed() || date->receipt())
            throw std::invalid_argument("A garagem abre ao recusar todas as propostas.");
    }
    Controller(const Controller &) = delete;
    Controller &operator=(const Controller &) = delete;
    Controller(Controller &&) = default;
    Controller &operator=(Controller &&) = default;

    const History &history() const { return origin; }
    Phase phase() const { return state; }
    std::optional<Cut> selected() const { return choice; }
    Attempt current() const { return active; }

    [[nodiscard]] Attempt start(Cut cut, setlist::Catalog catalog) {
        if (state != Phase::Ready)
            throw std::invalid_argument("Volte à escolha da versão antes de trocar de arranjo.");
        return begin(cut, catalog);
    }

    // A restart gets a fresh token even if the same chart stays selected.
    [[nodiscard]] Attempt repeat(setlist::Catalog catalog) {
        if (!choice || state == Phase::Exited)
            throw std::invalid_argument("Ainda não há uma tomada para repetir.");
        return begin(*choice, catalog);
    }

    // Call after the host resets the round and before the first attack.
    // Keep the last generation across retries: the same Round often stays
    // at the same address, even across a cancelled, still untouched take.
    void bind(const Attempt &attempt, const rhythm::Session &game) {
        verify(attempt);
        if (bound || game.generation() <= lastGeneration || game.practice || game.failed ||
            game.notes.empty() || game.hits || game.mistakes || game.broken ||
            std::ranges::any_of(game.state, [](int value) { return value != 0; }))
            throw std::invalid_argument("Reinicie a partida antes de vincular a tomada.");
        bound = &game;
        lastGeneration = game.generation();
    }

    // Use the raw playback snapshot, never the offset-adjusted judge time.
    // Completion describes only the take. There is no acceptance threshold.
    bool report(const Attempt &attempt, std::string_view playedId, const rhythm::Session &game, int now,
                int duration, bool playing) {
        verify(attempt);
        if (bound != &game || lastGeneration != game.generation())
            throw std::invalid_argument("O resultado veio de outra partida.");
        const auto &source = active->music;
        const int frames = bounds(active->cut).outputFrames();
        const int floorMs = int(std::int64_t{frames} * 1000 / arrangement::rate);
        if (source.id != playedId || game.practice || game.notes.empty() ||
            (duration != floorMs && duration != arrangement::milliseconds(frames)))
            throw std::invalid_argument("Faixa ou duração incompatível com a tomada.");
        if (!game.failed &&
            (playing || now < duration || std::ranges::find(game.state, 0) != game.state.end() ||
             std::ranges::any_of(game.end, [](int t) { return t >= 0; })))
            return false;
        state = game.failed ? Phase::Failed : Phase::Finished;
        bound = nullptr;
        active.reset();
        return true;
    }

    // An interrupted load or cancelled take returns to the two versions.
    void cancel(const Attempt &attempt) {
        verify(attempt);
        back();
    }
    bool back() {
        if (state == Phase::Ready || state == Phase::Exited)
            return exit();
        bound = nullptr;
        active.reset();
        choice.reset();
        state = Phase::Ready;
        return true;
    }
    bool exit() {
        if (state == Phase::Exited)
            return false;
        bound = nullptr;
        active.reset();
        choice.reset();
        state = Phase::Exited;
        return true;
    }
};
} // namespace tour::garage
