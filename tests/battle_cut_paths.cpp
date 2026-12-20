#include "base.h"
#include "../src/battle/cut_attempt.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include <bit>
#include <iostream>
#include <map>

namespace {
using namespace battle;
using rhythm::Keys;
using enum Side;
constexpr auto seed = 2019u;

// Match owns and clears the event queue. Observe only the two validated
// single picks, which need neither chord aggregation nor tail settlement.
struct Performer : rhythm::Session {
    array<int, 2> stamps;
    vector<GroupResult> batch;

    void step(int ms, const Keys &keys) {
        const auto before = events.size();
        rhythm::Session::step(ms, keys);
        for (size_t i = before; i < events.size(); ++i) {
            const auto &hit = events[i];
            if (hit.note >= 0 && (hit.stamp == stamps[0] || hit.stamp == stamps[1]))
                batch.push_back({Player, hit.stamp, max(hit.stamp, hit.at), hit.result, false});
        }
    }
};

enum class Request { None, Reserve, Late, NoCharge };
struct Path {
    Request request;
    unsigned hits; // two cut bits, from first to last
    int guard;     // first N of the three normal defence attacks
};

// Play the complete prefix of the real song, including all previous
// rounds. Keep both attempts and ordinary notes at their chart stamps.
map<int, optional<Keys>> inputs(const Chart &notes, const CutWindow &plan, Path path) {
    map<int, optional<Keys>> timeline;
    const int start = plan.armAt - Duel::armAt;
    const int stop = start + Duel::previewAt;
    const array guard{plan.defenseAt, start + 12500, start + 13500};
    int charge = 0;
    for (size_t i = 0; i < notes.size() && notes[i].t <= stop;) {
        const int t = notes[i].t;
        Keys keys{};
        int end = t + 40;
        do {
            const auto &n = notes[i++];
            keys[n.l] = true;
            end = max(end, t + n.d);
        } while (i < notes.size() && notes[i].t == t);

        if (t >= Duel::introMs) {
            const int here = (t - Duel::introMs) % Duel::roundMs;
            if (here == 0)
                charge = 0;
            if (here < Duel::armAt && path.request == Request::NoCharge && ++charge % 3 == 0)
                continue;
        }
        if ((t == plan.notes[0].t && !(path.hits & 1)) || (t == plan.notes[1].t && !(path.hits & 2)) ||
            find(guard.begin() + path.guard, guard.end(), t) != guard.end())
            continue;
        timeline[t] = keys;
        if (end <= stop)
            timeline[end] = Keys{};
    }
    for (int t : {plan.armAt, plan.armAt + 1000, plan.reserveUntil, plan.notes[0].t, plan.notes[1].t,
                  plan.expiresAt, stop})
        timeline.try_emplace(t);
    return timeline;
}

enum class Expected { Interrupted, Block, Reverse, Incoming };

struct Summary {
    int total = 0, interruptions = 0, failedBlocks = 0, ordinaryBlocks = 0, incoming = 0, reversals = 0;
};

void scenario(const Chart &notes, int level, int round, Arrangement version, const CutWindow &plan, Path path,
              Summary &stats) {
    Performer player;
    player.reset(notes, level, 0, false, true);
    player.stamps = {plan.notes[0].t, plan.notes[1].t};
    Match<Performer> match(player, 100, seed, true, version, true, true);
    CutAttempt cut(plan);
    const int command = path.request == Request::Late ? plan.reserveUntil : plan.armAt + 1000;
    const auto power = round == 0 ? Power::Invert : Power::Riff;
    Keys physical{};
    optional<CutResolution> receipt;
    View atArm;
    for (const auto &[ms, keys] : inputs(notes, plan, path)) {
        if (keys)
            physical = *keys;
        match.step(ms, physical);
        check(match.result() == Outcome::Playing && match.duel.time() == ms,
              "O duelo não chegou à rodada de Jô");
        const auto human = match.duel.view(Player), jo = match.duel.view(Rival);
        if (ms == plan.armAt) {
            atArm = human;
            check(human.attacker == Rival && human.power == power && human.target == Player &&
                      human.warning && human.charges == (path.request == Request::NoCharge ? 0 : 2),
                  "Jô ou o jogador não armou a frase esperada");
        }
        if (ms == command && path.request != Request::None) {
            const auto valid = path.request == Request::Reserve;
            check(cut.reserve(match.duel) == valid && !cut.reserve(match.duel),
                  "Reserva fora do prazo ou em duplicidade");
        }
        if (auto result = cut.advance(ms, player.batch)) {
            check(!receipt, "Corte cobrado duas vezes");
            receipt = *result;
        }
        player.batch.clear();
        check(match.duel.view(Player) == human && match.duel.view(Rival) == jo,
              "O observador alterou o ataque ou o saldo de produção");
    }

    const auto live = match.duel.view(Player);
    const bool reverse = path.guard == 3 && atArm.charges > 0;
    const auto baseline = reverse ? Defense::Reverse : path.guard >= 2 ? Defense::Block : Defense::None;
    check(live.phase == Phase::Preview && live.guardHits == path.guard && live.defense == baseline &&
              live.charges == atArm.charges - int(reverse),
          "A referência do duelo normal foi alterada");
    check(live.target == (reverse           ? Rival
                          : path.guard >= 2 ? Side::None
                                            : Player) &&
              live.power == (baseline == Defense::Block ? Power::None : power),
          "Alvo normal incorreto");

    // Projection only. Never install a second balance or charge the live
    // duel in this test. A cut supersedes the reversal cost, never adds to it.
    const bool reserved = path.request == Request::Reserve;
    const bool success = reserved && path.hits == 3;
    const bool spend = reserved && !success;
    if (reserved) {
        const auto at = (path.hits & 2) ? plan.notes[1].t : plan.expiresAt;
        check(receipt && receipt->at == at && receipt->defender == Player &&
                  receipt->cost == (success ? CutCost::Release : CutCost::Spend) &&
                  cut.hits() == popcount(path.hits) && cut.misses() == 2 - cut.hits() &&
                  cut.blockOnly() == spend,
              "Custo ou horário do corte");
    } else {
        check(!receipt && cut.state() == CutState::Expired && !cut.blockOnly(),
              "Sem reserva houve gasto ou trava de devolução");
    }
    const auto expected = success                ? Expected::Interrupted
                          : !reserved && reverse ? Expected::Reverse
                          : path.guard >= 2      ? Expected::Block
                                                 : Expected::Incoming;
    const auto projected = receipt && receipt->interrupted()                      ? Expected::Interrupted
                           : !cut.blockOnly() && live.defense == Defense::Reverse ? Expected::Reverse
                           : live.guardHits >= 2                                  ? Expected::Block
                                                                                  : Expected::Incoming;
    const int after = receipt ? atArm.charges - int(receipt->cost == CutCost::Spend) : live.charges;
    check(projected == expected && after == atArm.charges - int(spend || expected == Expected::Reverse) &&
              after >= 0 && after <= Duel::maxCharges,
          "Caminho ou saldo projetado incompatível");
    const int impact = plan.armAt - Duel::armAt + Duel::impactAt;
    for (const auto side : {Player, Rival})
        check(match.duel.mapping(side, impact).inverted == (power == Power::Invert && live.target == side),
              "O observador trocou a inversão ao chegar à prévia");
    stats.total++;
    stats.interruptions += expected == Expected::Interrupted;
    stats.failedBlocks += spend && expected == Expected::Block;
    stats.ordinaryBlocks += !spend && expected == Expected::Block;
    stats.incoming += expected == Expected::Incoming;
    stats.reversals += expected == Expected::Reverse;
    if (level == 4 && path.guard == 3 && (path.hits == 3 || path.hits == 1))
        cout << "Insano R" << round + 1 << " arm " << plan.armAt << " command " << command << " request "
             << int(path.request) << " cuts " << path.hits << " receipt " << (receipt ? receipt->at : -1)
             << " player/Jo " << atArm.charges << "/" << match.duel.view(Rival).charges << " baseline "
             << live.charges << " projected " << after << '\n';
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    Summary stats;
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto chart = song.load(level, true);
        checkRehearsalChart(chart, level, version);
        const auto notes = roundChart(chart, version);
        for (int round = 0; round < Duel::rounds(version); round += 2) {
            const auto plan = planCut(notes, level, round, version, true);
            check(plan && plan->defender == Player, "Corte do jogador ausente");
            for (int guard = 0; guard <= 3; ++guard) {
                for (unsigned mask = 0; mask < 4; ++mask)
                    scenario(notes, level, round, version, *plan, {Request::Reserve, mask, guard}, stats);
                for (auto request : {Request::None, Request::Late, Request::NoCharge})
                    scenario(notes, level, round, version, *plan, {request, 3, guard}, stats);
            }
        }
    }
    const int sets = rhythm::levels * Duel::rounds(version) / 2;
    check(stats.total == 28 * sets && stats.interruptions == 4 * sets && stats.failedBlocks == 6 * sets &&
              stats.ordinaryBlocks == 4 * sets && stats.incoming == 12 * sets && stats.reversals == 2 * sets,
          "Caminhos incompletos");
    cout << stats.total << " paths, projected: " << stats.interruptions << " cuts, " << stats.failedBlocks
         << " blocks after a miss, " << stats.ordinaryBlocks << " ordinary blocks, " << stats.incoming
         << " incoming, " << stats.reversals << " ordinary reversals\n";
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
