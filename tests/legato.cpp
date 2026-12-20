#include "../src/rhythm/session.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace rhythm;
using enum Technique;
constexpr Keys low{true};
constexpr Keys high{false, true};
constexpr Keys pair{true, true};
constexpr Keys three{true, true, true};
const Chart riff{{1000, 0, 0}, {1400, 1, 0, Hammer}, {1800, 0, 0, Pull}};

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void replay(int fps, bool conventional) {
    // L1, R1, R2, R1, L1, repeating the four linked transitions.
    Chart notes{{1000, 1, 0}};
    for (int pass = 0; pass < 3; ++pass) {
        const int t = 1000 + 440 * pass;
        notes.push_back({t + 110, 2, 0, Hammer});
        notes.push_back({t + 220, 3, 0, Hammer});
        notes.push_back({t + 330, 2, 0, Pull});
        notes.push_back({t + 440, 1, 0, Pull});
    }
    Session r;
    r.reset(notes, 4);
    Keys keys{};
    int event = 0;
    for (int frame = 0; frame < 3 * fps; ++frame) {
        int t = frame * 1000 / fps;
        while (event < int(notes.size())) {
            const auto &note = notes[event];
            const int at = note.t + (event % 2 ? 7 : -6);
            if (at > t)
                break;
            if (conventional || note.technique != Pull)
                keys[note.l] = true;
            else
                keys[notes[event - 1].l] = false;
            r.step(at, keys);
            require(r.attack[note.l] == at, "Used frame time instead of event time");
            if (conventional) {
                keys = {};
                r.step(at, keys);
            }
            ++event;
        }
        r.step(t, keys);
    }
    require(event == 13 && r.combo == 13 && r.perfect == 13 && r.hits == 13 && r.pct() == 100 &&
                r.score == 1700 && r.power == 39 && r.hp == 81 && !r.mistakes,
            "Replay or fallback changed scoring");
}

void windows() {
    for (int level = 0; level < levels; ++level) {
        for (bool help : {false, true}) {
            const int limit = hitWindow(level, help);
            for (int delta = -limit - 1; delta <= limit + 1; ++delta) {
                Session r;
                r.reset(riff, level, 0, false, help);
                r.step(1000, low);
                r.step(1400, pair);
                auto result = r.step(1800 + delta, low);
                r.step(2300, low);
                const int gap = std::abs(delta);
                const int points = gap <= rules[level].perfect  ? 100
                                   : gap <= rules[level].window ? 70
                                   : gap <= limit               ? 40
                                                                : 0;
                require(r.score == 200 + points && r.hits == (points ? 3 : 2), "Wrong release timing");
                require(r.mistakes == (points ? 0 : 1) && r.combo == (points ? 3 : 0),
                        "Pull broke combo or double charged");
                require(r.assisted == (points == 40) && r.perfect == 2 + (points == 100), "Wrong pull grade");
                if (points == 40)
                    require(result.last == Judgement::Assisted, "Missing assisted feedback");
            }
        }
    }
}

void invalidMarkers() {
    static_assert(Note{1, 2, 0}.technique == Pick);
    require(effectiveTechnique(riff, 1) == Hammer && effectiveTechnique(riff, 2) == Pull,
            "Valid marker hidden");
    auto blocked = [](Chart notes, const Keys &top) {
        Session r;
        r.reset(notes, 3);
        r.step(1000, low);
        r.step(1400, top);
        int before = r.hits;
        r.step(1800, low);
        require(r.hits == before, "Release awarded on an invalid phrase");
    };
    blocked({{1000, 0, 0}, {1400, 1, 0}, {1800, 0, 0}}, pair);
    blocked({{1000, 0, 0}, {1400, 1, 0}, {1800, 0, 0, Pull}}, pair);
    blocked({{1000, 0, 0}, {1400, 1, 0, Hammer}, {1800, 0, 0, Pull}, {1800, 2, 0}}, pair);
    blocked({{1000, 0, 0}, {1400, 1, 0, Hammer}, {1400, 2, 0}, {1800, 0, 0, Pull}}, three);
    for (int i = 0; i < 3; ++i) {
        Chart notes = riff;
        notes[i].d = 350;
        blocked(notes, pair);
        require(effectiveTechnique(notes, i == 0 ? 1 : i) == Pick, "Marked sustain");
    }
    Chart repeated = riff;
    repeated.back().l = 1;
    require(effectiveTechnique(repeated, 2) == Pick, "Repeated colour legato");
    blocked(repeated, pair);
    repeated.back().technique = Hammer;
    repeated.back().l = 0;
    require(effectiveTechnique(repeated, 2) == Pick, "Descending hammer");
    blocked(repeated, pair);
    Session r;
    r.reset({{1000, 0, 0}, {1400, 1, 650, Hammer}, {1800, 0, 0, Pull}}, 3);
    r.step(1000, low);
    r.step(1400, pair);
    r.step(1800, low);
    require(r.hits == 2 && r.broken == 1 && r.mistakes == 1, "Dropped hold gave a pull");
}

