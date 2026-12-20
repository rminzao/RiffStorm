#include "base.h"
#include "../src/battle/cut_attempt.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using namespace battle;
using J = rhythm::Judgement;
using enum CutState;

Side attacker(const CutWindow &plan) {
    return plan.defender == Side::Player ? Side::Rival : Side::Player;
}

Duel prepare(const Chart &notes, int level, const CutWindow &plan, Arrangement version, bool charge = true) {
    Duel duel({level, 100, true}, {level, 100, true}, Duel::rounds(version));
    int previous = -1;
    for (const auto &note : notes) {
        if (note.t < plan.armAt - Duel::armAt || note.t >= plan.armAt || note.t == previous)
            continue;
        duel.judge(attacker(plan), note.t, J::Perfect);
        if (charge)
            duel.judge(plan.defender, note.t, J::Perfect);
        previous = note.t;
    }
    check(duel.advance(plan.armAt) && duel.view(plan.defender).charges == (charge ? 2 : 0),
          "Preparação da carga");
    return duel;
}

void availability(const Chart &notes, int level, const CutWindow &plan, Arrangement version) {
    auto empty = prepare(notes, level, plan, version, false);
    auto duel = prepare(notes, level, plan, version);
    CutAttempt cut(plan);
    check(!cut.reserve(duel) && empty.attack(attacker(plan), Power::Invert) && !cut.reserve(empty),
          "Reserva sem ataque ou sem carga");
    check(duel.attack(attacker(plan), Power::Invert), "Ataque inicial");
    const auto before = duel.view(plan.defender);
    check(cut.available(duel) && !cut.reserve(duel, before.charges) && !cut.reserve(duel, -1),
          "Carga comprometida foi reutilizada");
    duel.pause();
    check(!cut.reserve(duel), "Reserva com duelo pausado");
    duel.resume();
    cut.pause();
    check(!cut.reserve(duel), "Reserva com corte pausado");
    cut.resume();
    check(duel.view(plan.defender) == before && cut.reserve(duel, 1) && !cut.reserve(duel),
          "Reserva duplicada");
    check(duel.view(plan.defender) == before, "Saldo ou ataque alterado pelo observador");

    // The opponent may arm at the last millisecond of bar five, after the
    // first early press was legal. Keep ordinary defence, never sell a cut.
    for (int t : {plan.reserveUntil, plan.notes[0].t - 1}) {
        auto late = prepare(notes, level, plan, version);
        CutAttempt missed(plan);
        check(late.advance(t) && late.attack(attacker(plan), Power::Shake) && !missed.reserve(late),
              "Comando de ataque tardio ofereceu o corte");
        check(!missed.advance(t) && missed.state() == Expired && !missed.hits() && !missed.misses() &&
                  missed.resolvedAt() == plan.reserveUntil && !missed.blockOnly(),
              "Expiração sem reserva cobrou carga");
        const int base = plan.armAt - Duel::armAt;
        check(late.judge(plan.defender, plan.defenseAt, J::Good) &&
                  late.judge(plan.defender, base + 12500, J::Assisted) &&
                  late.advance(base + Duel::previewAt) && late.view(plan.defender).defense == Defense::Block,
              "Ataque tardio perdeu a defesa simples");
    }
}

