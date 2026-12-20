#include "../src/rhythm/session.h"
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {
using namespace rhythm;
constexpr int expert = 3;
constexpr Keys green{true};
constexpr Keys red{false, true};
constexpr Keys both{true, true};
constexpr Keys triple{true, true, true};

void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}

void windows() {
    constexpr int normal[] = {155, 130, 105, 85, 65};
    constexpr int perfect[] = {75, 55, 45, 35, 26};
    for (int level = 0; level < levels; ++level) {
        for (bool assist : {false, true}) {
            const int limit = normal[level] + (assist ? 45 : 0);
            require(hitWindow(level, assist) == limit, "Window differs from setlist");
            for (int delta = -limit - 1; delta <= limit + 1; ++delta) {
                Session r;
                r.reset({{1000, 0, 0}}, level, 0, false, assist);
                const auto result = r.step(1000 + delta, green);
                const int offset = std::abs(delta);
                const int points = offset <= perfect[level]  ? 100
                                   : offset <= normal[level] ? 70
                                   : offset <= limit         ? 40
                                                             : 0;
                require(r.score == points, "Wrong grade at window boundary");
                require(r.perfect == (points == 100) && r.assisted == (points == 40), "Wrong counters");
                if (points) {
                    require(r.hits == 1 && r.combo == 1 && r.hp == 57, "Legal timing lost combo");
                    if (points == 40)
                        require(result.last == Judgement::Assisted, "Missing assisted feedback");
                } else {
                    r.step(1500, {});
                    require(r.hits == 0 && r.mistakes == 1 && r.hp == 55 - rules[level].penalty,
                            "Near miss charged twice");
                }
            }
        }
    }
}

void chords() {
    const Chart chord{{1000, 2, 0}, {1000, 0, 0}, {1000, 1, 0}};
    Session r;
    r.reset(chord, expert);
    r.step(1000, both);
    r.step(1085, both);
    require(r.score == 200 && r.combo == 2 && r.mistakes == 0, "Premature chord penalty");
    require(r.step(1086, {}).last == Judgement::Passed, "Missing chord feedback");
    require(r.hp == 53 && r.combo == 0 && r.pct() == 66 && r.mistakes == 1, "Partial chord");
    r.reset(chord, expert);
    r.step(1300, {});
    require(r.hp == 49 && r.mistakes == 1 && r.state == std::vector<int>{2, 2, 2}, "Missed chord");
    r.reset(chord, expert);
    r.step(915, green);
    r.step(1085, triple);
    require(r.combo == 3 && r.score == 210, "Grace shortened an existing window");

    for (bool assist : {false, true}) {
        r.reset(chord, expert, 0, false, assist);
        r.step(1085, green);
        r.step(1154, both);
        r.step(1155, triple);
        require(r.hits == 3 && r.assisted == 0 && r.score == 210, "Chord grace lost a legal Good");
        r.reset(chord, expert, 0, false, assist);
        const int edge = 1000 + r.window();
        r.step(edge, green);
        r.step(edge + 69, both);
        r.step(edge + 71, triple);
        require(r.hits == 2 && r.mistakes == 1 && !r.combo, "Grace restarted or charged twice");
        r.reset(chord, expert, 0, false, assist);
        r.step(edge + 1, triple);
        require(!r.hits && r.mistakes == 1, "Grace granted before first legal tap");
    }

    r.reset({{1000, 0, 0}, {1000, 1, 0}, {1000, 2, 0}, {1040, 3, 0}}, expert, 0, false, true);
    r.step(1130, green);
    r.step(1171, both);
    require(r.state[3] == 2 && r.state[2] == 0, "Grace leaked to a different timestamp");
    r.step(1200, triple);
    require(r.assisted == 3 && r.hits == 3 && r.mistakes == 1, "Assisted chord at grace boundary");
}

