#include "base.h"
#include "../src/battle/duel.h"
#include "../src/battle/opponent.h"
#include <iostream>

namespace {
using battle::Defense;
using battle::Duel;
using battle::Power;
using battle::Side;

// Exercise the authored sustains and chord transitions with an irregular host
// clock. The opponent's input tape must not depend on rendering cadence.
void compareReplays(int level, const Chart &notes) {
    battle::Opponent live(notes, level, 2006), stepwise(notes, level, 2006);
    check(live.replay() == stepwise.replay(), "Sequência de Jô mudou");
    for (int stamp = 0; stamp < 80000; stamp += 311)
        live.advance(stamp);
    live.advance(80000);
    for (int stamp = 0; stamp <= 80000; stamp += 5)
        stepwise.advance(stamp);
    const auto &a = live.music();
    const auto &b = stepwise.music();
    check(!a.failed && !b.failed && a.held == rhythm::Keys{} && b.held == rhythm::Keys{} &&
              std::find(a.state.begin(), a.state.end(), 0) == a.state.end(),
          "Fita de Jô incompleta no fim da segunda rodada");
    check(a.hits && a.hits == b.hits && a.mistakes == b.mistakes && a.score == b.score && a.best == b.best &&
              a.hp == b.hp && a.state == b.state,
          "A cadência mudou o resultado de Jô");
}

// The generated chart is the sole source of onsets for both musicians.
// A fully played chord is judged once, irrespective of the number of lanes.
void playMap(int level, const Chart &notes, bool defend) {
    Duel duel({level}, {level}, 2);
    rhythm::Session session;
    session.reset(notes, level);
    constexpr Side player = Side::Player, rival = Side::Rival;
    int attacks[2]{}, guards[2]{}, replies[2]{};
    bool armed[2]{};
    int previews = 0;
    for (size_t i = 0; i < notes.size();) {
        const int t = notes[i].t;
        rhythm::Keys keys{};
        while (i < notes.size() && notes[i].t == t)
            keys[notes[i++].l] = true;
        session.step(t - 20, {});
        auto hit = session.step(t, keys);
        check(hit.last == rhythm::Judgement::Perfect && session.hits == int(i), "Ataque incompleto");
        // A rest in the chart must never skip the checkpoint on the audio clock.
        while (previews < 2 && t >= 30000 + previews * Duel::roundMs) {
            const int deadline = 30000 + previews * Duel::roundMs;
            check(duel.advance(deadline), "Relógio do aviso");
            const auto view = duel.view(previews == 0 ? player : rival);
            if (defend)
                check(view.defense == Defense::Block && !view.warning, "Defesa incompleta");
            else
                check(view.warning && view.startsAt == deadline + 4000, "Aviso menor que quatro segundos");
            ++previews;
        }
        check(duel.advance(t), "Tempo fora da grade");
        if (t < Duel::introMs)
            continue;
        const auto round = (t - Duel::introMs) / Duel::roundMs;
        const int local = (t - Duel::introMs) % Duel::roundMs;
        const auto attacker = round == 0 ? rival : player;
        const auto target = round == 0 ? player : rival;
        if (local < 8000) {
            check(duel.judge(player, t, hit.last) && duel.judge(rival, t, hit.last), "Carga fora da frase");
            ++attacks[round];
        } else if (local == 8000) {
            check(duel.view(attacker).charges == 2, "Faltou carga");
            armed[round] = duel.attack(attacker, Power::Riff);
            check(armed[round] && duel.view(target).warning, "Faltou aviso");
        } else if (local < 14000) {
            if (duel.judge(target, t, defend ? hit.last : rhythm::Judgement::Passed))
                ++guards[round];
        } else if (local >= 22000 && local < 26000 && duel.judge(target, t, hit.last)) {
            ++replies[round];
        }
    }
    check(previews == 2, "Aviso ausente");
    session.step(duel.end(), {});
    duel.advance(duel.end());
    check(session.pct() == 100 && !session.mistakes && !session.broken, "Falha ao tocar o mapa");
    constexpr int groups[] = {12, 16, 16, 20, 24};
    for (int index : {0, 1}) {
        check(attacks[index] == groups[level] && armed[index] && guards[index] == 3, "Grade divergente");
        check(replies[index] == (defend ? 0 : 4), "Quantidade de respostas inválida");
    }
    for (auto side : {player, rival})
        check(duel.view(side).bonus == (defend ? 0 : 4), "Bônus incorreto");
}
} // namespace

int main() {
    try {
        Song song;
        song.dir = fs::current_path();
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto notes = song.load(level);
            compareReplays(level, notes);
            for (bool defend : {false, true})
                playMap(level, notes, defend);
            std::cout << diffName[level] << " " << notes.size() << " OK\n";
        }
    } catch (const std::exception &err) {
        std::cerr << err.what() << "\n";
        return 1;
    }
}
