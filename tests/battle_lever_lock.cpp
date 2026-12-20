#include "base.h"
#include "../src/battle/lever_lock.h"
#include "../src/battle/rehearsal_chart.h"
#include <array>
#include <iostream>
#include <limits>

namespace {
using battle::Arrangement;
using battle::Duel;
using battle::GroupResult;
using battle::LeverAction;
using battle::LeverExit;
using battle::LeverInput;
using battle::LeverLock;
using battle::planLeverLock;
using battle::Side;
using rhythm::Judgement;
constexpr Side player = Side::Player, rival = Side::Rival;

LeverInput axis(Side side, int at, float value) {
    return {side, at, LeverAction::Axis, value};
}
LeverInput key(Side side, int at) {
    return {side, at, LeverAction::Alternative};
}

void boundaries(LeverLock plan, int rest) {
    const Side target = plan.target(), other = target == player ? rival : player;
    const int end = rest + 500;
    check(plan.advance(plan.previewMs()) && plan.warning(target) && !plan.warning(other) &&
              plan.expression(target, -.7f) == -.7f,
          "Aviso atingiu a expressão");
    check(plan.advance(plan.start()) && plan.locked(target) && !plan.locked(other) &&
              plan.expression(target, -.7f) == 0 && plan.expression(other, .9f) == .9f,
          "Bloqueio no músico errado");
    for (int at : {rest - 1, rest, end - 1, end}) {
        auto command = plan;
        const std::array controls{key(target, at)};
        const bool inside = at >= rest && at < end;
        check(command.advance(at, {}, controls) && command.locked(target) == !inside &&
                  command.restoredAt() == (inside ? at : -1),
              "Borda do botão alternativo");
    }

    auto gesture = plan;
    const std::array valid{axis(target, rest, -LeverLock::neutral), axis(target, rest + 1, .41f),
                           axis(target, end - 1, -LeverLock::tilt)};
    check(gesture.advance(plan.endMs() + 311, {}, valid) && gesture.reason() == LeverExit::Gesture &&
              gesture.restoredAt() == end - 1 && gesture.expression(target, .9f) == .9f,
          "Quadro atrasado ignorou gesto correto");

    const std::array invalid{axis(target, rest - 1, 0),
                             axis(target, rest, .98f),
                             key(other, rest),
                             axis(target, rest + 1, 0),
                             axis(target, rest + 1, 1),
                             axis(target, rest + 2, .59f),
                             axis(target, rest + 3, std::numeric_limits<float>::quiet_NaN()),
                             axis(target, end, 1)};
    check(plan.advance(end, {}, invalid) && plan.locked(target) && !plan.inRest(target),
          "Gesto invertido, simultâneo ou tardio");
    check(plan.advance(plan.endMs() - 1) && plan.locked(target) && plan.advance(plan.endMs()) &&
              plan.reason() == LeverExit::Timeout && plan.restoredAt() == plan.endMs() &&
              plan.expression(target, .8f) == .8f && !plan.advance(plan.start()),
          "Expiração do bloqueio");
}

void pauseAndOrder(LeverLock plan) {
    const int t = plan.start(), rest = t + 1000;
    const Side target = plan.target();
    const std::array down{axis(target, rest, 0)};
    const std::array up{axis(target, rest + 5, .86f)};
    auto cross = plan;
    const std::array split{down.front(), axis(target, rest + 2000, .86f)};
    check(cross.advance(rest + 2000, {}, split) && cross.locked(target), "Gesto entre duas pausas");
    const std::array reversed{up.front(), down.front()};
    check(!plan.advance(rest + 5, {}, reversed) && !plan.advance(rest - 1, {}, down),
          "Entradas fora de ordem aceitas");
    const std::array groups{GroupResult{target, t, t, Judgement::Perfect, false}};
    check(plan.advance(rest, groups, down) && plan.hits() == 1 && plan.inRest(target), "Primeiro acerto");
    plan.pause();
    check(!plan.advance(plan.endMs(), {}, up) && plan.locked(target) && plan.hits() == 1, "A pausa avançou");
    plan.resume();
    check(plan.advance(rest + 5, {}, up) && plan.locked(target), "Movimento durante a pausa liberou");
    const std::array fresh{axis(target, rest + 20, .05f), axis(target, rest + 50, .8f)};
    check(plan.advance(rest + 50, {}, fresh) && plan.reason() == LeverExit::Gesture && plan.hits() == 1 &&
              !plan.locked(target),
          "Gesto após retomada");
}

void realGroups(LeverLock plan, const Chart &score, int level, bool miss, bool manual) {
    const int t = plan.start();
    const Side target = plan.target(), other = target == player ? rival : player;
    auto at = [&](int stamp) { return std::lower_bound(score.begin(), score.end(), Note{stamp, 0, 0}); };
    Chart call(at(t), at(plan.endMs()));
    check(call.size() == 4, "A grade de Betim mudou");
    rhythm::Session music;
    music.reset(call, level, 0, false, true);
    music.observe(true);
    Duel duel({level}, {level});
    battle::Groups groups(duel, music.notes, music.notes);
    for (int i = 0; i < 4; ++i) {
        if (miss && i == 1)
            continue;
        rhythm::Keys keys{};
        keys[call[i].l] = true;
        const int pos = call[i].t + (i == 0 ? -music.window() : music.window());
        music.step(pos, keys);
        music.step(pos + 20, {});
    }
    groups.consume(target, music.events);
    const int frame = plan.endMs() + 311;
    check(groups.advance(frame) && groups.resolved().size() == 4, "Grupos reais não concluídos");
    const auto previous = std::array{music.hp, music.score, music.combo, music.mistakes, music.power};
    std::array command{key(target, t + 1000)};
    const std::span<const LeverInput> controls = manual ? std::span(command) : std::span<LeverInput>{};
    check(plan.advance(frame, groups.resolved(), controls), "Lote real recusado");
    const int second = call[miss ? 2 : 1].t + music.window();
    const bool keyFirst = manual && t + 1000 < second;
    check(plan.reason() == (keyFirst ? LeverExit::Command : LeverExit::Notes) &&
              plan.restoredAt() == (keyFirst ? t + 1000 : second) && plan.hits() == (keyFirst ? 1 : 2) &&
              !plan.locked(target) && !plan.locked(other),
          "Ordem de eventos no quadro longo");
    check(previous == std::array{music.hp, music.score, music.combo, music.mistakes, music.power} &&
              music.assisted == 4 - int(miss) && music.mistakes == int(miss) && music.notes == call,
          "Observador alterou o desempenho ou o mapa");
}

void duplicates(LeverLock plan) {
    const int t = plan.start();
    const Side target = plan.target(), other = target == player ? rival : player;
    const GroupResult first{target, t, t, Judgement::Good, false};
    const std::array fake{first,
                          first,
                          GroupResult{target, -1, t + 50, Judgement::Wrong, false},
                          GroupResult{target, t + 1000, t + 1000, Judgement::Perfect, false},
                          GroupResult{other, t + 2000, t + 2000, Judgement::Perfect, false},
                          GroupResult{target, t + 2000, t + 2500, Judgement::Good, false}};
    check(plan.advance(plan.endMs(), fake) && plan.hits() == 1 && plan.reason() == LeverExit::Timeout,
          "Evento alheio, repetido ou inexistente liberou a alavanca");
}

void inspect(const Chart &score, int level, int round, Arrangement version) {
    const int t = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    auto make = [&](const Chart &notes, Side side) {
        return planLeverLock(notes, level, round, version, side);
    };
    check(!make(score, Side::None), "Defesa bloqueada armou o efeito");
    for (Side target : {player, rival}) {
        const auto plan = make(score, target).value();
        check(plan.start() == t && plan.endMs() == t + 4000 && plan.previewMs() == t - 4000, "Relógio");
        boundaries(plan, t + 1000);
        boundaries(plan, t + 3000);
        pauseAndOrder(plan);
        duplicates(plan);
        for (bool miss : {false, true})
            for (bool command : {false, true})
                realGroups(plan, score, level, miss, command);
    }
    for (int rest : {t + 1000, t + 3000}) {
        Chart changed = score;
        const Note extra{rest, 0, 0};
        auto it = std::lower_bound(changed.begin(), changed.end(), extra);
        it[-1].d = rest - it[-1].t + 1;
        check(!make(changed, player), "Cauda invadiu a pausa");
        it[-1].d = 0;
        changed.insert(it, extra);
        check(!make(changed, player), "Ataque em silêncio aceito");
    }
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto chart = song.load(level, true);
            battle::checkRehearsalChart(chart, level, version);
            for (int round = 0; round < Duel::rounds(version); ++round)
                inspect(chart, level, round, version);
            std::cout << diffName[level] << " " << Duel::rounds(version) << " OK\n";
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
