#include "../src/input/lane_events.h"
#include "../src/input/focus.h"
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
using input::LaneEvents;
using rhythm::Keys;
constexpr SDL_JoystickID pad = 8;
constexpr Keys a{true}, b{false, true}, ab{true, true}, abc{true, true, true};
int checks = 0;

void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}

SDL_Event edge(Uint32 stamp, int lane, bool down = true, bool gamepad = false) {
    SDL_Event e{};
    if (!gamepad) {
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.scancode = input::keys[lane];
    } else if (lane == 0 || lane == 3) {
        e.type = SDL_CONTROLLERAXISMOTION;
        e.caxis.which = pad;
        e.caxis.axis = Uint8(lane ? SDL_CONTROLLER_AXIS_TRIGGERRIGHT : SDL_CONTROLLER_AXIS_TRIGGERLEFT);
        e.caxis.value = Sint16(input::trigger + int(down));
    } else {
        e.type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
        e.cbutton.which = pad;
        e.cbutton.button = Uint8(lane == 1   ? SDL_CONTROLLER_BUTTON_LEFTSHOULDER
                                 : lane == 2 ? SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
                                             : SDL_CONTROLLER_BUTTON_A);
    }
    e.common.timestamp = stamp;
    return e;
}

struct Trace {
    std::vector<std::pair<int, Keys>> steps;
    void step(int at, Keys held) { steps.emplace_back(at, held); }

    void expect(std::initializer_list<std::pair<int, Keys>> sequence) {
        check(std::ranges::equal(steps, sequence), "Lost or invented a physical transition");
        steps.clear();
    }
};

void combinations() {
    for (int first = 0; first < rhythm::laneCount; ++first)
        for (int second = 0; second < rhythm::laneCount; ++second) {
            if (first == second)
                continue;
            for (bool left : {false, true})
                for (bool right : {false, true}) {
                    Trace log;
                    LaneEvents q;
                    q.push(edge(800, first, true, left), pad);
                    q.push(edge(800, second, true, right), pad);
                    Keys expected{};
                    expected[first] = expected[second] = true;
                    q.advance(log, 910, 810, q.keyboardHeld, q.padHeld);
                    log.expect({{900, expected}, {910, expected}});
                    check(q.pending.empty() && q.merged() == expected, "Stale chord");
                }
        }

    Trace log;
    LaneEvents q;
    q.push(edge(0, 0, true, true), pad);
    q.push(edge(0, 1), pad);
    q.push(edge(0, 2, true, true), pad);
    q.advance(log, 5, 5, {}, {});
    log.expect({{0, abc}, {5, {}}}); // Final poll remains authoritative.
}

void timeBoundaries() {
    // The editor rounds adjacent ticks to the same calibrated song time.
    // Also test wraparound, a backward clock and the maximum event age.
    Trace log;
    for (auto stamp : {700u, 0xffffffffu}) {
        LaneEvents q;
        q.push(edge(stamp, 0), pad);
        q.push(edge(stamp + 1, 1), pad);
        q.advance(log, 100, stamp + 1, ab, {}, 25);
        log.expect({{100, a}, {100, ab}, {100, ab}});
    }
    LaneEvents q;
    q.push(edge(10, 0), pad);
    q.push(edge(9, 1), pad);
    q.push(edge(10, 2), pad);
    q.advance(log, 15000, 20000, {}, {});
    log.expect({{5000, a}, {5000, ab}, {5000, abc}, {15000, {}}});
    q.push(edge(20100, 0), pad);
    q.advance(log, 14999, 20100, a, {});
    q.push(edge(20100, 1), pad);
    q.advance(log, 14999, 20100, ab, {});
    log.expect({{15000, a}, {15000, a}, {15000, ab}, {15000, ab}});
}

void releases() {
    LaneEvents q;
    Trace log;
    q.push(edge(100, 0, true, true), pad + 1); // Wrong device.
    auto repeat = edge(100, 2);
    repeat.key.repeat = 1;
    q.push(repeat, pad);
    check(q.pending.empty(), "Suppressed input became a press");
    q.push(edge(100, 0), pad);
    q.push(edge(100, 0), pad); // Duplicate key-down.
    q.push(edge(100, 0, false), pad);
    q.push(edge(100, 0), pad);
    q.push(edge(100, 1), pad);
    q.push(edge(100, 0, false), pad);
    q.push(edge(100, 2), pad);
    constexpr Keys bc{false, true, true};
    q.advance(log, 100, 100, bc, {});
    log.expect({{100, a}, {100, {}}, {100, ab}, {100, b}, {100, bc}, {100, bc}});

    rhythm::Session game;
    using enum rhythm::Technique;
    game.reset({{1000, 0, 0}, {1400, 1, 0, Hammer}, {1800, 0, 0, Pull}}, 4);
    LaneEvents song;
    song.push(edge(1000, 0, true, true), pad);
    song.push(edge(1400, 1, true, true), pad);
    song.push(edge(1800, 1, false, true), pad);
    song.push(edge(1800, 0, false, true), pad);
    song.advance(game, 1810, 1810, {}, {});
    check(game.perfect == 3 && !game.mistakes && game.attack[0] == 1800, "Lost the pull-off");
}

void barriers() {
    Trace log;
    LaneEvents q;
    q.pending.push_back({100, {}}); // Unknown replay transition.
    q.push(edge(100, 0), pad);
    q.advance(log, 100, 100, a, {});
    log.expect({{100, {}}, {100, a}, {100, a}});
    q.push(edge(110, 1), pad);
    const auto baseline = q.reset(nullptr);
    check(q.pending.empty() && q.last == -10000 && baseline == q.merged(), "Restart retained an edge");

    input::Focus focus;
    LaneEvents live;
    live.push(edge(200, 0), pad);
    SDL_Event lost{};
    lost.type = SDL_WINDOWEVENT;
    lost.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    check(focus.interrupted(lost, pad), "Focus loss ignored");
    live.advance(log, 200, 200, live.keyboardHeld, live.padHeld);
    focus.ignoreBatch = true;
    auto submit = [&](int lane) {
        if (!focus.suppressed())
            live.push(edge(200, lane), pad);
    };
    submit(2);
    focus.nextBatch();
    lost.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
    focus.interrupted(lost, pad);
    submit(2);
    focus.nextBatch();
    submit(1);
    live.advance(log, 200, 200, live.keyboardHeld, live.padHeld);
    log.expect({{200, a}, {200, a}, {200, ab}, {200, ab}});
}

void firstWindow() {
    for (bool assist : {false, true})
        for (int early : {0, 1}) {
            rhythm::Session game;
            game.reset({{1000, 0, 0}, {1000, 1, 0}}, 4, 0, false, assist);
            const Uint32 stamp = 1000 - game.window() - early;
            LaneEvents q;
            q.push(edge(stamp, 1, true, true), pad);
            q.push(edge(stamp, 0, true, true), pad);
            q.advance(game, 1200, 1200, {}, ab);
            check(game.hits == (early ? 0 : 2) && game.mistakes == early,
                  "Moved the first chord across the early boundary");
        }
}
} // namespace

int main() {
    try {
        combinations();
        timeBoundaries();
        releases();
        barriers();
        firstWindow();
        std::cout << "Lane snapshot OK: 80 ordered pairs, " << checks << " checks\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
