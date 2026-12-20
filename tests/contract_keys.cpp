#include "partida.h"
#include "contract_keys.h"
#include "../src/career/betim_recap.h"
#include "../src/game/contract_arrangement.h"
#include <iostream>

namespace {
namespace edit = tour::arrangement;
namespace setshow = tour::setlist;
using edit::Route;
using enum Route;

setshow::History arrival() {
    using namespace career;
    using namespace career::betim;
    using enum v1::Event;
    constexpr std::array<itinerary::Record, 3> history{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(history);
    const auto visit = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(Reply::RehearseWithLia)
                           .duel(Result::Won, Slot::Saturday)
                           .finishOpening()
                           .leave(Exit::Radio);
    return recap::evidence(plan, visit)
        .record({events::Id::Contract, int(BeloHorizonte)})
        .record({events::Id::Depart});
}

struct Counts {
    int songs = 0, notes = 0, chords = 0, tails = 0, hammer = 0, pull = 0;
};

void play(Round &round, const Chart &notes, int level, int duration, Counts &counts) {
    // Round::reset also polls an input device. Only initialise its real
    // Session here. All subsequent playing goes through ordinary Keys.
    rhythm::Session &judge = round;
    judge.reset(notes, level, 0, false, true);
    judge.observe(true);
    contracttest::perform(round);
    check(round.msg.empty() && !sound.guitar.cheer && !sound.guitar.effect,
          "Os gestos foram enviados à camada sonora");
    const int score = round.score;
    input::LaneEvents lanes;
    lanes.advance(round, duration, Uint32(duration), {}, {});
    check(round.notes == notes && !round.failed && !round.mistakes && !round.broken && round.pct() == 100 &&
              round.hits == int(notes.size()) && round.best == round.hits && round.perfect == round.hits &&
              score > 0 && round.score == score && round.events.size() == notes.size(),
          "A última atualização perdeu acertos ou pontos");
    for (size_t i = 0; i < notes.size(); ++i) {
        const auto &note = notes[i];
        check(round.events[i] == rhythm::HitEvent{note.t, note.t, rhythm::Judgement::Perfect, int(i)},
              "Julgamento fora da grade do arranjo");
        counts.chords += i > 0 && note.t == notes[i - 1].t && (i == 1 || notes[i - 2].t != note.t);
        counts.tails += note.d > 0;
        counts.hammer += note.technique == rhythm::Technique::Hammer;
        counts.pull += note.technique == rhythm::Technique::Pull;
    }
    counts.notes += round.hits;
    ++counts.songs;
}

void city(const fs::path &root, Route route, int level, Counts &counts) {
    Round round;
    const std::array<std::string, 2> catalog{"Asfalto", "Betim"};
    std::optional<setshow::Controller> contract;
    if (route == BeloHorizonte)
        contract.emplace(arrival(), edit::program(route));
    for (size_t index = 0; index < (contract ? 2u : 1u); ++index) {
        const auto cut = edit::bounds(route, index);
        Song source;
        source.dir = root / cut.id;
        const auto notes = edit::trim(route, index, source.load(level, true));
        const int duration = edit::milliseconds(cut.outputFrames());
        setshow::Attempt retry;
        if (contract) {
            const auto initial = contract->start(catalog);
            rhythm::Session &idle = round;
            idle.reset(notes, level, 0, false, true);
            idle.step(duration, {});
            check(idle.failed && !idle.hits && idle.mistakes > 0, "Sem tocar também venceu em BH");
            contract->report({initial, initial->id, setshow::Outcome::Failed}, catalog);
            check(contract->phase() == setshow::Phase::Ready && contract->played() == index &&
                      !contract->proof(),
                  "A derrota liberou a próxima música ou o cachê");
            retry = contract->start(catalog);
            check(retry != initial && retry->index == index && retry->id == cut.id,
                  "Reinício não voltou à mesma faixa");
        }
        play(round, notes, level, duration, counts);
        if (contract) {
            contract->report({retry, retry->id, setshow::Outcome::Completed}, catalog);
            check(contract->played() == index + 1 && contract->proof().has_value() == (index == 1),
                  "Contrato encerrado fora de hora");
        }
    }
}

void run(const fs::path &root) {
    Counts counts;
    for (int level = 0; level < rhythm::levels; ++level)
        for (auto route : {BeloHorizonte, Divinopolis, SeteLagoas})
            city(root, route, level, counts);
    check(counts.songs == 20 && counts.hammer && counts.pull && counts.tails && counts.chords,
          "Faltou exercitar uma técnica nos mapas");
    check(!sound.id && !sound.crowdFrames && !sound.guitar.cheer && !sound.guitar.effect,
          "Áudio ativado no teste de teclas");
    cout << "Contract keys OK: " << counts.songs << " maps, " << counts.notes << " notes, " << counts.chords
         << " chords, " << counts.tails << " tails, " << counts.hammer << " hammer-ons, " << counts.pull
         << " pull-offs, 10 retries in BH\n";
}
} // namespace

int wmain(int argc, wchar_t *argv[]) {
    try {
        check(argc == 2, "Usage: contract_keys <Musicas>");
        run(argv[1]);
        return 0;
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