void mistakesAndRepeats() {
    Session r;
    r.step(0, {});
    require(!r.score && !r.mistakes && !r.pct(), "Uninitialized session granted a sustain");
    r.reset({{1000, 0, 0}}, 0, 0, false, true);
    require(r.step(800, red).last == Judgement::Wrong, "Wrong button ignored at assisted opening");
    r.step(1000, green);
    require(r.hits == 1 && r.mistakes == 1 && !r.combo, "Correction should score but not restore combo");
    r.reset({{1000, 0, 0}}, expert);
    require(r.step(1000, red).last == Judgement::Wrong, "Wrong lane");
    r.step(1200, {});
    require(r.hp == 49 && r.hits == 0 && r.mistakes == 1, "Wrong button and passed penalty");
    r.reset({{1000, 1, 0}}, expert);
    r.step(1000, triple);
    require(!r.combo && r.hits == 1 && r.mistakes == 1, "Stray keys in a chord");
    r.reset({{1000, 0, 0}, {1400, 1, 0}}, expert);
    r.step(1000, red);
    r.step(1600, {});
    require(r.mistakes == 2 && r.hp == 43, "Independent misses merged");
    r.reset({{1000, 0, 0}, {1160, 0, 0}}, expert, 0, false, true);
    r.step(1090, green);
    require(r.state == std::vector<int>{0, 1}, "Not the nearest repeat");
    r.step(1160, green);
    require(r.hits == 1, "Held key generated another attack");
    r.reset({{1000, 0, 0}, {1160, 0, 0}}, expert, 0, false, true);
    r.step(1080, green);
    require(r.state == std::vector<int>{1, 0}, "Tie skipped earlier note");
    r.step(1081, {});
    r.step(1160, green);
    require(r.hits == 2 && r.combo == 2, "Fast re-strum");
    r.reset({{1000, 0, 0}}, expert);
    r.held[0] = true;
    r.step(980, green);
    require(!r.hits, "Resume injected a press");
    r.step(985, {});
    r.step(1000, green);
    require(r.hits == 1 && !r.assist, "Release after resume or strict reset");
}

void sustainsAndBoost() {
    Session r;
    r.reset({{1000, 0, 500}, {1000, 1, 500}}, expert);
    r.step(1000, both);
    require(r.step(1424, {}).last == Judgement::Dropped, "Released early");
    r.step(1600, {});
    require(r.mistakes == 1 && r.broken == 2 && r.pct() == 0 && r.score == 200, "Broken chord tails");
    r.reset({{1000, 0, 500}, {1000, 1, 500}}, expert);
    r.step(1000, green);
    r.step(1120, green);
    r.step(1200, {});
    require(r.mistakes == 1 && r.broken == 1, "Broken sustain after partial chord");
    r.reset({{1000, 0, 500}}, expert);
    r.step(1000, green);
    r.step(1425, {});
    require(!r.broken && r.score == 150, "Release tolerance");
    Chart chain;
    for (int i = 0; i < 10; ++i)
        chain.push_back({1000 + i * 400, 0, 0});
    r.reset(chain, expert, 0, false, true);
    require(!r.activate(1), "Free power");
    r.power = 50;
    require(r.activate(990) && r.boost == 4990 && !r.power, "Activation");
    for (auto n : chain) {
        r.step(n.t + 130, green);
        r.step(n.t + 145, {});
    }
    require(r.score == 880 && r.assisted == 10 && r.combo == 10 && !r.power, "Assisted multiplier");
    r.reset(chain, expert);
    require(r.step(6000, {}).warning && r.failed && !r.hp, "Failure and warning");
    r.reset(chain, expert, 0, true);
    require(!r.step(6000, {}).warning && !r.failed && r.mistakes == 10, "Practice should keep running");
}

Session replay(int fps) {
    Session r;
    r.reset(
        {{1000, 0, 0}, {1110, 0, 0}, {1500, 1, 0}, {1500, 3, 0}, {1800, 2, 350}, {2200, 4, 0}, {2610, 0, 0}},
        expert, 0, false, true);
    const std::pair<int, Keys> events[] = {{995, green},  {998, {}},
                                           {1110, green}, {1112, {}},
                                           {1610, red},   {1660, {false, true, false, true}},
                                           {1662, {}},    {1790, {false, false, true}},
                                           {2080, {}},    {2218, green},
                                           {2223, {}},    {2490, green},
                                           {2491, {}}};
    int event = 0;
    Keys keys{};
    for (int frame = 0; frame <= 3 * fps; ++frame) {
        const int time = frame * 1000 / fps;
        while (event < int(std::size(events)) && events[event].first <= time) {
            keys = events[event].second;
            r.step(events[event++].first, keys);
        }
        r.step(time, keys);
    }
    return r;
}
} // namespace

int main() {
    try {
        windows();
        chords();
        mistakesAndRepeats();
        sustainsAndBoost();
        for (int fps : {24, 30, 60, 120, 144, 240}) {
            const auto r = replay(fps);
            require(r.score == 470 && r.hp == 61 && r.hits == 6 && r.perfect == 3 && r.assisted == 3 &&
                        r.mistakes == 1 && r.combo == 1 && r.best == 5 && r.pct() == 85 && !r.broken,
                    "FPS changed timestamped replay");
        }
        std::cout << "Rhythm OK: timing boundaries, chords, holds, repeats, replays at 24-240 FPS\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
