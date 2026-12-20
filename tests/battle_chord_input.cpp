// Run with the short Betim charts via tests/analysis/battle_maps.py.
// Synthetic SDL edges and a physical snapshot drive the same production match.
#include "base.h"
#include "../src/battle/match.h"
#include "../src/input/lane_events.h"
#include <iostream>

namespace {
using rhythm::Keys;
using rhythm::Session;
using Match = battle::Match<Session>;
constexpr auto me = battle::Side::Player;
constexpr Uint32 origin = 10000;
constexpr SDL_JoystickID deviceId = 7;
enum class Input { Clean, Both, FirstR1, FirstL2 };

struct Trace {
    int points, hp, streak, best, hits, perfect, mistakes;
    int attacks, clean, firstGuard, finalGuard;
    bool blocked;
    bool operator==(const Trace &) const = default;
};

void pressPad(input::LaneEvents &lanes, int ms, int lane) {
    SDL_Event event{};
    if (lane) {
        event.type = SDL_CONTROLLERBUTTONDOWN;
        event.cbutton.which = deviceId;
        event.cbutton.button = Uint8(lane == 2 ? SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
                                                : SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    } else {
        event.type = SDL_CONTROLLERAXISMOTION;
        event.caxis.which = deviceId;
        event.caxis.axis = SDL_CONTROLLER_AXIS_TRIGGERLEFT;
        event.caxis.value = input::trigger + 1;
    }
    event.common.timestamp = origin + Uint32(ms);
    lanes.push(event, deviceId);
}

// Reproduce all attacks of the actual chart including the charge and the two
// pickups. No Arm command. Both hands release before the first shield note.
void playUntilGuard(Match &match, const Chart &notes, int guard) {
    auto it = notes.begin();
    while (it != notes.end() && it->t < guard) {
        const int t = it->t;
        if (t - 20 >= match.duel.time())
            match.step(t - 20, {});
        Keys keys{};
        do {
            keys[it->l] = true;
            ++it;
        } while (it != notes.end() && it->t == t);
        match.step(t, keys);
    }
    match.step(27000, {});
    auto view = match.duel.view(me);
    check(view.phase == battle::Phase::Guard && view.target == me &&
              view.power == battle::Power::Invert && !view.guardHits,
          "Expected the first uncut inversion");
}

Trace run(const Chart &chart, int level, bool assist, Input order, int first, int last, int lag,
          int third = -1, bool separate = false) {
    Session player;
    player.reset(chart, level, 0, false, assist);
    Match match(player, 100, 2019u, true, battle::Arrangement::Rehearsal, true, true, true, true);
    const int guard = level ? 28000 : 27500;
    playUntilGuard(match, player.notes, guard);
    check(!player.failed && !player.mistakes && !player.broken && player.held == Keys{},
          "Controls were not neutral");
    const int hpBefore = player.hp;
    const int scoreBefore = player.score, hitsBefore = player.hits, perfectBefore = player.perfect;
    const int attacksBefore = match.attacks(me), cleanBefore = match.perfectAttacks(me);
    input::LaneEvents lanes;
    const int at = guard + last;
    const Keys grip{order != Input::Clean, third >= 0, true};
    if (order == Input::Clean) {
        pressPad(lanes, at, 2);
    } else if (order != Input::Both) {
        // Insert a third pressed key (L1) before, between or after the pair.
        // The next real L1 is 500 ms or more away and cannot claim it.
        if (third == 0)
            pressPad(lanes, at, 1);
        pressPad(lanes, guard + first, order == Input::FirstR1 ? 2 : 0);
        if (separate) {
            // A committed audio update cannot be undone by another event
            // received afterwards, even when SDL reports the same tick.
            lanes.advance(match, at, origin + Uint32(at), {}, lanes.padHeld);
        }
        if (third == 1)
            pressPad(lanes, at, 1);
        pressPad(lanes, at, order == Input::FirstL2 ? 2 : 0);
        if (third == 2)
            pressPad(lanes, at, 1);
    }
    // A snapshot and edges within one tick must describe the same final grip.
    // A second edge one millisecond later is deliberately a separate action.
    lanes.advance(match, at + lag, origin + Uint32(at + lag), {}, grip);
    const auto guardNow = match.duel.view(me);
    Trace trace{player.score - scoreBefore, player.hp, player.combo, player.best,
                player.hits - hitsBefore, player.perfect - perfectBefore, player.mistakes,
                match.attacks(me) - attacksBefore, match.perfectAttacks(me) - cleanBefore,
                guardNow.guardHits, 0, false};
    check(trace.hits == 1 && trace.perfect == 1 && trace.mistakes == int(order != Input::Clean),
          "Unexpected Session input count");
    check(player.held == grip && match.result() == battle::Outcome::Playing,
          "Wrong physical grip or premature stop");
    match.step(at + lag + 30, {});
    match.step(28500, {false, true}); // One further real shield note.
    match.step(28535, {});
    match.step(30000, {});           // Miss the last guard, seal before the next pick.
    const auto final = match.duel.view(me);
    trace.finalGuard = final.guardHits;
    trace.blocked = final.defense == battle::Defense::Block;
    check(final.phase == battle::Phase::Preview && trace.finalGuard == trace.firstGuard + 1 &&
              trace.blocked == (trace.finalGuard == 2),
          "Unexpected guard boundary");
    if (order == Input::Clean) {
        check(trace.blocked && trace.attacks == 1 && trace.clean == 1 && trace.streak == hitsBefore + 1 &&
                  trace.points == 400 && trace.hp == std::min(100, hpBefore + 2),
              "The isolated R1 must count as one perfect guard at 4x");
    } else if (order == Input::Both) {
        check(!trace.blocked && !trace.attacks && !trace.clean && !trace.firstGuard && !trace.streak &&
                  trace.points == 400 && trace.hp == std::min(100, hpBefore + 2) - rhythm::rules[level].penalty,
              "The stray key must invalidate the guard, retaining the correct finger's score");
    }
    return trace;
}

void exercise(const Chart &chart, int level, bool assist) {
    auto path = [&](Input order, int first = 0, int last = 0, int third = -1) {
        const auto row = run(chart, level, assist, order, first, last, 0, third);
        // SDL ages deliver the same pending edges in a frame 11 ms later.
        // A bare snapshot has no timestamp, so it is compared only at t.
        if (order != Input::Both)
            check(row == run(chart, level, assist, order, first, last, 11, third),
                  "Timestamped events depend on the rendering cadence");
        return row;
    };
    path(Input::Clean);
    const auto both = path(Input::Both);
    const auto three = path(Input::Both, 0, 0, 0);
    check(three == both, "A second stray must not double the penalty");
    for (auto order : {Input::FirstR1, Input::FirstL2}) {
        check(path(order) == both, "Simultaneous R1 and L2 disagree with the complete snapshot");
        // R1/L2 in either order and L1 in all three positions cover 3! permutations.
        for (int position = 0; position < 3; ++position)
            check(path(order, 0, 0, position) == three,
                  "A three-key permutation changed score, HP, combo or guard");
    }

    // A valid press just before the beat remains pending. A wrong button
    // on the beat still voids it. A subsequent error cannot reopen a guard.
    const auto early = path(Input::FirstR1, -1, 0);
    const auto late = path(Input::FirstR1, 0, 1);
    check(early == both, "Early pick credited before its own guard slot");
    check(late.blocked && late.attacks == 1 && late.clean == 1 && late.firstGuard == 1 &&
              !late.streak && late.points == both.points && late.hp == both.hp,
          "A later button undid the confirmed guard or escaped the error cost");

    // A correction after an actual error still scores but the streak is
    // already broken. It can no longer buy this attack at 4x or a shield.
    const auto corrected = path(Input::FirstL2, 0, 1);
    check(corrected == path(Input::FirstL2, -1, 0) && !corrected.blocked &&
              !corrected.attacks && !corrected.streak && corrected.points == 100,
          "An earlier stray became simultaneous or recovered the previous multiplier");
    check(run(chart, level, assist, Input::FirstR1, 0, 0, 0, -1, true) == late,
          "Two SDL batches reopened a settled attack");
    check(run(chart, level, assist, Input::FirstL2, 0, 0, 0, -1, true) == corrected,
          "A later SDL batch erased an earlier penalty");
}
} // namespace

int main() {
    int level = 0;
    bool assist = false;
    try {
        Song song;
        song.dir = fs::current_path();
        for (; level < rhythm::levels; ++level) {
            const auto chart = song.load(level, true);
            for (bool enabled : {false, true}) {
                assist = enabled;
                exercise(chart, level, assist);
            }
        }
        std::cout << "Betim guard input OK: 5 levels, 2 timing modes, 280 input paths + 20 batch boundaries\n";
    } catch (const std::exception &e) {
        std::cerr << "Guard level=" << level << " assist=" << assist << ": " << e.what() << '\n';
        return 1;
    }
}
