#include "../src/battle/riff_preview.h"
#include "../src/battle/groups.h"
#include "../src/battle/rehearsal_chart.h"
#include "base.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using Grade = rhythm::Judgement;

enum class Path { Open, Return, Block, Cut, FailedCut, Other };

Duel charge(const Chart &notes, int level, Arrangement version, int base) {
    Duel duel({level, 100, true}, {level, 100, true}, Duel::rounds(version));
    // Four consecutive real groups give both sides enough for this scenario.
    int last = -1, count = 0;
    for (const auto &n : notes) {
        if (n.t < base || n.t == last)
            continue;
        check(n.t < base + Duel::armAt && duel.judge(Player, n.t, Grade::Perfect) &&
                  duel.judge(Rival, n.t, Grade::Perfect),
              "Não foi possível carregar a partir da frase inicial");
        last = n.t;
        if (++count == 4)
            break;
    }
    check(duel.advance(base + Duel::armAt) && duel.view(Player).charges && duel.view(Rival).charges,
          "Cargas ausentes");
    return duel;
}

// Feed identical early taps to both musicians. The same phrase must not
// credit the caller, or pay the recipient before the original clock seals it.
void answer(Duel &duel, const RiffPlans &plans, const Chart &chart, const RiffPreview &reply, int level) {
    Groups groups(duel, chart, chart);
    const int early = reply.startsAt - rhythm::hitWindow(level, true);
    for (int i = 0; i < 3; ++i) {
        const auto &n = reply.notes[i];
        const auto it = lower_bound(chart.begin(), chart.end(), n);
        check(it != chart.end() && *it == n, "Resposta anunciada não pertence ao mapa");
        const GroupEvent input{n.t, i ? n.t : early, i ? Grade::Perfect : Grade::Assisted,
                               int(it - chart.begin())};
        for (auto side : {Player, Rival})
            check(groups.record(side, input), "Entrada retida pelo painel");
    }
    check(groups.advance(early) && riffPreview(duel, plans) == reply && !duel.view(reply.target).replyHits,
          "Toque adiantado encerrou a chamada");
    check(groups.advance(reply.startsAt - 1) && riffPreview(duel, plans) == reply,
          "A chamada perdeu seu último milissegundo");
    check(groups.advance(reply.startsAt) && !riffPreview(duel, plans) &&
              duel.view(reply.target).replyHits == 1,
          "A prévia competiu com a primeira resposta");
    check(groups.advance(reply.endsAt - 1) && duel.view(reply.target).replyHits == 3 &&
              !duel.view(reply.target).bonus && !riffPreview(duel, plans),
          "Bônus antes de fechar a frase");
    const auto other = reply.target == Player ? Rival : Player;
    check(groups.advance(reply.endsAt) && duel.view(reply.target).bonus == 4 && !duel.view(other).bonus &&
              !riffPreview(duel, plans),
          "Beneficiário da resposta incorreto");
}

