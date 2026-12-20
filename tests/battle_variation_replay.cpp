#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/battle/variation_input.h"
#include "../src/battle/variation_replay.h"
#include <iostream>
#include <random>

namespace {
using battle::Arrangement;
using battle::Duel;
using battle::Opponent;
using battle::planVariationReplay;
using battle::Variation;
using battle::VariationInput;
using battle::VariationPlay;
using battle::VariationReplay;
using Grade = rhythm::Judgement;
using Keys = rhythm::Keys;

struct Totals {
    int hits = 0, misses = 0, perfect = 0, good = 0, maxJitter = 0;
};

void unchanged(const Variation &plan, const Opponent &original, const VariationReplay &result) {
    const auto &base = original.replay();
    if (result.state != VariationPlay::Played) {
        check(result.tape == base && result.press == -1 && result.release == -1,
              "Bloqueio ou ausência criou uma entrada");
        return;
    }
    const auto &tape = result.tape;
    check(tape.size() == base.size() + 2 && result.release - result.press == 52,
          "Duração ou quantidade de transições divergente");
    const auto press = std::lower_bound(tape.begin(), tape.end(), result.press,
                                        [](const auto &edge, int t) { return edge.ms < t; });
    Keys key{};
    key[plan.extra().l] = true;
    check(tape.end() - press >= 2 && press->ms == result.press && press->keys == key &&
              press[1].ms == result.release && press[1].keys == Keys{},
          "Botão inserido errado");
    check(std::equal(tape.begin(), press, base.begin()) &&
              std::equal(press + 2, tape.end(), base.begin() + (press - tape.begin())),
          "A variação substituiu ou moveu a fita");
    check((press == tape.begin() || (press[-1].keys == Keys{} && result.press - press[-1].ms >= 85)) &&
              (press + 2 == tape.end() || press[2].ms - result.release >= 85),
          "Não há espaço para a palhetada");
    check(result.press >= plan.start() && result.release < plan.start() + 2000 &&
              (result.release < plan.start() + 1000 || result.press >= plan.start() + 1500),
          "A palhetada adicional atravessou o três");
}

void judge(const Variation &plan, const Opponent &original, const VariationReplay &result, int end,
           Totals &stats) {
    const auto &before = original.music();
    rhythm::Session music;
    music.reset(before.notes, before.level, 0, true);
    music.observe(true);
    VariationInput router(plan, battle::Side::Rival, music);
    for (const auto &edge : result.tape) {
        check(router.step(edge.ms, edge.keys), "Fita fora de ordem");
        music.step(edge.ms, router.baseKeys());
    }
    check(router.step(end, {}), "Fim da fita");
    music.step(end, router.baseKeys());
    check(music.events == before.events && music.state == before.state && music.hp == before.hp &&
              music.combo == before.combo && music.score == before.score && music.hits == before.hits &&
              music.mistakes == before.mistakes,
          "O novo ataque alterou o julgamento das outras notas");
    const auto hit = router.take();
    if (result.state == VariationPlay::Blocked) {
        check(!hit, "Bloqueio produziu um julgamento");
        return;
    }
    check(hit && hit->target == battle::Side::Rival && hit->stamp == plan.extra().t && !router.take(),
          "A palhetada não foi resolvida uma única vez");
    if (result.state == VariationPlay::Omitted) {
        ++stats.misses;
        check(hit->result == Grade::Passed && hit->at == hit->stamp + music.window() + 1 &&
                  hit->penalty == rules[music.level].penalty,
              "Jô ganhou acerto sem entrada");
        return;
    }
    const int delta = std::abs(result.press - plan.extra().t);
    constexpr int spread[]{106, 83, 64, 48, 32};
    const bool perfect = delta <= rules[music.level].perfect;
    check(delta <= spread[music.level] && hit->at == result.press && !hit->penalty &&
              hit->result == (perfect ? Grade::Perfect : Grade::Good),
          "Desvio ou avaliação da palhetada incorreto");
    ++stats.hits;
    stats.perfect += perfect;
    stats.good += !perfect;
    stats.maxJitter = std::max(stats.maxJitter, delta);
}

void incompatible(const Variation &plan, const Chart &notes, int level) {
    Chart edit = notes;
    edit.insert(std::lower_bound(edit.begin(), edit.end(), plan.extra()), plan.extra());
    check(!planVariationReplay(plan, Opponent(edit, level, 2019)), "A nota já existe na edição");
    auto first = *std::lower_bound(notes.begin(), notes.end(), Note{plan.start(), 0, 0});
    const Note crossing{first.t - 500, (first.l + 1) % rules[level].lanes, 700};
    Chart held{crossing};
    for (const auto &n : notes)
        if (n.t >= plan.start() && n.t < plan.endMs())
            held.push_back(n);
    check(!planVariationReplay(plan, Opponent(held, level, 2019)), "Cauda entrou na chamada");
    held.erase(held.begin());
    held.front().l = (held.front().l + 1) % rules[level].lanes;
    check(!planVariationReplay(plan, Opponent(held, level, 2019)), "A digitação mudou depois da prévia");
    held[1].t += 10;
    held.front() = first;
    check(!planVariationReplay(plan, Opponent(held, level, 2019)), "O instante do ataque mudou");
}

void verify(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    constexpr int attempts = 256;
    constexpr int skipPercent[]{24, 18, 13, 9, 6};
    constexpr int spread[]{106, 83, 64, 48, 32};
    for (int level = 0; level < rhythm::levels; ++level) {
        const Chart full = song.load(level, true);
        battle::checkRehearsalChart(full, level, version);
        const Chart notes = battle::roundChart(full, version);
        Totals stats, demo;
        std::string outcomes;
        for (int index = 0; index < Duel::rounds(version); ++index) {
            const auto selected = battle::planVariation(full, level, index, version);
            check(selected.has_value(), "Plano indisponível");
            const auto &plan = *selected;
            incompatible(plan, notes, level);
            int omitted = 0, attempted = 0;
            for (int n = 0; n <= attempts; ++n) {
                const bool showcase = n == attempts;
                const std::uint32_t seed = showcase ? 2019u : std::uint32_t(n);
                Opponent original(notes, level, seed);
                original.judge().practice = true;
                original.judge().observe(true);
                const auto base = original.replay();
                check(original.advance(plan.previewMs()), "Aviso de Jô");
                const auto result = planVariationReplay(plan, original, seed);
                check(result && original.replay() == base, "A prévia reescreveu a fita");
                check(original.advance(Duel::duration(version)), "Fim do duelo");
                check(result == planVariationReplay(plan, original, seed) && original.replay() == base,
                      "A posição de reprodução mudou a decisão");
                // Check both raw draws against the published Opponent profile.
                // An early fourth beat keeps its timing error in absolute ms.
                std::mt19937 rng(battle::variation_replay_detail::pickSeed(seed, plan.start(), level));
                const bool skip = int(rng() % 100u) < skipPercent[level];
                const int error = int(rng() % unsigned(2 * spread[level] + 1)) - spread[level];
                check((result->state == VariationPlay::Omitted) == skip, "Chance de ausência alterada");
                if (!skip)
                    check(result->press == plan.extra().t + (level == 0 ? error : std::abs(error)),
                          "O desvio foi reduzido ou ampliado");
                unchanged(plan, original, *result);
                judge(plan, original, *result, Duel::duration(version), showcase ? demo : stats);
                if (showcase) {
                    check(result == planVariationReplay(plan, original), "Semente padrão divergente");
                    outcomes += result->state == VariationPlay::Played ? '+' : '-';
                    Variation cancelled = plan;
                    check(cancelled.block(plan.previewMs()), "Bloqueio na prévia");
                    const auto empty = planVariationReplay(cancelled, original, seed);
                    check(empty && empty->state == VariationPlay::Blocked, "Poder não foi bloqueado");
                    unchanged(cancelled, original, *empty);
                    judge(cancelled, original, *empty, Duel::duration(version), demo);
                } else {
                    omitted += result->state == VariationPlay::Omitted;
                    attempted += result->state == VariationPlay::Played;
                }
            }
            check(omitted && attempted && omitted + attempted == attempts,
                  "A semente deixou de permitir acertos e erros");
        }
        const int count = attempts * Duel::rounds(version);
        check(stats.good && stats.perfect &&
                  std::abs(stats.misses * 100 - skipPercent[level] * count) <= 6 * count,
              "Taxa de omissão ou perfil de precisão divergente");
        std::cout << diffName[level] << " " << stats.hits << " acertos " << stats.misses
                  << " ausências. Desvio máximo " << stats.maxJitter << " ms. 2019 " << outcomes << "\n";
    }
}
} // namespace

int main(int argc, char **argv) {
    try {
        check(argc == 1 || (argc == 2 && std::string(argv[1]) == "--long"), "Opção inválida");
        verify(argc == 2 ? Arrangement::Stage : Arrangement::Rehearsal);
        std::cout << "Variation replay OK\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