void play(const Chart &score, int level, const CutWindow &plan, Arrangement version, bool assist, int mask,
          bool delayed) {
    const auto side = plan.defender;
    auto duel = prepare(score, level, plan, version);
    check(duel.attack(attacker(plan), Power::Steal) && duel.advance(plan.reserveUntil - 1),
          "Ataque de roubo");
    CutAttempt cut(plan);
    check(cut.reserve(duel) && cut.state() == Reserved && !cut.reserve(duel),
          "Último milissegundo válido de reserva");
    const auto before = duel.view(side);
    rhythm::Session player;
    player.reset({plan.notes[0], plan.notes[1]}, level, 0, false, assist);
    player.observe(true);
    Groups groups(duel, player.notes, player.notes);
    const int w = player.window();
    for (int i : {0, 1}) {
        const auto note = plan.notes[i];
        if (mask & (1 << i)) {
            rhythm::Keys buttons{};
            buttons[note.l] = true;
            player.step(note.t + (i == 0 ? -w : w), buttons);
        }
        player.step(note.t + w + 1, {});
    }
    const auto scoreBefore = player.score;
    const int hp = player.hp;
    check(groups.consume(side, player.events) == 2, "Dois ataques reais esperados");
    if (!delayed) {
        const int at = plan.notes[0].t + w + 1;
        check(groups.advance(at) && !cut.advance(at, groups.resolved()) && cut.hits() == (mask & 1) &&
                  cut.hits() + cut.misses() == 1 && !cut.advance(at, groups.resolved()),
              "Um ataque encerrou a preparação");
        cut.pause();
        check(!cut.advance(plan.expiresAt) && cut.paused() && cut.state() == Reserved &&
                  cut.resolvedAt() == -1 && cut.hits() + cut.misses() == 1,
              "A pausa cobrou o corte");
        cut.resume();
        check(!cut.advance(at - 1), "Relógio voltou atrás");
    }
    const int frame = plan.expiresAt + (delayed ? 400 : 0);
    check(groups.advance(frame), "Falha do relógio de grupos");
    const auto result = cut.advance(frame, groups.resolved());
    const bool success = mask == 3;
    const int count = (mask & 1) + (mask >> 1);
    const int at = plan.notes[1].t + w + !(mask & 2);
    check(result && result->defender == side && result->at == at && cut.resolvedAt() == at &&
              result->interrupted() == success && cut.state() == (success ? Interrupted : Failed) &&
              cut.hits() == count && cut.misses() == 2 - count && cut.blockOnly() == !success,
          "Resultado, custo ou horário incorreto");
    check(duel.view(side).charges == before.charges && player.score == scoreBefore && player.hp == hp &&
              player.mistakes == 2 - count && !cut.advance(frame, groups.resolved()) &&
              !cut.advance(plan.defenseAt),
          "Cobrança ou julgamento duplicado");
    if (!success) {
        const int base = plan.armAt - Duel::armAt;
        check(duel.judge(side, plan.defenseAt, J::Good) && duel.judge(side, base + 12500, J::Good) &&
                  duel.advance(base + Duel::previewAt) && duel.view(side).defense == Defense::Block,
              "A falha impediu o bloqueio comum");
    }
}

void edits(const Chart &score, int level, int round, Arrangement version, const CutWindow &plan) {
    auto altered = score;
    auto it = std::find(altered.begin(), altered.end(), plan.notes.front());
    check(it != altered.end() && it != altered.begin(), "Corte sem origem no mapa");
    const auto i = size_t(it - altered.begin());
    it->d = 100;
    check(!planCut(altered, level, round, version), "Aceitou sustentação de corte");
    *it = plan.notes.front();
    it[1].technique = rhythm::Technique::Hammer;
    check(!planCut(altered, level, round, version), "Quebrou um ligado do editor");
    it[1] = plan.notes.back();
    it[-1].l = it->l;
    it[-1].d = 500;
    check(!planCut(altered, level, round, version), "Reutilizou o botão ainda segurado");
    altered[i - 1] = score[i - 1];
    altered.erase(it);
    check(!planCut(altered, level, round, version), "Inventou uma palhetada ausente");
}

void timeouts(const Chart &score, int level, Arrangement version, const CutWindow &plan) {
    auto duel = prepare(score, level, plan, version);
    CutAttempt cut(plan);
    check(duel.attack(attacker(plan), Power::Riff) && cut.reserve(duel), "Reserva do riff");
    const int t = plan.notes[0].t;
    const array<GroupResult, 3> wrong{{
        {attacker(plan), t, t, J::Perfect, false},
        {plan.defender, -1, t, J::Wrong, false},
        {plan.defender, plan.notes[1].t, plan.expiresAt, J::Good, false},
    }};
    check(!cut.advance(plan.expiresAt - 1, wrong) && !cut.hits() && cut.misses() == 1,
          "Falha antecipada ou músico incorreto");
    const auto result = cut.advance(plan.expiresAt, wrong);
    check(result && result->cost == CutCost::Spend && cut.misses() == 2 && !cut.hits() &&
              !cut.advance(plan.expiresAt + 1),
          "Prazo final de corte não foi único");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        int pairs = 0;
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto score = song.load(level, true);
            checkRehearsalChart(score, level, version);
            for (int round = 0; round < Duel::rounds(version); ++round) {
                for (bool assist : {false, true}) {
                    const auto plan = planCut(score, level, round, version, assist);
                    check(plan && plan->defenseAt - rhythm::hitWindow(level, assist) > plan->expiresAt,
                          "Janela de corte indisponível");
                    availability(score, level, *plan, version);
                    timeouts(score, level, version, *plan);
                    if (assist)
                        edits(score, level, round, version, *plan);
                    for (int mask = 0; mask < 4; ++mask)
                        for (bool delayed : {false, true}) {
                            play(score, level, *plan, version, assist, mask, delayed);
                            ++pairs;
                        }
                }
            }
        }
        cout << "Cut attempts OK: " << pairs << " pairs, early/late, assisted, pause, repeat and no charge\n";
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
