#include "base.h"
#include "../src/battle/improv_attempt.h"
#include "../src/battle/opponent.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using rhythm::Session;
constexpr uint32_t liveSeed = 2019;

struct Decision {
    int charges, hits, hp, combo;
    bool cut;
    bool operator==(const Decision &) const = default;
};
using History = array<Decision, Duel::maxRounds / 2>;

// Play the entire prefix. The player earns charges on the real notes and
// blocks Jô's regular powers without reversing them. Jô receives no changes
// to her seed, tape, judgement windows, HP or physical buttons.
History simulate(const Chart &chart, int level, Arrangement version, uint32_t seed) {
    const int count = Duel::rounds(version);
    Duel duel({level}, {level}, count);
    Session player;
    player.reset(chart, level);
    Opponent jo(chart, level, seed);
    player.safeIntro = jo.judge().safeIntro = Duel::introMs;
    player.observe(true);
    jo.judge().observe(true);
    Groups groups(duel, player.notes, jo.music().notes);
    size_t cursor = 0;
    auto advance = [&](int ms) {
        while (cursor < chart.size() && chart[cursor].t < ms) {
            const int t = chart[cursor].t;
            rhythm::Keys keys{};
            int release = t + 40;
            do {
                const auto &n = chart[cursor++];
                keys[n.l] = true;
                release = max(release, t + n.d);
            } while (cursor < chart.size() && chart[cursor].t == t);
            check(release <= ms, "Janela cortou uma sustentação");
            player.step(t, keys);
            player.step(release, {});
        }
        player.step(ms, {});
        check(jo.advance(ms) && !jo.music().failed && !player.failed, "Partida interrompida");
        groups.consume(Player, player.events);
        // Every judgement remains in the ordinary Session. The nominal
        // stake below must not turn a recovery into a regular attack, so
        // only relay the rival's charge groups and cut picks to the bank.
        for (const auto &e : jo.judge().events) {
            if (e.stamp < Duel::introMs)
                continue;
            const int slot = (e.stamp - Duel::introMs) % Duel::roundMs;
            if (slot < Duel::armAt || slot == Duel::guardAt || slot == Duel::guardAt + 500)
                check(groups.record(Rival, e), "Grupo de Jô descartado");
        }
        jo.judge().events.clear();
        check(groups.advance(ms), "Relógio do duelo");
    };

    History history{};
    for (int r = 0; r < count; ++r) {
        const int base = Duel::introMs + r * Duel::roundMs;
        advance(base + Duel::armAt);
        if (r % 2 == 0) {
            if (duel.view(Rival).charges)
                check(duel.attack(Rival, r ? Power::Riff : Power::Invert), "Ataque de Jô não debitado");
            continue;
        }
        const auto plan = planCut(chart, level, r, version, false);
        check(plan && plan->defender == Rival && !player.mistakes, "Frase incompatível");
        // No Improv enum exists yet. Use one inert Shake stake strictly
        // to exercise the current wallet/guard API. No Match or UI effects.
        check(duel.attack(Player, Power::Shake), "Titular sem carga para a tentativa");
        CutAttempt attempt(*plan);
        const int charges = duel.view(Rival).charges;
        const int hp = jo.music().hp, streak = jo.music().combo;
        const bool reserved = charges > 0;
        if (reserved)
            check(attempt.reserve(duel), "Jô não reservou com carga");
        advance(plan->expiresAt);
        const auto result = attempt.advance(duel.time(), groups.resolved());
        const bool cut = result && result->interrupted();
        check(bool(result) == reserved && (!result || result->defender == Rival),
              "Reserva sem correspondência");
        if (result)
            check(duel.settleCut(Rival, result->at, cut ? CutResult::Interrupted : CutResult::Failed),
                  "Corte não contabilizado");
        check(duel.view(Rival).charges == charges - int(reserved && !cut), "Custo incorreto");
        history[r / 2] = {charges, attempt.hits(), hp, streak, cut};
    }
    return history;
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    constexpr int samples = 96;
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto chart = song.load(level, true);
        checkRehearsalChart(chart, level, version);
        const auto live = simulate(chart, level, version, liveSeed);
        check(live == simulate(chart, level, version, liveSeed), "A semente mudou o resultado");
        if (version == Arrangement::Stage)
            check(live.front() == simulate(chart, level, Arrangement::Rehearsal, liveSeed).front(),
                  "A primeira decisão depende dos eventos da coda");
        array<int, 2> blocked{}, empty{};
        for (int seed = 0; seed < samples; ++seed) {
            const auto history = simulate(chart, level, version, seed);
            for (int i = 0; i < Duel::rounds(version) / 2; ++i) {
                blocked[i] += history[i].cut;
                empty[i] += !history[i].charges;
            }
        }
        for (int i = 0; i < Duel::rounds(version) / 2; ++i) {
            const auto &d = live[i];
            check(blocked[i] > 0 && blocked[i] < samples, "A fita resultou em um desfecho fixo");
            cout << diffName[level] << " R" << 2 * i + 2 << " 2019 charges " << d.charges << " hit " << d.hits
                 << " hp " << d.hp << " combo " << d.combo << " cut " << d.cut << ", seeds 0..95 cut "
                 << blocked[i] << " empty " << empty[i] << " missed " << samples - empty[i] - blocked[i]
                 << '\n';
        }
    }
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