void runPath(const Chart &chart, int level, int round, Arrangement version, const RiffPlans &plans,
             Path path) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const auto attacker = round % 2 ? Player : Rival;
    const auto defender = round % 2 ? Rival : Player;
    const auto power = path == Path::Other ? Power::Shake : Power::Riff;
    auto duel = charge(chart, level, version, base);
    check(duel.attack(attacker, power) && !riffPreview(duel, plans), "Alvo revelado na escolha");
    if (path == Path::Cut || path == Path::FailedCut) {
        const int at = base + Duel::guardAt + 500;
        const auto result = path == Path::Cut ? CutResult::Interrupted : CutResult::Failed;
        check(duel.advance(at) && duel.settleCut(defender, at, result), "Corte não resolvido");
    }
    if (path == Path::Return || path == Path::Block) {
        check(duel.judge(defender, base + (level ? 12000 : 11500), Grade::Good) &&
                  duel.judge(defender, base + 12500, Grade::Good),
              "Dois ataques de escudo ausentes");
        if (path == Path::Return)
            check(duel.judge(defender, base + 13500, Grade::Perfect), "Devolução sem último ataque");
    }
    for (int t : {Duel::previewAt - 1, Duel::previewAt, Duel::impactAt - 1})
        check(duel.advance(base + t) && !riffPreview(duel, plans), "A resposta invadiu o aviso de alvo");
    duel.advance(base + Duel::impactAt);
    const auto before = duel.view(Player);
    const auto preview = riffPreview(duel, plans);
    check(before == duel.view(Player), "A leitura alterou o duelo");
    if (path == Path::Cut || path == Path::Block || path == Path::Other) {
        check(!preview && duel.advance(base + Duel::impactEnd - 1) && !riffPreview(duel, plans),
              "Chamada sem desafio ativo");
        return;
    }

    check(preview && preview->target == (path == Path::Return ? attacker : defender) &&
              preview->startsAt == base + 22000 && preview->endsAt == base + 26000 && preview->restOnThree,
          "Alvo, pausa ou período da resposta incorreto");
    const array offsets{0, level ? 500 : 1500, 2000, 3500};
    for (int i = 0; i < 4; ++i) {
        auto note = preview->notes[i];
        check(note.t == preview->startsAt + offsets[i] && !note.d &&
                  note.technique == rhythm::Technique::Pick,
              "Resposta fora do ritmo do nível");
        note.t -= 4000;
        check(binary_search(chart.begin(), chart.end(), note), "A resposta inventou uma cor");
    }
    duel.pause();
    check(!riffPreview(duel, plans) && !duel.advance(preview->startsAt), "A chamada avançou em pausa");
    duel.resume();
    check(riffPreview(duel, plans) == preview, "Retomada perdeu a chamada");
    auto failed = duel;
    check(failed.fail(Player) && !riffPreview(failed, plans), "A chamada sobreviveu à derrota");
    answer(duel, plans, chart, *preview, level);
}

void edits(const Chart &chart, int level, Arrangement version) {
    auto duel = charge(chart, level, version, Duel::introMs);
    check(duel.attack(Rival, Power::Riff) && duel.advance(34000), "Sem chamada de referência");
    auto read = [&](const Chart &notes) { return riffPreview(duel, RiffPlans{notes, level, version}); };
    const auto first = lower_bound(chart.begin(), chart.end(), Note{34000, 0, 0});
    const auto index = first - chart.begin();
    for (int i = 0; i < 8; ++i) {
        auto edited = chart;
        edited.erase(edited.begin() + index + i);
        check(!read(edited), "A prévia completou um trecho ausente");
    }
    auto edited = chart;
    edited[index].l = (first->l + 1) % rules[level].lanes;
    check(!read(edited), "A resposta deixou de repetir a chamada");
    edited[index + 4].l = edited[index].l;
    const auto recolored = read(edited);
    check(recolored && recolored->notes.front().l == edited[index].l, "Cor do editor substituída");
    edited[index + 4].d = 200;
    check(!read(edited), "Sustentação no meio da resposta");
    edited = chart;
    edited[index + 5].technique = rhythm::Technique::Hammer;
    check(!read(edited), "Ligado substituiu uma palhetada");
    edited = chart;
    edited[index + 5].t += 1;
    check(!read(edited), "A resposta perdeu o instante do juiz");
    edited = chart;
    edited[index].l = edited[index + 4].l = rules[level].lanes;
    check(!read(edited), "Botão fora da dificuldade");
    edited = chart;
    edited.insert(lower_bound(edited.begin(), edited.end(), Note{39000, 0, 0}), Note{39000, 0, 0});
    check(!read(edited), "Pausa inventada sobre uma quinta nota");
    const auto wrong = version == Arrangement::Stage ? Arrangement::Rehearsal : Arrangement::Stage;
    check(!riffPreview(duel, RiffPlans{chart, level, wrong}) && !riffPreview(duel, RiffPlans{chart, -1, version}),
          "Arranjo ou nível incompatível");
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    int tested = 0;
    for (int level = 0; level < levels; ++level) {
        const auto notes = song.load(level, true);
        checkRehearsalChart(notes, level, version);
        const RiffPlans plans(notes, level, version);
        for (int round = 0; round < Duel::rounds(version); ++round)
            for (auto path : {Path::Open, Path::Return, Path::Block, Path::Cut, Path::FailedCut, Path::Other}) {
                runPath(notes, level, round, version, plans, path);
                ++tested;
            }
        edits(notes, level, version);
    }
    cout << "Riff previews OK: " << tested << '\n';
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
