#include "base.h"
#include "../src/battle/opponent.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/battle/string_effect.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Duel;
using battle::Groups;
using battle::Opponent;
using battle::Side;
using battle::StringCue;
using battle::StringEffect;
using battle::StringState;
using rhythm::Judgement;
using rhythm::Session;
constexpr Side player = Side::Player, rival = Side::Rival, block = Side::None;

void lifecycle(const Chart &chart, int level, Arrangement version, Side target, bool miss) {
    StringEffect effect(chart, level, version);
    Duel duel({level}, {level}, Duel::rounds(version));
    Groups groups(duel, chart, chart);
    auto advance = [&](int t) {
        check(groups.advance(t) && effect.advance(t, groups.resolved()), "Relógio de reparo");
    };
    check(!effect.available(-1) && !effect.available(Duel::rounds(version)) && !effect.preview(target),
          "Prévia fora das rodadas");
    for (int round = 0; round < Duel::rounds(version); ++round) {
        const int base = Duel::introMs + round * Duel::roundMs;
        const int preview = base + Duel::previewAt, start = base + Duel::impactAt,
                  end = base + Duel::impactEnd;
        const int second = start + (level ? 500 : 1500);
        const auto other = target == player ? rival : player;
        advance(preview - 1);
        check(effect.available(round) && !effect.preview(target) && effect.view(target) == StringCue{},
              "Aviso antes da defesa");
        advance(preview);
        effect.pause();
        check(!effect.preview(target) && !effect.advance(end), "Bloqueio na pausa");
        effect.resume();
        check(effect.preview(target) && !effect.preview(other) && effect.view(other) == StringCue{},
              "Alvo foi trocado após a defesa");
        if (target == block) {
            advance(end);
            check(effect.view(player) == StringCue{} && effect.view(rival) == StringCue{},
                  "Defesa bloqueada ativou o timbre");
            continue;
        }
        const auto cue = effect.view(target);
        check(cue.warning() && !cue.altered() && cue.startsAt == start && cue.endsAt == end &&
                  cue.picks == std::array{start, second} && cue.lane >= 0 &&
                  cue.lane < rhythm::rules[level].lanes,
              "Dados da prévia incompletos");
        auto emit = [&](Side side, int stamp, int at, Judgement result) {
            auto note = std::lower_bound(chart.begin(), chart.end(), Note{stamp, 0, 0});
            check(note != chart.end() && note->t == stamp && cue.lane != note->l &&
                      groups.record(side, {stamp, at, result, int(note - chart.begin())}),
                  "Palhetada real ausente");
        };
        emit(target, start, start - 30, Judgement::Perfect);
        emit(other, start, start - 10, Judgement::Perfect);
        advance(start);
        const auto first = effect.view(target);
        check(first.altered() && first.hits == 1 && first.results[0] == Judgement::Perfect &&
                  first.results[1] == Judgement::Idle && effect.view(other) == StringCue{},
              "Primeiro ataque duplicado");
        effect.pause();
        check(!effect.advance(end) && effect.view(target) == first, "A pausa não congelou o progresso");
        effect.resume();
        const int late = second + rhythm::hitWindow(level, true);
        emit(other, second, second, Judgement::Perfect);
        emit(target, second, late + int(miss), miss ? Judgement::Passed : Judgement::Assisted);
        advance(late + 1);
        const auto last = effect.view(target);
        check(last.hits == (miss ? 1 : 2) && last.altered() == miss &&
                  last.results[1] == (miss ? Judgement::Passed : Judgement::Assisted) &&
                  last.restoredAt == (miss ? -1 : late),
              "Reparo incorreto no segundo ataque");
        advance(end);
        const auto stopped = effect.view(target);
        check(!stopped.altered() && stopped.state == (miss ? StringState::Expired : StringState::Repaired) &&
                  stopped.restoredAt == (miss ? end : late) && !effect.advance(start),
              "Duração do timbre");
        advance(base + Duel::roundMs);
        check(effect.view(target) == StringCue{}, "Aviso da rodada anterior persistiu");
    }
}

// Physical button snapshots, independent from the monitor. Leave guard
// phrases silent in inversion rounds so Jô's attack really lands.
std::vector<Opponent::Transition> performance(const Session &human, bool invert) {
    std::vector<Opponent::Transition> inputs;
    for (auto it = human.notes.begin(); it != human.notes.end();) {
        const int stamp = it->t, offset = stamp - Duel::introMs;
        const int beat = offset % Duel::roundMs;
        const bool previous = invert && offset >= 0 && offset / Duel::roundMs % 2 == 0;
        const bool mirrored = previous && beat >= Duel::impactAt && beat < Duel::impactEnd;
        rhythm::Keys keys{};
        do {
            keys[mirrored ? human.lanes - 1 - it->l : it->l] = true;
            ++it;
        } while (it != human.notes.end() && it->t == stamp);
        if (previous && beat >= 11500 && beat <= 13500)
            continue;
        int at = stamp;
        if (!previous && offset >= 0) {
            if (beat == Duel::impactAt)
                at -= human.window();
            if (beat == Duel::impactAt + (human.level ? 500 : 1500))
                at += human.window();
        }
        inputs.push_back({at - 20, {}});
        inputs.push_back({at, keys});
    }
    return inputs;
}

