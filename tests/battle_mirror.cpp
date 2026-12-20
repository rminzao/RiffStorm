#include "../src/rhythm/session.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace rhythm;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

Keys press(int button) {
    Keys keys{};
    keys[button] = true;
    return keys;
}

int reduced(int level) {
    return (rules[level].penalty + 1) / 2;
}

void boundaries(int level) {
    const int count = rules[level].lanes;
    Session s;
    s.reset({{33999, 0, 0},
             {34000, 0, 0},
             {37999, 0, 0},
             {38000, 0, 0},
             {65999, 0, 0},
             {66000, 0, 0},
             {69999, 0, 0},
             {70000, 0, 0}},
            level);
    for (int begin : {34000, 66000}) {
        const int end = begin + 4000;
        s.step(begin - 4000, {});
        check(s.button(0, begin) == 0, "Mirror applied before announcement");
        s.mirror(begin, end, reduced(level));
        for (int lane = 0; lane < laneCount; ++lane) {
            int expected = lane < count ? count - lane - 1 : lane;
            check(s.button(lane, begin - 1) == lane && s.button(lane, begin) == expected &&
                      s.button(lane, end - 1) == expected && s.button(lane, end) == lane,
                  "Physical label boundary");
        }
        // Identical logical notes one millisecond apart need different buttons.
        check(s.step(begin - 1, press(0)).last == Judgement::Perfect, "Before mirror");
        check(s.step(begin, press(count - 1)).last == Judgement::Perfect, "Mirror onset");
        check(s.held[count - 1] && s.flash[0] == begin && s.flash[count - 1] != begin,
              "Flash moved from logical lane");
        s.step(begin + 20, {});
        check(s.step(end - 1, press(count - 1)).last == Judgement::Perfect, "Last mirrored note");
        check(s.step(end, press(0)).last == Judgement::Perfect, "Normal control restored");
        s.step(end + 20, {});
    }
    check(s.hits == 8 && !s.mistakes && s.combo == 8, "Second round lost an attack");
}

void receptors(int level, bool assist) {
    Session s;
    const int lane = level < 2 ? 0 : 1; // Betim's first attack at 34 s and its answer at 38 s.
    s.reset({{34000, lane, 0}, {38000, lane, 0}}, level, 0, false, assist);
    s.mirror(34000, 38000, reduced(level));
    for (int onset : {34000, 38000}) {
        const int opens = onset - rules[level].window - (assist ? assistMs : 0);
        const int inverted = s.lanes - 1 - lane;
        const int before = onset == 34000 ? lane : inverted;
        const int expected = onset == 34000 ? inverted : lane;
        check(s.receptorButton(lane, opens - 1) == before, "Receptor changed before input window");
        check(s.receptorButton(lane, opens) == expected, "Receptor missed first playable millisecond");
        auto edge = s;
        check(edge.step(opens, press(expected)).last == (assist ? Judgement::Assisted : Judgement::Good),
              "Opening label disagrees with judge");
        const int early = onset - 30; // 33970 and 37970 ms
        check(s.receptorButton(lane, early) == expected && s.button(lane, onset) == expected,
              "Physical receptor and incoming gem disagree");
        check(s.receptorButton(s.lanes, early) == s.lanes, "Inactive receptor was mirrored");
        check(s.step(early, press(expected)).last != Judgement::Wrong && !s.mistakes,
              "Incorrect early physical button");
        s.step(onset + 20, {});
    }
    check(s.hits == 2 && !s.mistakes, "Early receptor hits missing");
}

