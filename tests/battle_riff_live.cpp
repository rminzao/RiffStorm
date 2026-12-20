// tests/analysis/battle_maps.py and battle_long_maps.py. The four runs play
// the real Insano map on both sides of 70 s. No judgement or HP injection.
#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/input/lane_events.h"
#include <iostream>
#include <tuple>

namespace {
using battle::Arrangement;
using battle::RiffGoal;
using rhythm::Keys;
using rhythm::Session;
using Match = battle::Match<Session>;
constexpr auto me = battle::Side::Player;
enum class Path { WrongFirst, SameBatch, CorrectFirst, EarlyThird };

void play(Match &match, const Session &human, int begin, int end) {
    auto it = lower_bound(human.notes.begin(), human.notes.end(), Note{begin, 0, 0});
    while (it != human.notes.end() && it->t < end) {
        const int at = it->t;
        if (at - 20 >= match.duel.time())
            match.step(at - 20, {});
        Keys pressed{};
        do {
            pressed[human.button(it->l, at)] = true;
            ++it;
        } while (it != human.notes.end() && it->t == at);
        match.step(at, pressed);
    }
}

void push(input::LaneEvents &lanes, int ms, int lane) {
    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.timestamp = Uint32(ms);
    event.key.keysym.scancode = input::keys[lane];
    lanes.push(event, -1);
}

auto run(const Chart &chart, Arrangement version, Path path, bool assist, bool observe) {
    Session human;
    human.reset(chart, 4, 0, false, assist);
    Match match(human, 100, 2019u, false, version, true, true, true, true);
    auto trace = [&] {
        return tuple{match.duel.time(), match.duel.view(me), match.result(), match.attacks(me),
                     match.perfectAttacks(me), human.score, human.hp, human.combo, human.best, human.hits,
                     human.perfect, human.assisted, human.mistakes, human.broken, human.held};
    };
    auto read = [&](optional<RiffGoal> goal, int hits) {
        if (!observe)
            return;
        const auto before = trace();
        const auto cue = match.riffResponse();
        check(cue == match.riffResponse() && before == trace(), "Consultar o riff alterou a partida");
        check(cue.has_value() == goal.has_value() && (!goal || cue->goal == *goal) &&
                  match.duel.view(me).replyHits == hits,
              "Leitura incorreta em " + to_string(match.duel.time()) + " ms");
    };

    match.enqueue(56000, battle::Command::Next);
    match.enqueue(56000, battle::Command::Arm);
    play(match, human, 0, 70000);
    match.step(69700, {});
    const auto call = match.riffCall();
    check(call && call->target == me && call->startsAt == 70000 && call->endsAt == 74000 &&
              match.duel.view(me).defense == battle::Defense::Reverse && !human.mistakes,
          "Jô não devolveu o riff de 2019");
    read(nullopt, 0);
    const int window = human.window();
    const bool early = path == Path::EarlyThird;
    const bool lost = path == Path::WrongFirst || path == Path::SameBatch;
    const auto goal = lost ? RiffGoal::OutOfReach : RiffGoal::Open;
    if (early) {
        play(match, human, 70000, 72000);
        match.step(71000, {});
        read(RiffGoal::Open, 2);
        match.step(72000 - window, {true}); // L2 on the inclusive early edge.
        read(RiffGoal::Pending, 2);
        match.step(72001 - window, {});
        match.pause();
        match.step(74000, {});
        read(nullopt, 2);
        match.resume({});
        match.step(71999, {});
        read(RiffGoal::Pending, 2);
        match.step(72000, {});
        read(RiffGoal::Met, 3);
        match.step(73501 + window, {}); // Fourth pick missed after reaching the target.
    } else {
        match.step(70001 + window, {}); // Miss R2. All three remaining picks matter.
        read(RiffGoal::Open, 0);
        input::LaneEvents lanes;
        const int first = path == Path::WrongFirst ? 0 : 1; // L2 wrong, L1 correct.
        push(lanes, 70500, first);
        if (path == Path::SameBatch) {
            push(lanes, 70500, 1 - first);
            lanes.advance(match, 70500, 70500, lanes.keyboardHeld, {});
        } else {
            lanes.advance(match, 70500, 70500, lanes.keyboardHeld, {});
            // A wrong pick alone has already settled the second miss. The
            // Session finger is still waiting and can score a millisecond later.
            read(goal, lost ? 0 : 1);
            push(lanes, 70501, 1 - first);
            lanes.advance(match, 70501, 70501, lanes.keyboardHeld, {});
        }
        read(goal, lost ? 0 : 1);
        match.step(70525, {});
        match.step(71000, {}); // A fresh advance has cleared Groups::resolved().
        read(goal, lost ? 0 : 1);
        play(match, human, 72000, 74000);
    }
    match.step(73999, {});
    read(lost ? RiffGoal::OutOfReach : RiffGoal::Met, lost ? 2 : 3);
    const int before = human.hp;
    check(!match.duel.view(me).bonus && before < 100, "Bônus antecipado ou teste sem espaço para recuperar");
    match.step(74000, {});
    const int award = lost ? 0 : 4;
    check(match.duel.view(me).bonus == award && human.hp == min(100, before + award),
          "A leitura divergiu do crédito real no fim da resposta");
    read(nullopt, lost ? 2 : 3);
    play(match, human, 74000, 80000);
    match.step(80000, {});
    check(!human.failed && match.duel.time() == 80000, "Trajeto interrompido");
    return trace();
}
} // namespace

int main(int argc, char **argv) {
    try {
        const auto version = argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage
                                                                            : Arrangement::Rehearsal;
        Song song;
        song.dir = fs::current_path();
        const auto notes = song.load(4, true);
        battle::checkRehearsalChart(notes, 4, version);
        const auto chart = battle::roundChart(notes, version);
        for (auto path : {Path::WrongFirst, Path::SameBatch, Path::CorrectFirst, Path::EarlyThird})
            for (bool assist : {false, true})
                check(run(chart, version, path, assist, true) == run(chart, version, path, assist, false),
                      "A partida divergiu com o observador ligado");
        cout << "Riff live OK\n";
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
