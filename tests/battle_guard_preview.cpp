#include "../src/battle/guard_preview.h"
#include "../src/battle/rehearsal_chart.h"
#include "base.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using Grade = rhythm::Judgement;

Duel charged(const Chart &notes, int level, int round, Arrangement version, bool defend = true) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const Side from = round % 2 ? Player : Rival;
    Duel duel({level, 100, true}, {level, 100, true}, Duel::rounds(version));
    int previous = -1;
    for (const auto &n : notes) {
        if (n.t < base || n.t == previous)
            continue;
        if (n.t >= base + Duel::armAt)
            break;
        previous = n.t;
        for (auto side : {Player, Rival})
            if (defend || side == from)
                check(duel.judge(side, n.t, Grade::Perfect), "Ataque de carga fora da grade");
    }
    check(duel.advance(base + Duel::armAt) && duel.view(from).charges == 2, "Falta carga de ataque");
    return duel;
}

// Let Session expire the first two groups on the audio clock. A remaining
// gem can still earn song points even after it can no longer buy a block.
void deadlines(Duel duel, const Chart &notes, int level, bool assist, const GuardPlans &plans,
               const array<int, 3> &stamps, bool firstHit) {
    rhythm::Session human;
    human.reset(notes, level, 0, false, assist);
    human.safeIntro = stamps[0];
    human.step(stamps[0] - human.window() - 1, {});
    human.observe(true);
    Groups groups(duel, human.notes, human.notes);
    auto tick = [&](int ms, rhythm::Keys keys = {}) {
        human.step(ms, keys);
        groups.consume(Player, human.events);
        check(groups.advance(ms), "Relógio da guarda parou");
    };
    if (firstHit)
        tick(stamps[0], {false, false, true});
    const int limit = stamps[firstHit ? 2 : 1] + human.window();
    tick(limit);
    const auto last = guardPreview(duel, plans, nullptr, assist, human.state);
    check(last && !last->canReverse && !guardImpossible(duel, plans, assist, human.state),
          "Bloqueio encerrado na margem inclusiva");
    tick(limit + 1);
    check(duel.view(Player).guardHits == int(firstHit) &&
              !guardPreview(duel, plans, nullptr, assist, human.state) &&
              guardImpossible(duel, plans, assist, human.state),
          "Escudo acionável sem duas notas alcançáveis");
    duel.pause();
    check(!guardImpossible(duel, plans, assist, human.state), "Falha visível em pausa");
    duel.resume();
    if (!firstHit) {
        tick(stamps[2], {true});
        check(human.hits == 1 && duel.view(Player).guardHits == 1 &&
                  guardImpossible(duel, plans, assist, human.state),
              "A pista perdeu a última nota junto com o escudo");
    }
}

