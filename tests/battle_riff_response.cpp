#include "../src/battle/riff_response.h"
#include "../src/battle/groups.h"
#include "../src/battle/rehearsal_chart.h"
#include "base.h"
#include <iostream>
#include <string_view>

namespace {
using namespace battle;
using enum Side;
using Grade = rhythm::Judgement;

Duel armed(const Chart &notes, int level, int round, Arrangement version) {
    Duel duel({level, 100, true}, {level, 100, true}, Duel::rounds(version));
    const int base = Duel::introMs + round * Duel::roundMs;
    int last = -1, groups = 0;
    for (const auto &n : notes) {
        if (n.t < base || n.t == last)
            continue;
        check(duel.judge(Player, n.t, Grade::Perfect) && duel.judge(Rival, n.t, Grade::Perfect),
              "Falha ao carregar os dois lados");
        last = n.t;
        if (++groups == 4)
            break;
    }
    check(duel.advance(base + Duel::armAt) && duel.attack(round % 2 ? Player : Rival, Power::Riff),
          "Riff indisponível");
    return duel;
}

void turn(const Chart &notes, int level, int round, Arrangement version, bool assist) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const int start = base + Duel::impactEnd, end = base + Duel::replyEnd;
    const auto first = lower_bound(notes.begin(), notes.end(), Note{start, 0, 0});
    check(notes.end() - first >= 4, "Frase incompleta");
    rhythm::Session initial;
    initial.reset(notes, level, 0, false, assist);
    const int window = initial.window();
    initial.safeIntro = start;
    initial.step(start - window - 1, {});
    initial.observe(true);

    // Odd-numbered rounds send the riff directly to the player. Even rounds
    // require Jô to return it. Exercise both without reading her future tape.
    auto origin = armed(notes, level, round, version);
    auto returned = origin;
    const auto defender = round % 2 ? Rival : Player;
    check(returned.judge(defender, base + (level ? 12000 : 11500), Grade::Good) &&
              returned.judge(defender, base + 12500, Grade::Good), "Escudo incompleto");
    auto blocked = returned;
    check(returned.judge(defender, base + 13500, Grade::Perfect), "Devolução recusada");
    auto interrupted = origin;
    const int cutAt = base + Duel::guardAt + 500;
    check(interrupted.advance(cutAt) && interrupted.settleCut(defender, cutAt, CutResult::Interrupted),
          "Falha ao interromper a frase");
    for (auto hidden : {blocked, interrupted, round % 2 ? origin : returned})
        check(hidden.advance(start) && !riffResponse(hidden, initial),
              "Resposta revelada sem desafio para o jogador");

    auto ready = round % 2 ? returned : origin;
    check(ready.advance(start - window - 1) && !riffResponse(ready, initial), "Resposta invadiu a chamada");
    auto live = ready;
    check(live.advance(start) && riffResponse(live, initial).has_value(), "Resposta ausente");
    live.pause();
    check(!riffResponse(live, initial) && !live.advance(end), "Resposta avançou em pausa");
    live.resume();
    check(riffResponse(live, initial) && live.fail(Player) && !riffResponse(live, initial),
          "A meta sobreviveu à eliminação");

    // All sixteen hit/miss patterns, with early taps on the first legal ms
    // and rests that never ask the player to wait inside the next window.
    for (int mask = 0; mask < 16; ++mask) {
        auto player = initial;
        auto duel = ready;
        Groups groups(duel, notes, notes);
        auto step = [&](int ms, rhythm::Keys keys = {}) {
            player.step(ms, keys);
            groups.consume(Player, player.events);
            check(groups.advance(ms), "Relógio retrocedeu");
            const auto before = duel.view(Player);
            const auto cue = riffResponse(duel, player);
            check(before == duel.view(Player) && cue == riffResponse(duel, player), "Consulta alterou a frase");
            return cue;
        };
        int hits = 0, misses = 0;
        auto goal = [&] {
            return hits >= 3 ? RiffGoal::Met : misses >= 2 ? RiffGoal::OutOfReach : RiffGoal::Open;
        };
        for (int i = 0; i < 4; ++i) {
            const int stamp = first[i].t, early = stamp - window;
            if (i == 3 || (i == 1 && !level)) {
                for (int ms : {stamp - 500, early - 1}) {
                    const auto rest = step(ms);
                    check(rest && rest->restOnThree, "Pausa do três sumiu cedo");
                }
            } else if (i == 2 && level) {
                const auto rest = step(start + 1000);
                const auto after = step(start + 1500);
                check(rest && rest->restOnThree && after && !after->restOnThree, "Pausa fora do terceiro tempo");
            }
            if (mask & (1 << i)) {
                rhythm::Keys keys{};
                keys[first[i].l] = true;
                const auto pending = step(early, keys);
                if (i == 0)
                    check(!pending, "Primeira nota antecipou o painel");
                else
                    check(pending && !pending->restOnThree &&
                              pending->goal == (goal() == RiffGoal::Open ? RiffGoal::Pending : goal()),
                          "Pediu outra pressão ou creditou o toque antes do ataque");
                step(early + 1);
                ++hits;
            } else {
                const auto limit = step(stamp + window);
                check(limit && limit->goal == goal(), "Perda no último milissegundo válido");
                ++misses;
            }
            const auto response = step(stamp + ((mask & (1 << i)) ? 0 : window + 1));
            check(response && response->goal == goal() && duel.view(Player).replyHits == hits,
                  "Meta divergente dos grupos confirmados");
        }
        check(step(end - 1) && duel.view(Player).bonus == 0, "Crédito antes do fim da resposta");
        check(!step(end) && duel.view(Player).bonus == (hits >= 3 ? 4 : 0) && duel.view(Rival).bonus == 0,
              "Bônus final ou titular incorreto");
    }

    // A good finger plus a stray is a Session hit but a failed Duel group.
    auto contested = initial;
    Groups judge(ready, notes, notes);
    rhythm::Keys keys{};
    keys[first->l] = keys[(first->l + 1) % contested.lanes] = true;
    contested.step(start, keys);
    judge.consume(Player, contested.events);
    const int late = first[1].t + window + 1;
    contested.step(late, {});
    judge.consume(Player, contested.events);
    check(judge.advance(late) && contested.hits == 1 && !ready.view(Player).replyHits,
          "A tecla excedente deveria anular o grupo");
    const auto lost = riffResponse(ready, contested);
    check(lost && lost->goal == RiffGoal::OutOfReach, "O dedo premiado mascarou duas falhas");
    auto edited = contested;
    edited.notes[static_cast<std::size_t>(first - notes.begin())].d = 250;
    check(!riffResponse(ready, edited), "Sustentação julgada como palhetada simples");
}
} // namespace

int main(int argc, char **argv) {
    try {
        const auto version = argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage
                                                                            : Arrangement::Rehearsal;
        Song song;
        song.dir = fs::current_path();
        for (int level = 0; level < levels; ++level) {
            const auto notes = song.load(level, true);
            checkRehearsalChart(notes, level, version);
            for (int round = 0; round < Duel::rounds(version); ++round)
                for (bool assist : {false, true})
                    turn(notes, level, round, version, assist);
        }
        cout << "Riff response OK\n";
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
