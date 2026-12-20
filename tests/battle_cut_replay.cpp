#include "base.h"
#include "../src/battle/cut_attempt.h"
#include "../src/battle/rehearsal_chart.h"
#include <bit>
#include <iostream>
#include <map>

namespace {
using namespace battle;
using rhythm::Keys;
using J = rhythm::Judgement;

// Independently timestamped edges, not fabricated GroupResults. The
// preceding sustained L1 must stay down during an early first L2.
struct Tape {
    rhythm::Session game;
    map<int, vector<pair<int, bool>>> edges;
    Keys physical{};

    Tape(const Chart &score, const CutWindow &plan, int level, bool assist, int mask, int shift) {
        game.reset(score, level, 0, false, assist);
        game.observe(true);
        for (const auto &note : score) {
            const int cut = note.t == plan.notes[0].t ? 0 : note.t == plan.notes[1].t ? 1 : -1;
            if (cut >= 0 && !(mask & (1 << cut)))
                continue;
            const int down = note.t + (cut < 0 ? 0 : shift);
            edges[down].emplace_back(note.l, true);
            edges[down + max(40, note.d)].emplace_back(note.l, false);
        }
    }

    void feed(Side side, int now, Groups &groups) {
        while (!edges.empty() && edges.begin()->first <= now) {
            const auto &edge = *edges.begin();
            for (const auto &[lane, down] : edge.second)
                physical[lane] = down;
            game.step(edge.first, physical);
            edges.erase(edges.begin());
        }
        game.step(now, physical);
        const auto count = int(game.events.size());
        check(groups.consume(side, game.events) == count && game.events.empty(),
              "Uma transição de entrada se perdeu");
    }
};

// These are the only extra boundaries Match::nextStep needs. Always use
// the duel clock, and discard a split that has already been visited.
int nextStep(const CutAttempt &attempt, int now, int until) {
    const auto &plan = attempt.plan();
    auto split = [&](int at) {
        if (at > now)
            until = min(until, at);
    };
    if (attempt.state() == CutState::Ready)
        split(plan.reserveUntil);
    if (attempt.state() == CutState::Reserved) {
        const int window = plan.notes[0].t - plan.reserveUntil;
        for (const auto &note : plan.notes) {
            split(note.t);
            split(note.t + window + 1);
        }
    }
    return until;
}

struct Trace {
    optional<CutResolution> receipt;
    int hits, misses, score, hp, mistakes;
    CutState state;
    bool operator==(const Trace &) const = default;
};

enum class Frames { Fine, Jump, Unsplit };

Trace replay(const Chart &notes, const CutWindow &plan, Arrangement version, int level, bool assist, int mask,
             int shift, Frames frames) {
    const int start = plan.armAt - Duel::armAt;
    const int preview = start + Duel::previewAt;
    const int w = rhythm::hitWindow(level, assist);
    const Side defender = plan.defender;
    const Side attacker = defender == Side::Player ? Side::Rival : Side::Player;
    const bool reserve = mask >= 0;
    const int played = reserve ? mask : 3;
    Tape answer(notes, plan, level, assist, played, shift);
    Tape call(notes, plan, level, assist, 3, 0);
    Duel duel({level}, {level}, Duel::rounds(version));
    Groups groups(duel, notes, notes);
    CutAttempt attempt(plan);
    optional<CutResolution> receipt;
    int resolvedGroups = 0;

    auto frame = [&](int ms) {
        check(ms > duel.time(), "Fronteira repetida");
        answer.feed(defender, ms, groups);
        call.feed(attacker, ms, groups);
        check(groups.advance(ms) && duel.time() == ms, "Relógio do juiz fora do áudio");
        const auto &batch = groups.resolved();
        for (const auto &group : batch) {
            if (group.side != defender)
                continue;
            for (int i : {0, 1}) {
                const int stamp = plan.notes[i].t;
                if (group.stamp != stamp)
                    continue;
                const bool hit = played & (1 << i);
                const auto expected = !hit ? J::Passed : !shift ? J::Perfect : assist ? J::Assisted : J::Good;
                const int settled = stamp + (hit ? max(0, shift) : w + 1);
                check(!group.accepted && group.result == expected && group.at == settled,
                      "Grupo errado ou antecipado, ou cobrado também como defesa");
                ++resolvedGroups;
            }
        }
        const auto before = duel.view(defender);
        if (auto signal = attempt.advance(ms, batch)) {
            check(!receipt && signal->defender == defender && signal->at <= ms, "Recibo em duplicidade");
            if (frames == Frames::Unsplit) {
                // Negative control: an unsplit jump seals ordinary defence
                // inside Groups::advance before the observer gets the batch.
                check(before.phase == Phase::Preview && before.defense == Defense::Block,
                      "O controle sem corte não reproduziu a ordem de fechamento");
            } else {
                check(before.phase == Phase::Guard && before.guardHits == 0 && ms < plan.defenseAt - w &&
                          before.charges == 2,
                      "A reserva chegou depois da resposta de defesa");
            }
            receipt = *signal;
        }
        check(!attempt.advance(ms, batch) && duel.view(defender) == before,
              "Outro consumo no mesmo instante ou saldo alterado");
    };

    frame(plan.armAt);
    check(duel.attack(attacker, Power::Invert), "A frase não armou o ataque");
    frame(plan.reserveUntil - 1);
    if (reserve)
        check(attempt.reserve(duel) && !attempt.reserve(duel), "Reserva perdida ou duplicada");
    while (duel.time() < preview) {
        const int limit = frames == Frames::Fine ? min(duel.time() + 5, preview) : preview;
        const int step = frames == Frames::Unsplit ? limit : nextStep(attempt, duel.time(), limit);
        frame(step);
        if (step == plan.reserveUntil && !reserve)
            check(attempt.state() == CutState::Expired && !attempt.reserve(duel),
                  "Reabriu a reserva durante a janela de toque");
        if (shift < 0 && reserve && (played & 1) && step >= plan.reserveUntil && step < plan.notes[0].t)
            check(attempt.hits() == 0, "Acerto antecipado divulgado antes da nota");
    }
    const auto &game = answer.game;
    check(resolvedGroups == 2 && !game.broken && !game.failed &&
              game.mistakes == 2 - popcount(unsigned(played)) && duel.view(defender).guardHits == 3 &&
              duel.view(defender).charges == 2,
          "Ataques perdidos ou julgamento duplicado");
    if (reserve) {
        const int at = (played & 2) ? plan.notes[1].t + max(0, shift) : plan.expiresAt;
        const CutResolution expected{defender, at, played == 3 ? CutCost::Release : CutCost::Spend};
        check(receipt == expected && attempt.resolvedAt() == at && attempt.blockOnly() == (played != 3) &&
                  attempt.hits() == popcount(unsigned(played)) && attempt.hits() + attempt.misses() == 2,
              "Custo ou instante de resolução alterado");
    } else {
        check(!receipt && attempt.state() == CutState::Expired && attempt.resolvedAt() == plan.reserveUntil &&
                  !attempt.hits() && !attempt.misses(),
              "Cobrança sem reserva");
    }
    return {receipt, attempt.hits(), attempt.misses(), game.score, game.hp, game.mistakes, attempt.state()};
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    int pairs = 0, controls = 0;
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto score = song.load(level, true);
        checkRehearsalChart(score, level, version);
        for (int round = 0; round < Duel::rounds(version); ++round) {
            const int start = Duel::introMs + round * Duel::roundMs;
            Chart phrase;
            for (const auto &note : score)
                if (note.t >= start && note.t < start + Duel::previewAt)
                    phrase.push_back(note);
            for (bool assist : {false, true}) {
                const auto plan = planCut(score, level, round, version, assist);
                check(plan.has_value(), "Não há duas palhetadas reais para cortar");
                const int w = rhythm::hitWindow(level, assist);
                for (int mask : {-1, 0, 1, 2, 3})
                    for (int shift : {-w, 0, w}) {
                        const auto play = [&](Frames cadence) {
                            return replay(phrase, *plan, version, level, assist, mask, shift, cadence);
                        };
                        const auto fine = play(Frames::Fine);
                        check(play(Frames::Jump) == fine, "Desfecho depende do tamanho do quadro");
                        ++pairs;
                        if (mask == 3 && !shift) {
                            (void)play(Frames::Unsplit);
                            ++controls;
                        }
                    }
            }
        }
    }
    cout << "Cut replay OK: " << pairs << " timing comparisons, " << controls << " unsplit controls\n";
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