void holds(int level) {
    Session s;
    s.reset({{33900, 0, 600}, {37800, 0, 700}}, level);
    s.mirror(34000, 38000, reduced(level));
    s.step(33900, press(0));
    s.step(34100, press(0));
    check(s.receptorButton(0, 34100) == 0, "Existing hold label changed at mirror start");
    s.step(34500, {});
    check(s.hits == 1 && s.score == 150 && !s.broken, "Preexisting hold remapped");
    const Keys inverted = press(s.lanes - 1);
    s.step(37800, inverted);
    s.step(38000, inverted);
    check(s.receptorButton(0, 38000) == s.lanes - 1, "Mirrored hold label changed at expiry");
    auto dropped = s;
    s.step(38300, inverted);
    s.step(38500, {});
    check(s.receptorButton(0, 38500) == 0, "Hold label remained after release");
    check(s.hits == 2 && s.score == 300 && !s.mistakes && !s.broken, "Tail lost at mirror end");
    const int before = dropped.hp;
    check(dropped.step(38100, {}).last == Judgement::Dropped, "Dropped tail not detected");
    dropped.step(38500, {});
    check(dropped.broken == 1 && dropped.mistakes == 1 && dropped.hp == before - reduced(level),
          "Tail lost reduced penalty or charged twice");
}

void chord(int level, bool assist) {
    Session s;
    s.reset({{37999, 0, 0}, {37999, 1, 0}}, level, 0, false, assist);
    s.mirror(34000, 38000, reduced(level));
    // The first key lands after the effect has ended. Its chord grace extends
    // the deadline once more, with the original mapping and damage intact.
    const int first = 37999 + s.window(), last = first + chordGraceMs;
    Keys grip = press(s.lanes - 1);
    check(s.step(first, grip).last == (assist ? Judgement::Assisted : Judgement::Good), "Late first finger");
    check(s.receptorButton(1, last) == s.lanes - 2, "Chord grace lost mirrored label");
    auto partial = s;
    grip[s.lanes - 2] = true;
    s.step(last, grip);
    check(s.hits == 2 && !s.mistakes && s.assisted == (assist ? 2 : 0), "Late second finger");
    const int before = partial.hp;
    partial.step(last, partial.held);
    check(!partial.mistakes && partial.combo == 1, "Chord closed early");
    check(partial.step(last + 1, partial.held).last == Judgement::Passed, "Incomplete chord not charged");
    partial.step(last + 1000, {});
    check(partial.hp == before - reduced(level) && partial.mistakes == 1 && !partial.combo,
          "Wrong damage at chord deadline");
}

void directPlayAndRestart(int level) {
    Session s;
    Chart notes{{35000, 0, 0}, {35300, 1, 0, Technique::Hammer}, {35600, 0, 0, Technique::Pull}};
    s.reset(notes, level);
    s.mirror(34000, 38000, reduced(level));
    auto wrong = s;
    check(wrong.step(35000, press(0)).last == Judgement::Wrong, "Original button accepted in mirror");
    wrong.step(35200, {});
    check(wrong.hp == 55 - reduced(level) && wrong.mistakes == 1, "Wrong button charged twice");
    for (auto note : notes) {
        s.step(note.t, press(s.lanes - 1 - note.l));
        s.step(note.t + 25, {});
    }
    check(s.hits == 3 && s.perfect == 3 && !s.mistakes, "Conventional picks on mirrored legato");
    s.reset(notes, level);
    check(s.button(0, 35000) == 0 && s.held == Keys{} && !s.hits, "Mirror survived restart");
    auto normal = s;
    normal.step(35000, press(s.lanes - 1));
    check(normal.hp == 55 - rules[level].penalty, "Penalty survived restart");
    for (auto note : notes) {
        s.step(note.t, press(note.l));
        s.step(note.t + 25, {});
    }
    check(s.hits == 3 && !s.mistakes, "Conventional controls changed");
}
} // namespace

int main() {
    try {
        for (int level = 0; level < rhythm::levels; ++level) {
            boundaries(level);
            holds(level);
            for (bool assist : {false, true}) {
                receptors(level, assist);
                chord(level, assist);
            }
            directPlayAndRestart(level);
        }
        std::cout << "Battle mirror OK: 3/4/5 lanes, early labels, sustain, late chord, damage and restart\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