void normalize() {
    Chart impossible{{1000, 0, 0}, {1200, 2, 0, Hammer}, {1400, 1, 0, Pull}};
    require(normalizeTechniques(impossible) == 1 && impossible[1].technique == Hammer &&
                impossible[2].technique == Pick,
            "Pull to an unplayed fret");
    require(!normalizeTechniques(impossible), "Normalization is not idempotent");
    Chart hidden{{1000, 0, 0}, {1200, 1, 0, Hammer}, {1400, 2, 0, Hammer}, {1600, 0, 0, Pull}};
    require(normalizeTechniques(hidden) == 1 && hidden.back().technique == Pick,
            "Middle held finger hides target");
    Chart jump{{1000, 0, 0}, {1600, 2, 0, Hammer}, {2200, 0, 0, Pull}};
    require(!normalizeTechniques(jump), "Valid non-adjacent frets or 600 ms limit");
    Session r;
    r.reset(jump, 3);
    r.step(1000, low);
    r.step(1600, {true, false, true});
    r.step(2200, low);
    require(r.combo == 3, "Valid leap blocked");
    jump.back().t = 2201;
    r.reset(jump, 3);
    require(r.notes.back().technique == Pick, "Gap kept stale pull");
    r.step(1000, low);
    r.step(1600, {true, false, true});
    r.step(2201, low);
    require(r.hits == 2, "Released through a rest");
    jump[1].t = 1601;
    require(normalizeTechniques(jump) == 2 && jump[1].technique == Pick && jump.back().technique == Pick,
            "Long gap left a marked phrase without an anchor");
    Chart broken{
        {1000, 0, 0}, {1200, 4, 0, Hammer}, {1400, 2, 0, Pull}, {1600, 3, 0, Hammer}, {1800, 2, 0, Pull}};
    require(normalizeTechniques(broken) == 1 && broken.back().technique == Pull,
            "Invalid marker damaged next valid phrase");
}

void interruptions() {
    Session r;
    auto start = [&] {
        r.reset(riff, 3);
        r.step(1000, low);
        r.step(1400, pair);
    };
    start();
    for (int t = 1410; t <= 2000; t += 10)
        r.step(t, pair);
    require(r.hits == 2 && r.mistakes == 1, "Static grip gave a hit");
    start();
    r.step(1800, {});
    require(r.hits == 2, "Released both fingers");
    start();
    r.step(1800, high);
    require(r.hits == 2, "Released lower finger");
    start();
    r.step(1800, {true, false, true});
    require(r.hits == 2 && r.mistakes == 1, "Stray key gave a pull");
    start();
    r.step(1590, low);
    r.step(1800, low);
    require(r.hits == 2, "Buffered a premature release");
    r.step(1801, {});
    r.step(1802, low);
    require(r.hits == 3 && r.combo == 3, "Conventional recovery failed");
    r.reset({{1000, 0, 0}, {1100, 1, 0, Hammer}, {1200, 0, 0, Pull}}, 3);
    r.step(1000, low);
    r.step(1150, pair);
    r.step(1150, low);
    require(r.hits == 2, "Two notes from a same-time bounce");
    r.reset(riff, 3);
    r.held = low;
    r.step(1000, low);
    r.step(1400, pair);
    r.step(1800, low);
    require(r.hits == 1 && r.mistakes == 1, "Unplayed root armed a release");
    r.reset({{1000, 0, 0},
             {1400, 1, 0, Hammer},
             {1800, 0, 0, Pull},
             {2200, 0, 0},
             {2600, 1, 0, Hammer},
             {3000, 0, 0, Pull}},
            3);
    r.step(1000, low);
    r.step(1400, pair);
    r.step(1450, three);
    r.step(1452, pair);
    r.step(1800, low);
    require(r.hits == 2 && !r.combo, "Error did not interrupt phrase");
    r.step(1801, {});
    r.step(1802, low);
    r.step(1803, {});
    r.step(2200, low);
    r.step(2600, pair);
    r.step(3000, low);
    require(r.hits == 6 && r.mistakes == 1 && r.combo == 4, "New phrase did not recover");
}
} // namespace

int main() {
    try {
        windows();
        invalidMarkers();
        normalize();
        interruptions();
        for (int fps : {24, 30, 60, 90, 120, 144, 240}) {
            replay(fps, false);
            replay(fps, true);
        }
        std::cout << "Legato OK: five levels, assisted timing, interruptions, fallback and 24-240 FPS\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