void inspect(const Chart &notes, int level, int round, Arrangement version, bool assist,
             const GuardPlans &plans) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const auto from = round % 2 ? Player : Rival;
    const auto to = round % 2 ? Rival : Player;
    const auto cut = planCut(notes, level, round, version, assist);
    check(cut && cut->defender == to, "Corte sem defensor");
    auto duel = charged(notes, level, round, version);
    const auto expected = array{base + (level ? 12000 : 11500), base + 12500, base + 13500};
    auto see = [&](const Duel &d, const CutAttempt *pending = nullptr) {
        return guardPreview(d, plans, pending, assist);
    };
    auto blank = duel;
    blank.advance(base + Duel::guardAt);
    check(!see(blank), "Escudo sem ataque");
    if (from == Player) {
        auto healing = duel;
        check(healing.attack(from, Power::Improv), "Recuperação não armada");
        healing.advance(base + Duel::guardAt);
        check(!see(healing), "Escudo indevido contra Improviso");
    }
    const auto power = from == Player ? Power::Riff : Power::Invert;
    check(duel.attack(from, power) && !see(duel), "O aviso invadiu a escolha de poder");
    for (const bool success : {false, true}) {
        auto attempt = duel;
        CutAttempt reservation(*cut);
        check(reservation.reserve(attempt), "Reserva recusada");
        const int first = cut->notes[0].t, second = cut->notes[1].t;
        attempt.advance(first);
        check(!see(attempt, &reservation), "Dois pedidos simultâneos");
        attempt.advance(second);
        const array picks{GroupResult{to, first, first, Grade::Good, false},
                          GroupResult{to, second, second, success ? Grade::Perfect : Grade::Wrong, false}};
        const auto receipt = reservation.advance(second, picks);
        check(receipt && receipt->interrupted() == success &&
                  attempt.settleCut(to, receipt->at, success ? CutResult::Interrupted : CutResult::Failed),
              "Falha na liquidação do corte");
        const auto guard = see(attempt, &reservation);
        check(success ? !guard : guard && !guard->canReverse && attempt.view(to).charges == 1,
              "Corte interrompido ou falha com devolução indevida");
    }

    auto empty = charged(notes, level, round, version, false);
    check(empty.attack(from, power), "Sem ataque contra músico sem carga");
    empty.advance(base + Duel::guardAt);
    const auto block = see(empty);
    check(block && !block->canReverse, "Saldo zero ainda devolve");
    check(empty.judge(to, expected[0], Grade::Good) && empty.judge(to, expected[1], Grade::Good) &&
              !see(empty) && !guardImpossible(empty, plans, assist),
          "Pediu outra nota com bloqueio garantido e sem carga");
    for (const auto &pick : cut->notes) {
        check(!duel.judge(to, pick.t, Grade::Perfect), "Corte contou como defesa");
        const auto before = duel.view(to);
        const auto guard = see(duel);
        const auto direct = guardPreview(duel, notes, level, nullptr, assist);
        check(guard && direct && guard->defender == to && guard->canReverse && !before.guardHits &&
                  guard->notes == direct->notes && before == duel.view(to),
              "Prévia incoerente ou alterou o duelo");
        for (int i = 0; i < 3; ++i)
            check(guard->notes[i] == Note{expected[i], 2 - i, 0}, "Botão ou instante do escudo incorreto");
    }
    duel.pause();
    check(!see(duel), "Escudo ativo em pausa");
    duel.resume();
    if (to == Player) {
        for (bool firstHit : {false, true})
            deadlines(duel, notes, level, assist, plans, expected, firstHit);
        duel.setReturn(false);
        const auto simple = see(duel);
        check(simple && !simple->canReverse, "Ignorou preferência de bloqueio simples");
        duel.setReturn(true);
        auto miss = duel;
        const int due = expected[0] + rhythm::hitWindow(level, assist);
        miss.advance(due);
        check(see(miss).value().canReverse, "Primeira janela encurtada");
        miss.advance(due + 1);
        check(!see(miss).value().canReverse, "A primeira defesa passou");
        // One success so far can be either slot. The missed first pick must
        // not light a return again while the second deadline is still open.
        for (bool stray : {false, true}) {
            auto play = duel;
            rhythm::Session human;
            human.reset(notes, level, 0, false, assist);
            human.safeIntro = expected[0];
            human.step(expected[0] - human.window() - 1, {});
            human.observe(true);
            Groups groups(play, human.notes, human.notes);
            if (stray) {
                // One correct finger and a stray press. The Session keeps
                // the finger, yet Groups rejects this musical attack.
                human.step(expected[0], {true, false, true});
                human.step(expected[0] + 45, {});
            }
            human.step(expected[1], {false, true});
            groups.consume(Player, human.events);
            check(groups.advance(expected[1]) && play.view(Player).guardHits == 1,
                  "Apenas o segundo ataque deveria contar");
            const auto lost = guardPreview(play, plans, nullptr, assist, human.state);
            check(lost && !lost->canReverse, "Voltou a sugerir devolução após erro");
            const std::span<const int> state = human.state;
            check(!guardPreview(play, plans, nullptr, assist, state.first(state.size() - 1)),
                  "Vetor de outro mapa");
            const int early = expected[2] - human.window();
            human.step(early, {true});
            groups.consume(Player, human.events);
            check(groups.advance(early) && play.view(Player).guardHits == 1 &&
                      !guardPreview(play, plans, nullptr, assist, human.state) &&
                      !guardImpossible(play, plans, assist, human.state),
                  "Pediu outra pressão ou revelou uma decisão antes do terceiro ataque");
            check(groups.advance(expected[2]) && play.view(Player).guardHits == 2 &&
                      !guardPreview(play, plans, nullptr, assist, human.state),
                  "Bloqueio de duas notas não encerrou os pedidos");
        }
    } else {
        auto rival = duel;
        rival.advance(expected[1] + rhythm::hitWindow(level, false) + 1);
        check(!guardImpossible(rival, plans, assist), "Anunciou o resultado da defesa de Jô");
    }

    check(duel.judge(to, expected[0], Grade::Assisted) && duel.judge(to, expected[1], Grade::Good),
          "Defesa não aceita pelo juiz");
    const int last = expected[2] + rules[level].perfect;
    duel.advance(last);
    check(see(duel).value().canReverse, "Perfeito final encerrado cedo");
    auto late = duel;
    late.advance(last + 1);
    check(!see(late) && !guardImpossible(late, plans, assist),
          "A última nota ainda sugeriu escudo após o prazo de devolução");
    check(duel.judge(to, expected[2], Grade::Perfect), "Último ataque");
    duel.advance(base + Duel::previewAt);
    check(!see(duel) && duel.view(to).defense == Defense::Reverse, "A guarda não fechou no aviso");
}

