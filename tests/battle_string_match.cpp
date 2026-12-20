#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Command;
using battle::Defense;
using battle::Duel;
using battle::Outcome;
using battle::Power;
using battle::Side;
using battle::StringCue;
using battle::StringState;
using rhythm::Keys;
using rhythm::Session;
using Match = battle::Match<Session>;
constexpr Side player = Side::Player, rival = Side::Rival;

// Play every real group on its beat, including both hands of a chord.
void play(Match &match, const Session &human, int begin, int end) {
    auto it = std::lower_bound(human.notes.begin(), human.notes.end(), Note{begin, 0, 0});
    while (it != human.notes.end() && it->t < end) {
        const int t = it->t;
        if (t - 20 >= match.duel.time())
            match.step(t - 20, {});
        Keys keys{};
        do {
            keys[human.button(it->l, t)] = true;
            ++it;
        } while (it != human.notes.end() && it->t == t);
        match.step(t, keys);
    }
}

// Round-two seeds, followed by round four. Resolve the real defence,
// including the 2019 Insano reversal in both arrangements.
struct Seeds {
    int block, reverse, direct;
};
constexpr Seeds seeds[]{{0, 2, 2019}, {2019, 3, 31}, {2019, 0, 61}, {2019, 0, 70}, {2, 2019, 30},
                        {1, 0, 2019}, {1, 2019, 3},  {2019, 5, 4},  {2, 2019, 38}, {4, 2019, 117}};
enum class Play { Block, Direct, Return, Assisted, Miss };

void freeze(Match &match, const Session &human) {
    const auto &effect = match.stringEffect();
    match.pause();
    const auto a = effect.view(player), b = effect.view(rival);
    const int frozen = match.duel.time(), hp = human.hp;
    match.enqueue(frozen, Command::Next);
    match.step(frozen + 5000, {true});
    check(a == effect.view(player) && b == effect.view(rival) && match.duel.time() == frozen &&
              human.hp == hp,
          "A pausa avançou o reparo");
    match.resume();
}

auto stats(const Session &s, const Match &match, Side side) {
    return std::array{s.hp,
                      s.score,
                      s.combo,
                      s.best,
                      s.hits,
                      s.perfect,
                      s.mistakes,
                      s.power,
                      s.assisted,
                      s.broken,
                      match.attacks(side),
                      match.perfectAttacks(side)};
}

auto scenario(const Chart &notes, int level, Arrangement version, int round, Play mode, bool enabled) {
    const auto &bank = seeds[round / 2 * rhythm::levels + level];
    const bool block = mode == Play::Block, direct = mode == Play::Direct;
    const int seed = block ? bank.block : direct ? bank.direct : bank.reverse;
    const Side target = !enabled || block ? Side::None : direct ? rival : player;
    const int base = Duel::introMs + round * Duel::roundMs;
    const int arm = base + Duel::armAt + 500, preview = base + Duel::previewAt;
    const int first = base + Duel::impactAt, second = first + (level ? 500 : 1500);
    const int end = base + Duel::impactEnd;
    Session human;
    human.reset(notes, level, 0, false, true);
    Match match(human, 100, seed, false, version, enabled);
    const auto &effect = match.stringEffect();
    check(match.stringAvailable() == enabled, "Opção incorreta na passagem");
    play(match, human, 0, base + Duel::armAt);
    if (enabled) {
        match.enqueue(arm, Command::Previous);
        match.enqueue(arm, Command::Previous);
    } else {
        // A stale, manually supplied selection cannot bypass the opt-in.
        match.selected = Power::String;
    }
    match.enqueue(arm, Command::Arm);
    match.enqueue(arm, Command::Arm);
    play(match, human, base + Duel::armAt, preview);
    match.step(preview - 1, {});
    const auto guard = match.duel.view(player);
    check(guard.power == (enabled ? Power::String : Power::None) && guard.charges == (enabled ? 1 : 2) &&
              effect.view(player) == StringCue{} && effect.view(rival) == StringCue{},
          "Comando indisponível, cobrança dupla ou aviso antes da defesa");
    freeze(match, human);
    match.step(preview, {});
    const auto view = match.duel.view(player);
    const auto cue = effect.view(target);
    check(view.target == target && view.defense == (!enabled || direct ? Defense::None
                                                    : block            ? Defense::Block
                                                                       : Defense::Reverse),
          "Alvo incorreto após a defesa");
    for (Side side : {player, rival})
        check(effect.view(side).warning() == (target == side), "Aviso no lado errado");
    if (target != Side::None)
        check(cue.startsAt - preview == 4000 && cue.endsAt == end && cue.picks == std::array{first, second},
              "Aviso fora dos compassos da chamada");

    play(match, human, preview, first);
    auto hit = [&](int stamp, int at) {
        const auto note = std::lower_bound(notes.begin(), notes.end(), Note{stamp, 0, 0});
        check(note != notes.end() && note->t == stamp, "Palhetada ausente no mapa original");
        Keys keys{};
        keys[note->l] = true;
        match.step(at - 20, {});
        match.step(at, keys);
        if (at < stamp)
            match.step(stamp, keys);
        match.step(std::max(at, stamp) + 15, {});
    };
    const bool assist = mode == Play::Assisted;
    hit(first, first - (assist ? human.window() : 0));
    if (target == player)
        check(effect.view(player).hits == 1 && effect.view(player).altered() &&
                  match.duel.view(player).active,
              "Primeiro toque não registrado");
    freeze(match, human);
    const int due = second + (assist ? human.window() : 0);
    if (mode != Play::Miss)
        hit(second, due);
    match.step(second + 230, {});
    const auto after = effect.view(target);
    if (target == player && mode != Play::Miss)
        check(after.hits == 2 && after.restoredAt == due && after.state == StringState::Repaired &&
                  !match.duel.view(player).active,
              "Reparo não encerrou o efeito no segundo ataque");
    if (target == player && mode == Play::Miss)
        check(after.hits == 1 && after.altered() && after.restoredAt < 0 && match.duel.view(player).active,
              "Corda restaurada com uma palhetada");
    if (target == rival)
        check(after.hits == int(after.results[0] != rhythm::Judgement::Passed) +
                                int(after.results[1] != rhythm::Judgement::Passed) &&
                  after.altered() == (after.hits < 2) && match.duel.view(rival).active == after.altered(),
              "Reparo de Jô divergiu da fita");
    play(match, human, second + 231, end);
    match.step(end, {});
    const auto final = effect.view(target);
    check(!final.altered() && !match.duel.view(player).active && !match.extraNote(player) &&
              !match.extraNote(rival),
          "Efeito vazou na resposta");
    if (target != Side::None)
        check(final.restoredAt == (after.hits == 2 ? after.restoredAt : end), "Prazo de restauração");
    play(match, human, end, base + Duel::roundMs);
    match.step(base + Duel::roundMs, {});
    check(effect.view(player) == StringCue{} && effect.view(rival) == StringCue{} && human.notes == notes &&
              match.opponent().notes == notes && human.mistakes == int(mode == Play::Miss) && !human.failed &&
              !match.opponent().failed,
          "Mapa alterado ou punição extra");
    if (match.duel.time() == match.duel.end())
        check(!match.stringAvailable(), "Poder disponível no fim");
    return std::pair{stats(human, match, player), stats(match.opponent(), match, rival)};
}

