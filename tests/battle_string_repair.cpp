#include "base.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/battle/string_repair.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Duel;
using battle::GroupResult;
using battle::Groups;
using battle::planStringRepair;
using battle::Side;
using battle::StringRepair;
using battle::StringState;
using rhythm::Judgement;
using rhythm::Session;
constexpr Side player = Side::Player, rival = Side::Rival;

// Real Sessions judge both picks. The observer should accept these
// groups even though the main Duel has no power consuming them.
void performance(StringRepair repair, int level, bool assist, bool miss, bool delayed) {
    const Side target = repair.target(), other = target == player ? rival : player;
    const auto &picks = repair.picks();
    Session music;
    music.reset({picks[0], picks[1]}, level, 0, false, assist);
    music.observe(true);
    const int window = music.window();
    Duel duel({level}, {level});
    Groups groups(duel, music.notes, music.notes);
    check(repair.state(target) == StringState::Hidden && repair.advance(repair.previewMs()) &&
              repair.state(target) == StringState::Preview && repair.state(other) == StringState::Hidden,
          "Aviso no lado ou tempo errado");
    repair.pause();
    check(!repair.advance(repair.endMs()) &&
              !repair.record({target, picks[0].t, picks[0].t, Judgement::Good, true}),
          "Reparo avançou na pausa");
    repair.resume();
    auto feed = [&](int t, int lane) {
        rhythm::Keys keys{};
        if (lane >= 0)
            keys[lane] = true;
        music.step(t, keys);
        groups.consume(target, music.events);
    };
    auto flush = [&](int t) {
        const auto stats = std::array{music.hp, music.score, music.combo, music.mistakes, music.power};
        check(groups.advance(t), "Relógio de grupos");
        for (const auto &event : groups.resolved()) {
            auto foreign = event;
            foreign.side = other;
            check(!event.accepted && !repair.record(foreign) && repair.record(event) && !repair.record(event),
                  "Ataque alheio, repetido ou ignorado");
        }
        check(repair.advance(t) && repair.state(other) == StringState::Hidden &&
                  stats == std::array{music.hp, music.score, music.combo, music.mistakes, music.power},
              "Reparo afetou o outro lado ou a pontuação");
    };

    feed(picks[0].t - window, picks[0].l);
    feed(picks[0].t - window + 30, -1);
    if (!delayed) {
        flush(repair.start() - 1);
        check(!repair.hits(), "Reparo creditado antes da nota");
        flush(repair.start());
        check(repair.hits() == 1 && repair.state(target) == StringState::Broken, "Primeira palhetada");
    }
    const int second = picks[1].t + window;
    feed(second, miss ? -1 : picks[1].l);
    feed(second + 1, -1);
    if (!delayed) {
        flush(second + 1);
        check(repair.state(target) == (miss ? StringState::Broken : StringState::Repaired) &&
                  repair.restoredAt() == (miss ? -1 : second),
              "Reparo na borda tardia");
        flush(repair.endMs() - 1);
        check(miss == (repair.state(target) == StringState::Broken), "Tempo do efeito");
    }
    flush(repair.endMs() + (delayed ? 311 : 0));
    check(repair.hits() == (miss ? 1 : 2) && music.mistakes == int(miss) &&
              music.assisted == (assist ? music.hits : 0) &&
              repair.state(target) == (miss ? StringState::Expired : StringState::Repaired) &&
              repair.restoredAt() == (miss ? repair.endMs() : second) && !repair.advance(repair.start()),
          "O prazo ou o resultado dependeu do quadro");
}

void rejection(StringRepair repair) {
    const int t = repair.start();
    const auto target = repair.target();
    check(!repair.record({target, -1, t, Judgement::Wrong, false}) &&
              !repair.record({target, t, t - 1, Judgement::Perfect, true}) &&
              !repair.record({target, t, t, Judgement::Idle, false}) &&
              !repair.record({target, t + 1000, t + 1000, Judgement::Perfect, true}) &&
              !repair.record({target, t, t + 300, Judgement::Good, true}),
          "Evento fora da chamada aceito");
    check(repair.record({target, t, t, Judgement::Wrong, false}) &&
              !repair.record({target, t, t, Judgement::Perfect, true}),
          "Falha sobrescrita no mesmo ataque");
    const auto next = repair.picks()[1].t;
    check(repair.record({target, next, next, Judgement::Perfect, true}) && repair.hits() == 1 &&
              repair.advance(repair.endMs()) && repair.restoredAt() == repair.endMs(),
          "Reparo sem as duas notas");
}

void grade(const Chart &notes, int level, int round, Arrangement version) {
    const int start = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    auto make = [&](const Chart &chart, Side side) {
        return planStringRepair(chart, level, round, version, side);
    };
    check(!make(notes, Side::None), "Defesa bloqueada ativou reparo");
    for (Side target : {player, rival}) {
        auto repair = make(notes, target).value();
        const auto &picks = repair.picks();
        check(repair.start() == start && repair.previewMs() == start - 4000 &&
                  repair.endMs() == start + 4000 && repair.lane() >= 0 &&
                  repair.lane() < rhythm::rules[level].lanes && picks[0].l != repair.lane() &&
                  picks[1].l != repair.lane() && picks[1].t - picks[0].t == (level == 0 ? 1500 : 500),
              "Acesso às cordas intactas");
        for (const Note &n : picks)
            check(std::find(notes.begin(), notes.end(), n) != notes.end(), "Reparo inventou uma nota");
        for (bool assist : {false, true})
            for (bool miss : {false, true})
                for (bool delayed : {false, true})
                    performance(repair, level, assist, miss, delayed);
        rejection(repair);
    }
    Chart changed = notes;
    auto it = std::lower_bound(changed.begin(), changed.end(), Note{start, 0, 0});
    it[0].d = 150;
    check(!make(changed, player), "Cauda indevida na primeira palhetada");
    it[0].d = 0;
    it[1].technique = rhythm::Technique::Pull;
    check(!make(changed, player), "Ligado usado para reparar");
    it[1].technique = rhythm::Technique::Pick;
    it[-1].d = start - it[-1].t + 1;
    check(!make(changed, player), "Cauda entrou na chamada");
    changed = notes;
    Note inserted{start + 250, 0, 0};
    changed.insert(std::lower_bound(changed.begin(), changed.end(), inserted), inserted);
    check(!make(changed, player), "Intervalo curto demais na edição");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        for (int level = 0; level < rhythm::levels; ++level) {
            const Chart score = song.load(level, true);
            battle::checkRehearsalChart(score, level, version);
            check(!planStringRepair(score, level, -1, version, player) &&
                      !planStringRepair(score, level, Duel::rounds(version), version, player),
                  "Rodada fora do arranjo");
            for (int round = 0; round < Duel::rounds(version); ++round)
                grade(score, level, round, version);
            std::cout << diffName[level] << " " << Duel::rounds(version) << " chamadas OK\n";
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
