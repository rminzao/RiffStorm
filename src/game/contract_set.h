#pragma once
#include "contract_settlement.h"
#include <algorithm>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// In-memory rehearsal. The host supplies an ordered program with arrangement
// metadata and the exact catalog IDs currently playable. No duration guesses,
// file discovery or automatic substitution of songs.
namespace tour::setlist {
using career::betim::events::History;
using career::booking::Route;
using settlement::Outcome;
using Catalog = std::span<const std::string>;
enum class Amplifier { Unknown, Band, House };
enum class Cut { Other, ShortNoLongSolo, LongFullSolo };
enum class Phase { Ready, Playing, Complete, Exited };

struct Track {
    std::string id;
    Cut cut = Cut::Other;
    bool opensWithGarageChorus = false;
};

struct Program {
    Route route = Route::Decline;
    Amplifier amplifier = Amplifier::Unknown;
    std::vector<Track> tracks;
};

// Object identity distinguishes retries and separate shows even for the
// same song, route and position. The host returns this handle unchanged.
struct Play {
    Route route = Route::Decline;
    std::size_t index;
    std::string id;
};
using Attempt = std::shared_ptr<const Play>;

struct Report {
    Attempt attempt;
    std::string playedId;
    Outcome outcome = Outcome::Failed;
};

class Controller {
    using Record = career::betim::festival::Record;
    History arrival;
    Program program;
    std::optional<Record> afternoon;
    std::size_t finished = 0;
    Phase state = Phase::Ready;
    Attempt active;
    std::optional<settlement::Proof> completed;

    void verifyContract() const {
        const auto band = arrival.visit();
        const auto date = band ? band->date() : std::nullopt;
        if (!date || !date->departed() || date->receipt() || date->route() != program.route ||
            program.route == Route::Decline || program.tracks.empty())
            throw std::invalid_argument(
                "A data precisa estar em aberto, com chegada e repertório definidos.");
        if (program.route == Route::Divinopolis && !afternoon)
            throw std::invalid_argument("Confirme a escolha da tarde antes do festival.");
        if (afternoon) {
            if (program.route != Route::Divinopolis)
                throw std::invalid_argument("A escolha de Jô ou Lia pertence a Divinópolis.");
            const auto restored = career::betim::festival::Session::resume(arrival, *afternoon);
            if (!std::ranges::equal(restored.history().events(), arrival.events()))
                throw std::invalid_argument("A montagem ainda não foi registrada na chegada.");
        }
        const bool bh = program.route == Route::BeloHorizonte;
        if (program.amplifier != (bh ? Amplifier::House : Amplifier::Band))
            throw std::invalid_argument("Amplificação incompatível com a data.");
        if (bh && program.tracks.size() != 2)
            throw std::invalid_argument("A casa de BH pediu duas músicas curtas.");
        if (program.route == Route::Divinopolis && !program.tracks.front().opensWithGarageChorus)
            throw std::invalid_argument("O refrão da garagem abre o festival de Divinópolis.");

        bool fullSolo = false;
        for (const auto &song : program.tracks) {
            if (song.id.find_first_not_of(" \t\r\n") == std::string::npos ||
                song.id.find('\0') != std::string::npos ||
                std::ranges::count(program.tracks, song.id, &Track::id) != 1)
                throw std::invalid_argument("Identificador de catálogo vazio ou repetido.");
            if (song.cut != Cut::Other && song.cut != Cut::ShortNoLongSolo && song.cut != Cut::LongFullSolo)
                throw std::invalid_argument("Arranjo desconhecido.");
            if (bh && song.cut != Cut::ShortNoLongSolo)
                throw std::invalid_argument("BH precisa das versões curtas sem o solo comprido.");
            fullSolo |= song.cut == Cut::LongFullSolo;
        }
        if (program.route == Route::SeteLagoas && !fullSolo)
            throw std::invalid_argument("Falta a versão longa com solo inteiro de Sete Lagoas.");
    }

    void verifyTracks(Catalog playable) const {
        for (const auto &track : program.tracks)
            if (std::ranges::count(playable, track.id) != 1)
                throw std::invalid_argument("Faixa do repertório ausente ou ambígua no catálogo.");
    }

  public:
    Controller(const History &started, Program set, std::optional<Record> record = std::nullopt)
        : arrival(started), program(std::move(set)), afternoon(std::move(record)) {
        verifyContract();
    }
    Controller(const Controller &) = delete;
    Controller &operator=(const Controller &) = delete;

    Phase phase() const { return state; }
    const History &history() const { return arrival; }
    const Program &set() const { return program; }
    std::size_t played() const { return finished; }
    const std::optional<settlement::Proof> &proof() const { return completed; }

    [[nodiscard]] Attempt start(Catalog playable) {
        if (state != Phase::Ready)
            throw std::invalid_argument("A data não está pronta para iniciar outra faixa.");
        verifyTracks(playable);
        active = std::make_shared<const Play>(Play{program.route, finished, program.tracks.at(finished).id});
        state = Phase::Playing;
        return active;
    }

    void report(const Report &result, Catalog playable) {
        if (state != Phase::Playing || !active || result.attempt != active || result.playedId != active->id)
            throw std::invalid_argument("Resultado de outra faixa, data ou tentativa.");
        switch (result.outcome) {
        case Outcome::Failed:
            state = Phase::Ready; // replay the same song with a fresh attempt
            break;
        case Outcome::Abandoned:
            state = Phase::Exited;
            break;
        case Outcome::Completed:
            verifyTracks(playable);
            if (finished + 1 == program.tracks.size()) {
                completed.emplace(arrival, result.outcome, afternoon);
                state = Phase::Complete;
            } else {
                state = Phase::Ready;
            }
            ++finished;
            break;
        default:
            throw std::invalid_argument("Ensaio ou resultado inválido para o contrato.");
        }
        active.reset();
    }

    bool exit() {
        if (state == Phase::Complete || state == Phase::Exited)
            return false;
        active.reset();
        state = Phase::Exited;
        return true;
    }
};
} // namespace tour::setlist
