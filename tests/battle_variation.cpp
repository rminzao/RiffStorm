#include "base.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/battle/variation.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Duel;
using battle::planVariation;
using battle::Variation;
using Grade = rhythm::Judgement;

Chart load(const fs::path &dir, int level) {
    Song song;
    song.dir = dir;
    return song.load(level, true);
}

// Only the test assembles complete rows for comparison with Python. Live
// sessions must preserve their own immutable note indices.
Chart materialize(const Chart &original, const Variation &plan) {
    if (plan.call().empty())
        return original;
    Chart copy;
    auto it = original.begin();
    while (it != original.end() && it->t < plan.start())
        copy.push_back(*it++);
    const auto call = plan.call();
    copy.insert(copy.end(), call.begin(), call.end());
    while (it != original.end() && it->t < plan.endMs())
        ++it;
    copy.insert(copy.end(), it, original.end());
    return copy;
}

void compatibility(const Chart &base, int level, int index, Arrangement version, const Variation &plan) {
    Chart edit = base;
    edit.insert(std::lower_bound(edit.begin(), edit.end(), plan.extra()), plan.extra());
    // It is valid to author the missing pickup manually. A second copy
    // would be a duplicate, so disable the optional power on this call only.
    battle::checkRehearsalChart(edit, level, version);
    check(!planVariation(edit, level, index, version), "Duplicou a palhetada do editor");
    check(bool(planVariation(edit, level, (index + 1) % Duel::rounds(version), version)),
          "Uma edição desativou outra rodada");

    edit = base;
    const int pitch = plan.start() + (level == 0 ? 1500 : 500);
    auto note = std::lower_bound(edit.begin(), edit.end(), Note{pitch, 0, 0});
    note->l = (note->l + 1) % rules[level].lanes;
    battle::checkRehearsalChart(edit, level, version);
    const auto recoloured = planVariation(edit, level, index, version);
    check(recoloured && recoloured->extra().l == note->l, "A variação trocou a cor da repetição");
    if (level >= 2) {
        const Note second{pitch, (note->l + 1) % rules[level].lanes, 0};
        edit.insert(std::lower_bound(edit.begin(), edit.end(), second), second);
        battle::checkRehearsalChart(edit, level, version);
        check(!planVariation(edit, level, index, version), "A variação ignorou o acorde do editor");
    }

    auto blocked = plan;
    check(blocked.block(plan.previewMs()) && blocked.call().empty() && materialize(base, blocked) == base,
          "A defesa alterou a chamada-base");
    check(!blocked.record(plan.start(), plan.start(), Grade::Perfect), "Ataque bloqueado reapareceu");
    auto committed = plan;
    check(!committed.block(plan.start() - rhythm::hitWindow(level, true)),
          "Alterou os botões depois de abrir a primeira janela");
}