void edits(const Chart &notes, int level, Arrangement version) {
    auto duel = charged(notes, level, 0, version);
    check(duel.attack(Rival, Power::Invert), "Inversão ausente");
    duel.advance(26000);
    const auto first = lower_bound(notes.begin(), notes.end(), Note{level ? 28000 : 27500, 0, 0});
    const auto offset = first - notes.begin();
    auto bad = [&](const Chart &other) {
        check(!guardPreview(duel, other, level), "Inventou uma guarda em mapa incompatível");
    };
    for (int i = 0; i < 3; ++i) {
        auto changed = notes;
        changed.erase(changed.begin() + offset + i);
        bad(changed);
        for (int change = 0; change < 4; ++change) {
            changed = notes;
            auto &n = changed[offset + i];
            if (change == 0)
                ++n.t;
            if (change == 1)
                n.d = 120;
            if (change == 2)
                n.technique = rhythm::Technique::Hammer;
            if (change == 3)
                n.l = rules[level].lanes;
            bad(changed);
        }
    }
    auto changed = notes;
    changed.erase(changed.begin() + offset - 1);
    bad(changed);
    changed = notes;
    changed.insert(changed.begin() + offset, Note{first->t, 0, 0});
    bad(changed);
    changed = notes;
    changed.insert(changed.begin() + offset + 2, Note{29000, 0, 0});
    bad(changed);
    changed = notes;
    changed[offset].l = 0;
    const auto recolored = guardPreview(duel, changed, level);
    check(recolored && recolored->notes.front().l == 0, "Substituiu botão escolhido no editor");
    check(!guardPreview(duel, notes, -1) && !guardPreview(duel, notes, levels), "Nível inválido");
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    int cases = 0;
    for (int level = 0; level < levels; ++level) {
        const auto chart = song.load(level, true);
        checkRehearsalChart(chart, level, version);
        const GuardPlans plans(chart, level, version);
        Duel intro({level}, {level}, Duel::rounds(version));
        intro.advance(12000);
        check(!guardPreview(intro, plans), "O aquecimento não tem escudo");
        for (int round = 0; round < Duel::rounds(version); ++round)
            for (bool assist : {false, true}) {
                inspect(chart, level, round, version, assist, plans);
                ++cases;
            }
        edits(chart, level, version);
    }
    cout << "Guard previews OK: " << cases << '\n';
}
} // namespace

int main(int argc, char **argv) {
    try {
        run(argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal);
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
