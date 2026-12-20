#include "../src/rhythm/ending.h"
#include "../src/rhythm/session.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace rhythm;

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void checkFrames(const Chart &notes, int level, bool assist, int offset, int due) {
    for (int rate : {22'050, 44'100, 48'000}) {
        const auto frames = endingSilenceFrames(notes, 0, level, assist, offset, rate);
        const auto needed = std::int64_t{due + offset} * rate;
        require(frames * 1000 >= needed && (frames - 1) * 1000 < needed, "PCM deadline rounded incorrectly");
        require(endingSilenceFrames(notes, frames - 1, level, assist, offset, rate) == 1,
                "One missing PCM frame lost");
        require(endingSilenceFrames(notes, frames, level, assist, offset, rate) == 0,
                "Exact ending padded twice");
        require(endingSilenceFrames(notes, frames + rate, level, assist, offset, rate) == 0,
                "Song with safe tail changed");
    }
}

void checkAttack(int level, bool assist, int offset, bool partial) {
    constexpr int stamp = 1234;
    Chart notes{{stamp, 0, 0}};
    if (partial)
        notes.push_back({stamp, 1, 0});
    Session game;
    game.reset(notes, level, 0, false, assist);
    const int limit = stamp + game.window();
    const int deadline = limit + (partial ? chordGraceMs : 0);
    const Keys buttons{partial};
    game.step(limit, buttons);
    game.step(deadline, buttons);
    require(game.mistakes == 0 && game.hits == int(partial), "Inclusive last tick lost");

    auto complete = game;
    complete.step(deadline, Keys{true, partial});
    require(complete.pct() == 100 && !complete.mistakes, "Last legal press denied");
    require(game.step(deadline + 1, buttons).last == Judgement::Passed && game.mistakes == 1,
            "The real judge did not close the attack");
    checkFrames(notes, level, assist, offset, deadline + 1);
}

void checkTails(int level, bool assist, int offset) {
    const Chart overlapping{{200, 0, 2801}, {400, 1, 2222}, {2000, 2, 0}};
    checkFrames(overlapping, level, assist, offset, 3001);
    const Chart chord{{800, 0, 0}, {800, 1, 900}, {800, 2, 0}};
    checkFrames(chord, level, assist, offset, 1700);

    // The last chart row does not necessarily have the last deadline.
    const Chart dense{{1000, 0, 0}, {1000, 1, 0}, {1000 + chordGraceMs / 2, 2, 0}};
    checkFrames(dense, level, assist, offset, 1000 + hitWindow(level, assist) + chordGraceMs + 1);
}

void invalid() {
    auto rejects = [](const Chart &notes, int frames, int level, int rate) {
        try {
            (void)endingSilenceFrames(notes, frames, level, false, 0, rate);
        } catch (const std::invalid_argument &) {
            return;
        }
        throw std::runtime_error("Invalid input accepted");
    };
    rejects({}, -1, 0, 44100);
    rejects({}, 0, -1, 44100);
    rejects({}, 0, levels, 44100);
    rejects({}, 0, 0, 0);
    rejects({{5, 0, 0}, {4, 1, 0}}, 0, 0, 44100);
    rejects({{0, 1, -1}}, 0, 0, 44100);
    rejects({{-1, 0, 0}}, 0, 0, 44100);
}
} // namespace

int main() {
    try {
        for (int level = 0; level < levels; ++level)
            for (bool assist : {false, true})
                for (int offset : {-300, 0, 300}) {
                    checkAttack(level, assist, offset, false);
                    checkAttack(level, assist, offset, true);
                    checkTails(level, assist, offset);
                }
        static_assert(endingSilenceFrames({}, 0, 0, true, 300) == 0);
        constexpr Note early[]{{0, 0, 0}};
        static_assert(endingSilenceFrames(early, 0, 0, true, -300) == 0);
        // The unpadded BH edits, measured before adding their safety margin.
        constexpr Note asfalto[]{{36250, 2, 312}, {36250, 4, 312}};
        constexpr Note betim[]{{33750, 1, 0}};
        static_assert(endingSilenceFrames(asfalto, 1'617'000, 4, true, 300) == 8615);
        static_assert(endingSilenceFrames(betim, 1'499'400, 4, true, 300) == 7101);
        static_assert(endingSilenceFrames(asfalto, 1'617'000 + 8820, 4, true, 300) == 0);
        static_assert(endingSilenceFrames(betim, 1'499'400 + 8820, 4, true, 300) == 0);
        invalid();
        std::cout << "Ending OK: 5 levels, 2 assist settings, 3 offsets and 3 PCM rates\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
