#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include <bit>
#include <iostream>
#include <map>

namespace {
using namespace battle;
using enum Side;
using rhythm::Keys;
using rhythm::Session;
constexpr auto seed = 2019u;

// Only Jô arms Invert and Riff today. The settlement must also cancel the
// other powers, including the receipt of an interrupted steal at impact.
void settlement(const Chart &notes, int level) {
    const int arm = Duel::introMs + Duel::armAt;
    const int last = Duel::introMs + Duel::guardAt + 500;
    const int impact = Duel::introMs + Duel::impactAt;
    for (auto power :
         {Power::Invert, Power::Shake, Power::Riff, Power::Difficulty, Power::String, Power::Steal}) {
        Duel duel({level, 100, true}, {level});
        for (auto &note : notes)
            if (note.t >= Duel::introMs && note.t < arm)
                for (auto side : {Player, Rival})
                    duel.judge(side, note.t, rhythm::Judgement::Perfect);
        duel.advance(arm);
        check(duel.attack(Rival, power), "Faltou a armação");
        const auto good = CutResult::Interrupted;
        duel.advance(last - 1);
        check(!duel.settleCut(Player, last, good), "Aceitou resultado futuro");
        duel.advance(last + 40);
        duel.pause();
        check(!duel.settleCut(Player, last, good), "Liquidou na pausa");
        duel.resume();
        check(!duel.settleCut(Player, last - 1, good) && !duel.settleCut(Rival, last, good) &&
                  !duel.settleCut(Player, last, CutResult::None) && duel.settleCut(Player, last, good) &&
                  !duel.settleCut(Player, last, CutResult::Failed),
              "Recibo inválido ou repetido");
        for (int i : {0, 1, 2, 3})
            check(!duel.judge(Player, Duel::introMs + 22000 + i * 500, rhythm::Judgement::Perfect),
                  "Preparação interrompida recebeu resposta");
        duel.advance(Duel::introMs + Duel::replyEnd);
        const auto v = duel.view(Player);
        check(v.cut == good && v.charges == 2 && duel.view(Rival).charges == 1 && !v.bonus && !v.active &&
                  !duel.mapping(Player, impact).inverted && !duel.restoreString(Player, impact + 1500),
              "Efeito ou saldo indevido após interrupção");
        const auto transfer = duel.lastSteal();
        check(transfer.has_value() == (power == Power::Steal) &&
                  (!transfer || (transfer->at == impact && transfer->result == TransferResult::Interrupted &&
                                 transfer->before == transfer->after)),
              "Roubo interrompido transferiu carga");
    }
}

enum class Request { Disabled, Skip, Late, Reserve, Empty, One, Edited };
struct Trace {
    View human, jo;
    int attacks, perfect, score, hp, errors, rivalHits, rivalScore, rivalHp;
    bool operator==(const Trace &) const = default;
};

// Mapped key transitions include the previous L1 sustain. Never release
// it to inject the early L2. Play through all preceding rounds as well.
struct Edge {
    int lane, stamp;
    bool pressed;
};
using Timeline = map<int, vector<Edge>>;
Timeline inputs(const Chart &notes, const CutWindow &plan, Request request, unsigned mask, int guard,
                int shift, int until) {
    Timeline tape;
    const int base = plan.armAt - Duel::armAt;
    const array marks{plan.defenseAt, base + 12500, base + 13500};
    int charge = 0, last = -1;
    for (const auto &n : notes) {
        if (n.t >= until)
            break;
        if (n.t >= base && n.t < plan.armAt && n.t != last) {
            ++charge;
            last = n.t;
        }
        if (n.t >= base && n.t < plan.armAt &&
            ((request == Request::Empty && charge % 3 == 0) ||
             (request == Request::One && n.t <= base + 2000)))
            continue;
        int pick = n.t == plan.notes[0].t ? 0 : n.t == plan.notes[1].t ? 1 : -1;
        if ((pick >= 0 && !(mask & (1u << pick))) ||
            find(marks.begin() + guard, marks.end(), n.t) != marks.end())
            continue;
        const int at = n.t + (pick >= 0 ? shift : 0);
        tape[at].push_back({n.l, n.t, true});
        tape[at + max(40, n.d)].push_back({n.l, n.t, false});
    }
    return tape;
}

Trace scenario(Chart notes, int level, Arrangement version, const CutWindow &plan, Request request,
               unsigned mask, int guard, int shift, bool assist, bool jump) {
    const int base = plan.armAt - Duel::armAt;
    const int preview = base + Duel::previewAt, impact = base + Duel::impactAt;
    const int until = base + Duel::replyEnd;
    const bool reserve = request == Request::Reserve || request == Request::One;
    const bool available = request != Request::Disabled && request != Request::Edited;
    const bool interrupted = reserve && mask == 3, failed = reserve && !interrupted;
    const int charges = request == Request::Empty ? 0 : request == Request::One ? 1 : 2;
    if (request == Request::Edited)
        for (auto &n : notes)
            if (n.t == plan.notes[0].t)
                n.d = 120;

    Session player;
    player.reset(notes, level, 0, false, assist);
    Match<Session> match(player, 100, seed, true, version, true, true, request != Request::Disabled);
    auto tape = inputs(notes, plan, request, mask, guard, shift, until);
    const int command = request == Request::Late ? plan.reserveUntil : plan.reserveUntil - 1;
    if (request != Request::Skip) {
        match.enqueue(command, Command::Arm);
        match.enqueue(command, Command::Arm);
    }
    for (int ms : {plan.armAt, command, preview, until})
        tape.try_emplace(ms);
    const int pauseAt = plan.notes[0].t + player.window() + 1;
    if (!jump) {
        for (int t = plan.armAt; t < preview; t += 5)
            tape.try_emplace(t);
        tape.try_emplace(pauseAt);
    }

    Keys keys{};
    int rivalCharges = -1;
    const auto power = base == Duel::introMs ? Power::Invert : Power::Riff;
    for (const auto &[ms, edges] : tape) {
        for (auto edge : edges)
            keys[player.button(edge.lane, edge.stamp)] = edge.pressed;
        match.step(ms, keys);
        check(match.result() == Outcome::Playing && match.duel.time() == ms && player.events.empty() &&
                  match.opponent().events.empty(),
              "Relógio ou fila fora da partida");
        const auto v = match.duel.view(Player);
        const auto attempt = match.cutAttempt();
        if (ms == plan.armAt) {
            rivalCharges = match.duel.view(Rival).charges;
            check(v.attacker == Rival && v.power == power && v.target == Player && v.charges == charges &&
                      bool(attempt) == available && match.cutAvailable() == (available && charges > 0),
                  "Oferta de corte não confere");
        }
        if (ms == command) {
            check((attempt && attempt->state() == CutState::Reserved) == reserve && v.charges == charges &&
                      v.cut == CutResult::None,
                  "Reserva fora de hora ou cobrada antes do resultado");
        }
        if (ms == pauseAt && reserve && !jump) {
            check(attempt && attempt->state() == CutState::Reserved &&
                      attempt->hits() + attempt->misses() == 1,
                  "Primeira palhetada ausente");
            match.pause();
            match.enqueue(ms, Command::Arm);
            match.step(preview, {});
            check(attempt->paused() && match.duel.time() == ms && !match.cutAvailable(),
                  "Pausa avançou o corte");
            match.resume();
            match.step(ms, keys);
            check(!attempt->paused() && v == match.duel.view(Player), "A retomada repetiu o custo");
        }
        if (ms == preview) {
            const bool reverse = !reserve && charges && guard == 3;
            const auto defense = interrupted  ? Defense::None
                                 : reverse    ? Defense::Reverse
                                 : guard >= 2 ? Defense::Block
                                              : Defense::None;
            const auto target = interrupted || defense == Defense::Block ? Side::None
                                : reverse                                ? Rival
                                                                         : Player;
            check(v.cut == (interrupted ? CutResult::Interrupted
                            : failed    ? CutResult::Failed
                                        : CutResult::None) &&
                      v.guardHits == (interrupted ? 0 : guard) && v.defense == defense &&
                      v.target == target && v.charges == charges - int(failed || reverse) &&
                      match.duel.view(Rival).charges == rivalCharges && v.warning == (target != Side::None) &&
                      v.power == (target == Side::None ? Power::None : power),
                  "Alvo, bloqueio, devolução ou saldo incorreto");
            if (reserve) {
                const int settled = (mask & 2) ? plan.notes[1].t + max(shift, 0) : plan.expiresAt;
                check(attempt && attempt->resolvedAt() == settled && attempt->hits() == popcount(mask) &&
                          attempt->blockOnly() == failed &&
                          !match.duel.settleCut(Player, settled, CutResult::Failed),
                      "Horário do recibo ou dupla cobrança");
            } else if (available)
                check(attempt && attempt->state() == CutState::Expired, "Reserva não expirou");
            for (auto side : {Player, Rival}) {
                const bool mirror = target == side && power == Power::Invert;
                const auto &music = side == Player ? player : match.opponent();
                check(match.duel.mapping(side, impact).inverted == mirror &&
                          music.button(0, impact) == (mirror ? music.lanes - 1 : 0),
                      "Espelho no lado errado");
            }
        }
    }
    const auto final = match.duel.view(Player);
    check(final.bonus == (power == Power::Riff && !interrupted && guard < 2 ? 4 : 0),
          "Bônus de resposta incorreto");
    return {final,
            match.duel.view(Rival),
            match.attacks(Player),
            match.perfectAttacks(Player),
            player.score,
            player.hp,
            player.mistakes,
            match.opponent().hits,
            match.opponent().score,
            match.opponent().hp};
}

// A successful interception must not eat the player's next offensive Arm.
void finish(const Chart &notes, int level, Arrangement version) {
    Session player;
    player.reset(notes, level, 0, false, true);
    Match<Session> match(player, 100, seed, true, version, true, true, true);
    const auto plan = *planCut(notes, level, 0, version);
    auto tape = inputs(notes, plan, Request::Reserve, 3, 3, 0, match.duel.end());
    for (int i = 0; i < Duel::rounds(version); ++i) {
        int base = Duel::introMs + i * Duel::roundMs;
        match.enqueue(base + Duel::armAt, Command::Arm);
        tape.try_emplace(base + Duel::armAt);
        tape.try_emplace(base + Duel::previewAt);
    }
    Keys keys{};
    for (const auto &[ms, edges] : tape) {
        for (auto edge : edges)
            keys[player.button(edge.lane, edge.stamp)] = edge.pressed;
        match.step(ms, keys);
        const auto v = match.duel.view(Player);
        if (v.phase == Phase::Arm && v.attacker == Player)
            check(!match.cutAttempt() && v.power == Power::Shake && v.charges == 1,
                  "O corte interceptou o comando de ataque do jogador");
        if (v.phase == Phase::Preview && v.attacker == Rival)
            check(v.cut == CutResult::Interrupted && !v.warning && !v.guardHits && v.charges == 2,
                  "Corte não interrompeu o ataque de Jô");
    }
    match.step(match.duel.end(), {});
    const bool coda = version == Arrangement::Stage && player.hp == match.opponent().hp;
    check(match.result() == (coda ? Outcome::Tie : Outcome::Win) && !match.cutAttempt() &&
              !match.cutAvailable() && player.hits == int(notes.size()) && !player.mistakes && !player.broken,
          "Fim de partida, cauda ou desfecho incorreto");
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    int pairs = 0;
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto chart = song.load(level, true);
        checkRehearsalChart(chart, level, version);
        const auto notes = roundChart(chart, version);
        settlement(notes, level);
        finish(notes, level, version);
        for (int round = 0; round < Duel::rounds(version); round += 2) {
            for (bool assist : {true, false}) {
                const auto plan = planCut(notes, level, round, version, assist);
                check(plan.has_value(), "Sem duas palhetadas para o corte");
                auto verify = [&](Request request, unsigned mask, int guard, int shift) {
                    auto play = [&](bool jump) {
                        return scenario(notes, level, version, *plan, request, mask, guard, shift, assist,
                                        jump);
                    };
                    auto fine = play(false);
                    check(play(true) == fine, "O resultado mudou no quadro atrasado");
                    ++pairs;
                    return fine;
                };
                const int w = rhythm::hitWindow(level, assist);
                for (int guard : {0, 2, 3}) {
                    for (unsigned mask = 0; mask < 4; ++mask)
                        for (int shift : {-w, 0, w})
                            verify(Request::Reserve, mask, guard, shift);
                    const auto off = verify(Request::Disabled, 3, guard, 0);
                    check(verify(Request::Skip, 3, guard, 0) == off &&
                              verify(Request::Late, 3, guard, 0) == off,
                          "Ativar sem reservar mudou a partida");
                }
                verify(Request::Edited, 3, 3, 0);
                if (!round) {
                    verify(Request::Empty, 3, 3, 0);
                    verify(Request::One, 3, 3, 0);
                    verify(Request::One, 1, 3, 0);
                }
            }
        }
    }
    cout << "Cut Match OK: " << pairs << " timing comparisons, " << rhythm::levels << " complete games\n";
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
