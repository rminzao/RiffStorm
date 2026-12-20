#include "../src/rhythm/session.h"
#include <iostream>
#include <stdexcept>
#include <tuple>

namespace {
using namespace rhythm;
using Partial = Session::PartialChord;
using J = Judgement;

void check(bool ok, const char *reason) {
    if (!ok)
        throw std::runtime_error(reason);
}

auto stats(const Session &s) {
    return std::tuple{s.hp, s.score, s.power, s.combo, s.best, s.hits, s.mistakes, s.perfect,
                      s.assisted, s.broken, s.last, s.failed, s.state, s.events, s.held};
}

void edges(int level, bool assist) {
    Session s;
    // Synthetic triad: the installed Easy and Normal maps use single notes.
    s.reset({{1000, 0, 0}, {1000, 1, 0}, {1000, 2, 0}}, level, 0, false, assist);
    s.observe(true);
    const int edge = 1000 + s.window(), end = edge + chordGraceMs;
    const Keys one{true}, two{true, true}, three{true, true, true};
    check(!s.partialChord(1000), "No first finger");
    const J grade = assist ? J::Assisted : J::Good;
    check(s.step(edge, one).last == grade, "Changed first finger judgement");
    auto control = s;
    const auto before = stats(s);
    for (int i = 0; i < 3; ++i)
        check(s.partialChord(edge) == Partial{1000, end, 1, 3}, "First finger not indicated");
    check(before == stats(s) && s.events.size() == 1, "Reading added an event or affected scoring");
    check(s.step(end - 1, two).last == grade && s.partialChord(end - 1) == Partial{1000, end, 2, 3},
          "A second finger restarted the deadline");
    auto missed = s;
    check(s.step(end, three).last == grade && !s.partialChord(end), "Last legal finger not accepted");
    control.step(end - 1, two);
    control.step(end, three);
    check(stats(s) == stats(control) && s.hits == 3 && !s.mistakes && s.combo == 3,
          "The observer changed the outcome");
    missed.step(end, two);
    check(missed.partialChord(end) == Partial{1000, end, 2, 3}, "Inclusive deadline was cut short");
    check(missed.step(end + 1, two).last == J::Passed && !missed.partialChord(end + 1) &&
              missed.mistakes == 1 && !missed.combo && missed.hits == 2, "Late penalty hidden");

    s.reset({{37999, 0, 0}, {37999, 1, 0}}, level, 0, false, assist);
    s.mirror(34000, 38000, (rules[level].penalty + 1) / 2);
    const int late = 37999 + s.window();
    Keys mirrored{};
    mirrored[s.lanes - 1] = true;
    s.step(late, mirrored);
    check(s.partialChord(late) == Partial{37999, late + chordGraceMs, 1, 2},
          "Partial lost the original mirrored stamp");
    mirrored[s.lanes - 2] = true;
    s.step(late + chordGraceMs, mirrored);
    check(!s.partialChord(late + chordGraceMs) && s.hits == 2 && !s.mistakes,
          "A reversed chord required a different button");
}

void examples() {
    Session s;
    for (int at : {16667, 59305}) { // Asfalto and Sunshine, Hard, L2 + R1
        for (bool assist : {false, true}) {
            s.reset({{at, 0, 0}, {at, 2, 0}}, 2, 0, false, assist);
            const int last = at + s.window();
            check(s.step(at, {true}).last == J::Perfect && s.partialChord(at) == Partial{at, last, 1, 2},
                  "A perfect finger was mistaken for a complete attack");
            s.step(at + 40, {});
            check(s.partialChord(last) == Partial{at, last, 1, 2}, "Release erased an earned finger");
            s.step(last, {false, false, true});
            check(!s.partialChord(last) && s.hits == 2 && !s.mistakes, "Final playable colour disappeared");
        }
    }

    const Chart pair{{1000, 0, 0}, {1000, 1, 0}};
    s.reset(pair, 2);
    check(s.step(1000, {true, false, true}).last == J::Wrong && s.hits == 1 && !s.partialChord(1000),
          "A wrong button was hidden by the partial chord");
    s.reset(pair, 2);
    s.step(1000, {true, true});
    check(!s.partialChord(1000) && s.hits == 2, "A simultaneous chord was called partial");
    s.reset({{1000, 0, 500}, {1000, 1, 0}}, 2);
    s.step(1000, {true});
    check(s.partialChord(1000).has_value(), "Sustain head not counted");
    check(s.step(1020, {}).last == J::Dropped && !s.partialChord(1020), "A released tail hid the error");
    s.reset({{1000, 0, 0}, {1300, 1, 0, Technique::Hammer}, {1600, 0, 0, Technique::Pull}}, 2);
    s.step(1000, {true});
    s.step(1300, {true, true});
    check(!s.partialChord(1300), "A hammer-on was mistaken for a chord");
    s.step(1600, {true});
    check(!s.partialChord(1600) && s.hits == 3, "Pull-off misclassified");
}

void overlapping() {
    Session s;
    s.reset({{1000, 0, 0}, {1000, 1, 0}, {1090, 2, 0}}, 2);
    s.step(1000, {true});
    s.step(1090, {false, false, true});
    check(!s.partialChord(1090), "Old incomplete chord masked a newer single hit");
    s.reset({{1000, 0, 0}, {1000, 1, 0}, {1090, 2, 0}, {1090, 3, 0}}, 2);
    s.step(1000, {true});
    s.step(1090, {false, false, true});
    check(s.partialChord(1090) == Partial{1090, 1195, 1, 2}, "Wrong chord in overlapping windows");

    // First hit the future chord, then re-pick its colour for the earlier
    // single note. That single note expires, but still owns the last label.
    s.reset({{1000, 0, 0}, {1090, 0, 0}, {1090, 1, 0}}, 2);
    s.step(1060, {true});
    s.step(1070, {});
    s.step(1090, {true});
    s.step(1110, {});
    check(s.hits == 2 && !s.mistakes && !s.partialChord(1110), "Ambiguous last finger was advertised");
    s.reset({{1000, 0, 0}, {1000, 1, 0}, {1090, 2, 0}, {1090, 3, 0}}, 2);
    s.step(1050, {true, false, true});
    check(!s.partialChord(1050), "One snapshot landed on two different chords");
}
} // namespace

int main() {
    try {
        for (int level = 0; level < rhythm::levels; ++level)
            for (bool assist : {false, true})
                edges(level, assist);
        examples();
        overlapping();
        std::cout << "Partial chord OK\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