void selection(Chart chart, int level, Arrangement version, int round, bool compatible) {
    const int base = Duel::introMs + round * Duel::roundMs;
    // An extra pick in bar 11 affects Difficulty only. A pick inside
    // the repair pair makes both powers unavailable, never the song.
    const Note edit{base + Duel::impactAt + (compatible ? 2250 : 250), 0, 0};
    chart.insert(std::lower_bound(chart.begin(), chart.end(), edit), edit);
    battle::checkRehearsalChart(chart, level, version);
    Session human;
    human.reset(battle::roundChart(chart, version), level);
    Match match(human, 100, 2019, false, version, true);
    if (round == 3) {
        match.enqueue(1, Command::Previous);
        match.enqueue(1, Command::Previous);
        play(match, human, 0, 80000);
        check(match.selected == Power::String, "Edição da rodada 4 afetou a rodada 2");
        match.step(80000, {});
        check(match.selected == (compatible ? Power::String : Power::Shake), "Seleção obsoleta na rodada 4");
    }
    match.selected = Power::Shake;
    const int at = base + Duel::armAt;
    play(match, human, round == 3 ? 80000 : 0, at);
    match.enqueue(at, Command::Next);
    match.enqueue(at, Command::Next);
    match.step(at, {});
    check(!match.extraAvailable() && match.stringAvailable() == compatible &&
              match.selected == (compatible ? Power::String : Power::Invert),
          "Seletor ignorou a edição");
    match.enqueue(at, Command::Previous);
    match.step(at, {});
    check(match.selected == Power::Riff, "Seleção em sentido inverso");
    match.selected = Power::String;
    match.enqueue(at, Command::Arm);
    match.step(at, {});
    check(match.duel.view(player).charges == (compatible ? 1 : 2), "Gasto indevido após edição");
}

void defaultSelector(const Chart &chart, int level, Arrangement version) {
    Session human;
    human.reset(battle::roundChart(chart, version), level);
    Match match(human, 100, 2019, false, version);
    match.enqueue(0, Command::Previous);
    match.enqueue(0, Command::Previous);
    match.step(0, {});
    check(!match.stringAvailable() && match.selected == Power::Difficulty, "Opção ligada por padrão");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        for (int level = 0; level < rhythm::levels; ++level) {
            const Chart chart = song.load(level, true);
            battle::checkRehearsalChart(chart, level, version);
            defaultSelector(chart, level, version);
            const Chart notes = battle::roundChart(chart, version);
            for (int round = 1; round < Duel::rounds(version); round += 2) {
                for (bool valid : {false, true})
                    selection(chart, level, version, round, valid);
                for (Play play : {Play::Block, Play::Direct, Play::Return, Play::Assisted, Play::Miss})
                    check(scenario(notes, level, version, round, play, true) ==
                              scenario(notes, level, version, round, play, false),
                          "Efeito alterou o resultado musical");
                std::cout << diffName[level] << " R" << round + 1 << " OK\n";
            }
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}