void optionalHold(const Chart &base, int level, int index, const fs::path &folder) {
    const auto version = Arrangement::Rehearsal;
    const auto selected = planVariation(base, level, index, version, true);
    check(selected.has_value(), "Prévia de sustentação indisponível");
    auto plan = *selected;
    const auto before = plan.call();
    check(before[3].d == 640 && materialize(base, plan) == load(folder / "preview", level),
          "A sustentação não apareceu na prévia");
    check(before[3].t + before[3].d < plan.start() + 3000, "A cauda atravessou o três");
    const int w = rhythm::hitWindow(level, true);
    const int earliest = before[3].t - w;
    check(plan.decisionMs() + plan.marginMs() == earliest && plan.marginMs() > 0,
          "Não há tempo para decidir antes da cauda");

    // Real assisted inputs force the last possible success. Their original
    // Session indices stay intact even when the visible hold is cancelled.
    rhythm::Session judge;
    judge.reset({before.begin(), before.begin() + 3}, level, 0, true, true);
    judge.observe(true);
    for (int i = 0; i < 3; ++i) {
        rhythm::Keys keys{};
        keys[before[i].l] = true;
        judge.step(before[i].t + w, keys);
        judge.step(before[i].t + w + 1, {});
    }
    check(judge.events.size() == 3, "Contagem de eventos assistidos");
    for (const auto &hit : judge.events) {
        check(hit.result == Grade::Assisted && plan.record(hit.stamp, hit.at, hit.result),
              "A janela de ajuda mudou com o poder");
        check(!plan.record(hit.stamp, hit.at, hit.result), "Acerto repetido");
    }
    check(plan.firstComplete() && plan.call().data() == before.data() && before[3].d == 0 &&
              materialize(base, plan) == load(folder / "cancelled", level),
          "Cancelamento moveu uma nota ou manteve a cauda");
    check(!plan.record(before[3].t, earliest, Grade::Perfect), "A cauda reabriu o julgamento");
    auto invalid = *selected;
    check(!invalid.record(before[0].t, before[0].t, Grade::Idle) &&
              !invalid.record(before[0].t, before[0].t - w - 1, Grade::Assisted) &&
              !invalid.record(before[2].t, invalid.decisionMs(), Grade::Assisted),
          "Uma nota pendente ou fora do prazo foi aceita");

    for (int miss = 0; miss < 3; ++miss) {
        auto failed = *selected;
        const auto call = failed.call();
        for (int i = 0; i < 3; ++i) {
            const int t = call[i].t;
            check(failed.record(t, t + w + int(i == miss), i == miss ? Grade::Passed : Grade::Assisted),
                  "Falha no limite não foi registrada");
        }
        check(!failed.firstComplete() && failed.call()[3].d == 640, "Dois acertos cancelaram a cauda");
    }
    auto stale = *selected;
    check(stale.advance(earliest) && !stale.advance(stale.decisionMs()) &&
              !stale.record(before[2].t, before[2].t, Grade::Perfect) && stale.call()[3].d == 640,
          "Uma entrada antiga alterou uma cauda jogável");
}

void compare(const fs::path &dir, Arrangement version) {
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto original = load(dir, level);
        Chart base = original;
        battle::checkRehearsalChart(base, level, version);
        const auto other = version == Arrangement::Stage ? Arrangement::Rehearsal : Arrangement::Stage;
        check(!planVariation(base, level, 0, other) && !planVariation(base, -1, 0, version) &&
                  !planVariation(base, rhythm::levels, 0, version),
              "Arranjo ou nível inválido habilitado");
        check(!planVariation(base, level, -1, version) &&
                  !planVariation(base, level, Duel::rounds(version), version),
              "Rodada inválida habilitada");
        for (int index = 0; index < Duel::rounds(version); ++index) {
            const auto folder = dir / std::to_string(index);
            const auto expected = load(folder, level);
            const auto times = readJson(folder / "timing.json").at(level);
            const auto plan = planVariation(base, level, index, version);
            check(plan && plan->call().size() == 5 && expected.size() == base.size() + 1 &&
                      materialize(base, *plan) == expected,
                  "Variação diferente da grade Python");
            check(plan->previewMs() == 30000 + index * 32000 && plan->start() - plan->previewMs() == 4000 &&
                      plan->decisionMs() == times[0] && plan->marginMs() == times[1] &&
                      plan->marginMs() == 99 + 2 * (155 - rules[level].window),
                  "Relógio da prévia divergente");
            check(plan->extra().t == plan->start() + (level == 0 ? 500 : 1500) &&
                      plan->call()[1].l == plan->call()[2].l,
                  "Repetição inconsistente");
            compatibility(base, level, index, version, *plan);
            if (version == Arrangement::Stage)
                check(!planVariation(base, level, index, version, true), "Cauda sem áudio confirmado");
            else
                optionalHold(base, level, index, folder);
            check(base == original, "O mapa original foi alterado");
        }
        std::cout << diffName[level] << " " << Duel::rounds(version) << " chamadas OK\n";
    }
}
} // namespace

int main() {
    try {
        compare("short", Arrangement::Rehearsal);
        compare("stage", Arrangement::Stage);
        std::cout << "Variation OK\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