struct Run {
    std::array<int, 12> stats{};
    std::vector<StringCue> cues;
    bool operator==(const Run &) const = default;
};

Run replay(const Chart &notes, int level, Arrangement version, Side target, bool assist, bool invert,
           bool irregular) {
    Duel duel({level}, {level}, Duel::rounds(version));
    Session human;
    human.reset(notes, level, 0, false, assist);
    Opponent jo(notes, level, 2019);
    human.safeIntro = jo.judge().safeIntro = Duel::introMs;
    human.observe(true);
    jo.judge().observe(true);
    Groups groups(duel, human.notes, jo.music().notes);
    StringEffect effect(notes, level, version);
    const auto tape = jo.replay();
    const auto inputs = performance(human, invert);
    const Session &rivalMusic = jo.music();
    std::size_t cursor = 0, frame = 0;
    constexpr int gaps[]{5, 311, 20, 4371, 61, 17};
    auto advance = [&](int until) {
        while (duel.time() < until) {
            const int tick = irregular ? gaps[frame++ % std::size(gaps)] : 5;
            const int t = std::min(until, duel.time() + tick);
            while (cursor < inputs.size() && inputs[cursor].ms <= t) {
                const auto &edge = inputs[cursor++];
                human.step(edge.ms, edge.keys);
            }
            human.step(t, human.held);
            check(jo.advance(t), "Fita de Jô");
            groups.consume(player, human.events);
            groups.consume(rival, jo.judge().events);
            check(groups.advance(t) && effect.advance(t, groups.resolved()), "Quadro do duelo");
        }
    };
    Run run;
    for (int r = 0; r < Duel::rounds(version); ++r) {
        const int base = Duel::introMs + r * Duel::roundMs;
        const bool previous = invert && r % 2 == 0;
        advance(base + Duel::armAt);
        if (previous)
            check(duel.attack(rival, battle::Power::Invert), "Jô não armou a inversão");
        advance(base + Duel::previewAt);
        if (previous) {
            const auto layout = duel.mapping(player, base + Duel::impactAt);
            check(layout.inverted, "A inversão anterior não ocorreu");
            human.mirror(base + Duel::impactAt, base + Duel::impactEnd, layout.penalty);
        } else {
            check(human.button(0, base + Duel::impactAt) == 0 && effect.preview(target),
                  "Reparo herdou botão invertido");
        }
        advance(base + Duel::impactEnd + 311);
        auto cue = effect.view(target);
        if (target == block || previous)
            check(effect.view(player) == StringCue{} && effect.view(rival) == StringCue{},
                  "Efeito bloqueado");
        else {
            check(!cue.altered() && cue.restoredAt <= cue.endsAt && cue.restoredAt >= cue.picks[1] &&
                      effect.view(target == player ? rival : player) == StringCue{},
                  "Restauração do timbre");
            const Session &source = target == player ? human : rivalMusic;
            for (int i = 0; i < 2; ++i) {
                const int stamp = cue.picks[i];
                auto note = std::lower_bound(notes.begin(), notes.end(), Note{stamp, 0, 0});
                check(note != notes.end() && note->t == stamp && cue.results[i] != Judgement::Idle &&
                          (cue.results[i] == Judgement::Passed) == (source.state[note - notes.begin()] == 2),
                      "Reparo divergente do julgamento real");
                if (target == player)
                    check(cue.results[i] == (assist ? Judgement::Assisted : Judgement::Good),
                          "Perda na borda da janela de acerto");
            }
        }
        run.cues.push_back(cue);
    }
    advance(duel.end());
    check(cursor == inputs.size() && jo.replay() == tape && !human.failed && !rivalMusic.failed &&
              human.mistakes == (invert ? 3 * Duel::rounds(version) / 2 : 0),
          "Alteração da entrada física");
    run.stats = {human.score,     human.hp,         human.hits,       human.combo,
                 human.power,     human.mistakes,   rivalMusic.score, rivalMusic.hp,
                 rivalMusic.hits, rivalMusic.combo, rivalMusic.power, rivalMusic.mistakes};
    return run;
}

void timing(const Chart &chart, int level, Arrangement version) {
    const auto end = std::lower_bound(chart.begin(), chart.end(), Note{Duel::duration(version), 0, 0});
    const Chart notes(chart.begin(), end);
    for (bool assist : {false, true})
        for (bool invert : {false, true}) {
            const auto baseline = replay(notes, level, version, block, assist, invert, false);
            for (Side target : {block, player, rival}) {
                auto steady = replay(notes, level, version, target, assist, invert, false);
                auto varying = replay(notes, level, version, target, assist, invert, true);
                check(steady == varying && steady.stats == baseline.stats,
                      "Pontuação ou avisos mudaram com o efeito ou o ritmo dos quadros");
            }
        }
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
            lifecycle(chart, level, version, block, false);
            for (Side side : {player, rival})
                for (bool miss : {false, true})
                    lifecycle(chart, level, version, side, miss);
            timing(chart, level, version);
            std::cout << diffName[level] << " " << Duel::rounds(version) << " rodadas OK\n";
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
