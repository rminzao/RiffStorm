// Run via battle_maps.py and battle_long_maps.py. Drive the two real picks
// through Match. No direct edits to the Session, cut receipt or charge count.
#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/input/lane_events.h"
#include <iostream>
#include <string_view>

namespace {
using namespace battle;
using enum Side;
using rhythm::Keys;
using rhythm::Session;
using Game = Match<Session>;

enum class Path { Wait, Repeat, Held, EarlyEdges, TooLate, GoodFirst, WrongFirst, GoodThenWrong, WrongThenGood };

void play(Game &match, const Chart &notes, int begin, int end) {
    auto it = lower_bound(notes.begin(), notes.end(), Note{begin, 0, 0});
    while (it != notes.end() && it->t < end) {
        const int t = it->t;
        Keys keys{};
        int release = t + 40;
        do {
            keys[it->l] = true;
            release = max(release, it->t + it->d);
            ++it;
        } while (it != notes.end() && it->t == t);
        match.step(t, keys);
        match.step(release, {});
    }
}

void run(const Chart &notes, int level, Arrangement version, bool assist, Path path) {
    Session game;
    game.reset(notes, level, 0, false, assist);
    Game match(game, 100, 2019u, true, version, true, true, true, true);
    auto player = [&] { return match.duel.view(Player); };
    auto pending = [&](bool expected) {
        const auto before = player();
        const int hp = game.hp, score = game.score;
        check(match.cutPending() == expected && match.cutPending() == expected &&
                  before == player() && hp == game.hp && score == game.score,
              "Estado de espera incorreto em " + to_string(match.duel.time()) + " ms");
    };
    pending(false);
    play(match, notes, 0, 25000);
    match.step(25000, {});
    const auto *cut = match.cutAttempt();
    check(cut && match.cutAvailable() && player().charges == 2 && player().power == Power::Invert &&
              !game.failed && !game.mistakes, "Sem ataque de Jô");
    pending(false);
    const int window = game.window(), early = 26000 - window;
    const bool late = path == Path::TooLate, edges = path == Path::EarlyEdges || late;
    check(cut->plan().reserveUntil == early && cut->plan().notes[0].l == 0 &&
              cut->plan().notes[1].l == 1, "Corte fora da grade");
    match.enqueue(edges ? early - int(!late) : 25000, Command::Arm);
    match.step(25500, {false, true}); // L1 lasts to 25,880 on all maps.
    if (edges) {
        // Keep the preceding L1 down while entering L2 at the first legal ms.
        match.step(early - 1, {false, true});
        pending(false);
        match.step(early, {true, true});
        pending(!late);
        match.step(25999, {true, true});
        pending(!late);
        match.step(26000, {true, true});
    } else {
        match.step(25880, {});
        match.step(26000, {true});
    }
    pending(false);
    match.step(26040, {});
    check(cut->hits() == int(!late) && player().charges == 2 && !game.mistakes,
          "Primeira palhetada alterou a reserva");

    // Drive real logical edges. Adjacent same-tick presses coalesce. Two
    // separate presses remain ordered even when both precede the target.
    input::LaneEvents lanes;
    auto key = [&](int at, int lane, bool down) {
        SDL_Event event{};
        event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        event.key.timestamp = Uint32(at);
        event.key.keysym.scancode = input::keys[lane];
        lanes.push(event, -1);
    };
    auto frame = [&](int at) { lanes.advance(match, at, Uint32(at), lanes.keyboardHeld, {}); };
    const int at = 26500 - (edges ? window : min(window, 100));
    const bool wrongFirst = path == Path::WrongFirst || path == Path::WrongThenGood;
    const bool split = path == Path::GoodThenWrong || path == Path::WrongThenGood;
    const bool paired = wrongFirst || split || path == Path::GoodFirst;
    frame(at - 1);
    pending(false);
    key(at, wrongFirst ? 0 : 1, true);
    if (paired)
        key(at + int(split), wrongFirst ? 1 : 0, true);
    frame(at + 1);
    pending(!late);
    if (path != Path::Held)
        key(at + 20, 1, false);
    if (paired)
        key(at + 20, 0, false);
    frame(at + 30);
    if (level == 4 && assist && !edges)
        check(match.duel.time() == 26430 && cut->hits() == 1 && cut->misses() == 0,
              "A segunda palhetada foi selada antes dos 26.500 ms");
    pending(!late);
    const auto before = player();
    match.pause();
    match.step(31000, {});
    pending(false);
    check(match.duel.time() == at + 30, "A pausa avançou o relógio do corte");
    match.resume(lanes.keyboardHeld);
    check(player() == before, "Retomada alterou o corte");
    pending(!late);

    const int hp = game.hp;
    if (path == Path::Repeat) {
        const int again = min(at + 70, 26479); // 26,470 in the assisted Insano case.
        key(again, 1, true);
        key(again + 20, 1, false);
    }
    frame(26499);
    pending(!late);
    check(player().charges == 2 && player().cut == CutResult::None,
          "O aviso antecipou o débito");
    frame(26500);
    pending(false);
    const bool failed = paired || path == Path::Repeat;
    const auto result = late ? CutResult::None : failed ? CutResult::Failed : CutResult::Interrupted;
    check(player().cut == result && player().charges == 2 - int(failed) &&
              game.mistakes == int(failed) && cut->hits() == (late ? 0 : failed ? 1 : 2),
          "A ordem das entradas alterou a cobrança do corte");
    if (!paired)
        check(game.hp == hp - (failed ? rules[level].penalty : 0), "Dano incorreto ao repetir ou segurar");
    if (path == Path::Held)
        key(26530, 1, false);
    frame(26750);
    check(player().charges == 2 - int(failed), "Custo duplicado");

    play(match, notes, 27000, 30000);
    match.step(30000, {});
    const auto defense = late ? Defense::Reverse : failed ? Defense::Block : Defense::None;
    check(player().defense == defense && player().charges == (late || failed ? 1 : 2),
          "A tentativa alterou a devolução ou impediu o bloqueio");
    pending(false);

    if (path == Path::Wait) {
        // During the player's recovery Jô may reserve a cut. Even a real
        // early L1 by the player must not reveal the opponent's decision.
        play(match, notes, 30000, 56000);
        for (int i = 0; i < 4; ++i)
            match.enqueue(56000, Command::Next);
        match.enqueue(56000, Command::Arm);
        play(match, notes, 56000, 58500);
        match.step(58500 - window, {false, true});
        check(match.improvAttempt() && !match.cutAttempt() && player().attacker == Player,
              "Reserva de Jô revelada antes do julgamento");
        pending(false);
    }
}
} // namespace

int main(int argc, char **argv) {
    try {
        const auto version = argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage
                                                                            : Arrangement::Rehearsal;
        Song song;
        song.dir = fs::current_path();
        int total = 0;
        for (int level = 0; level < levels; ++level) {
            const auto source = song.load(level, true);
            checkRehearsalChart(source, level, version);
            const auto notes = roundChart(source, version);
            for (bool assist : {false, true})
                for (auto path : {Path::Wait, Path::Repeat, Path::Held, Path::EarlyEdges, Path::TooLate,
                                  Path::GoodFirst, Path::WrongFirst, Path::GoodThenWrong, Path::WrongThenGood}) {
                    run(notes, level, version, assist, path);
                    ++total;
                }
        }
        cout << "Cut buffer OK: " << total << '\n';
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
