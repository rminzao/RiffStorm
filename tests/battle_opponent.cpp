#include "../src/battle/opponent.h"
#include "../src/battle/duel.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using rhythm::Chart;
using rhythm::Judgement;
using rhythm::Keys;
using rhythm::Session;

void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}

bool same(const Session &a, const Session &b) {
    return a.hits == b.hits && a.score == b.score && a.combo == b.combo && a.best == b.best && a.hp == b.hp &&
           a.power == b.power && a.broken == b.broken && a.mistakes == b.mistakes && a.perfect == b.perfect &&
           a.held == b.held && a.state == b.state;
}

void repeatability() {
    Chart chart;
    for (int i = 0; i < 240; ++i)
        chart.push_back({1000 + i * 500, i % 3, i % 8 == 0 ? 180 : 0});
    int previous = 0;
    for (int level = 0; level < rhythm::levels; ++level) {
        Opponent slow(chart, level, 2006), fast(chart, level, 2006), variation(chart, level, 2007);
        require(slow.replay() == fast.replay() && slow.replay() != variation.replay(), "Seed mismatch");
        require(!slow.advance(-1) && !slow.music().hits && !slow.music().score, "Pre-awarded hits");
        for (int ms = 0; ms < 122000; ms += 311)
            slow.advance(ms);
        for (int ms = 0; ms < 122000; ms += 5)
            fast.advance(ms);
        slow.advance(122000);
        fast.advance(122000);
        require(same(slow.music(), fast.music()), "Render cadence changed the replay");

        // Independently feed each recorded key transition to the public judge.
        Session manual;
        manual.reset(chart, level);
        int last = -1;
        Keys prior{};
        for (const auto &event : slow.replay()) {
            require(event.ms >= last && event.keys != prior, "Empty or out-of-order transition");
            for (int lane = rhythm::rules[level].lanes; lane < rhythm::laneCount; ++lane)
                require(!event.keys[lane], "Inactive fret played");
            manual.step(event.ms, event.keys);
            last = event.ms;
            prior = event.keys;
        }
        manual.step(122000, {});
        require(prior == Keys{} && same(manual, slow.music()), "Judge bypass or unreleased fret");
        require(slow.advance(122000) && !slow.advance(121999) && same(manual, slow.music()),
                "Repeated or reversed clock awarded another note");
        require(manual.hits > previous && manual.perfect < manual.hits && manual.mistakes > 0 &&
                    manual.hits + manual.mistakes == 240 && !manual.broken && !manual.failed,
                "Missing performance differences between levels");
        previous = manual.hits;
        std::cout << "Level " << level << " hits=" << manual.hits << " errors=" << manual.mistakes
                  << " perfect=" << manual.perfect << '\n';
    }
}

void chordsAndHolds() {
    Chart chart;
    for (int t = 1000; t < 41000; t += 2000) {
        chart.push_back({t, 0, 900});
        chart.push_back({t, 2, 0});
        chart.push_back({t + 400, 1, 0});
        chart.push_back({t + 900, 0, 0});
    }
    Opponent jo(chart, 2, 45);
    jo.advance(42000);
    const auto &music = jo.music();
    require(!music.broken && !music.failed && music.hits && music.mistakes, "Overlapping finger release");
    for (std::size_t i = 0; i < music.state.size(); i += 4)
        require(music.state[i] == music.state[i + 1], "Chord split by random draw");
    bool layered = false;
    for (const auto &event : jo.replay())
        layered |= event.keys[0] && event.keys[1];
    require(layered && music.held == Keys{}, "Missing held finger");
}

Chart roundNotes() {
    Chart chart;
    for (int start : {16000, 48000}) {
        for (int bar = 0; bar < 4; ++bar) {
            const int t = start + bar * 2000;
            const int base = bar == 3 ? 1 : bar;
            chart.push_back({t, base, 0});
            chart.push_back({t, base + 2, 0});
            chart.push_back({t + 250, base + 1, 0});
            chart.push_back({t + 500, base + 2, 0});
            chart.push_back({t + 1500, base + 1, 260});
        }
        chart.push_back({start + 12000, 2, 0});
        chart.push_back({start + 12500, 1, 0});
        chart.push_back({start + 13500, 0, 0});
    }
    return chart;
}

void rehearsal() {
    constexpr auto rival = Side::Rival, player = Side::Player;
    Duel duel({2}, {2}, 2);
    const auto chart = roundNotes();
    Opponent jo(chart, 2, 2006);
    const auto replay = jo.replay();
    for (std::size_t i = 0; i < chart.size();) {
        const int t = chart[i].t;
        const bool second = t >= 48000;
        const int local = t - (second ? 48000 : 16000);
        if (local == 12000) {
            const Side attacker = second ? player : rival;
            duel.advance(t - 4000);
            require(duel.attack(attacker, Power::Invert) && duel.view(rival).warning, "Missing attack");
        }

        // The hard map leaves at least 250 ms between groups. Read after the
        // hit window and chord grace, before the next press can occur.
        const int at = t + 180;
        jo.advance(at);
        duel.advance(at);
        const auto &m = jo.music();
        bool complete = true, perfect = true;
        while (i < chart.size() && chart[i].t == t) {
            require(m.state[i] != 0, "Unresolved group");
            complete &= m.state[i] == 1;
            perfect &= std::abs(m.attack[chart[i].l] - t) <= rhythm::rules[2].perfect;
            ++i;
        }
        const auto result = !complete ? Judgement::Passed : perfect ? Judgement::Perfect : Judgement::Good;
        if (local < 8000) {
            require(duel.judge(rival, t, result), "Rival charge rejected");
            if (second)
                require(duel.judge(player, t, Judgement::Good), "Fixture player charge");
        } else if (second) {
            require(duel.judge(rival, t, result), "Rival guard rejected");
        } else {
            require(duel.judge(player, t, Judgement::Good), "Fixture player guard");
        }
        if (local == 13500) {
            duel.advance(t + 500);
            require(duel.view(rival).defense == Defense::Block, "Expected shield after the phrase");
        }
    }
    jo.advance(80000);
    duel.advance(80000);
    require(duel.view(rival).phase == Phase::Finished && jo.music().hits && jo.music().mistakes,
            "Missing real performance in synthetic duel");
    require(jo.replay() == replay, "A player action changed the rival's input tape");
}

void validation() {
    Opponent silence({}, 0, 0);
    require(silence.replay().empty() && silence.advance(1000) && !silence.music().hits, "Empty tape");
    auto invalid = [](const Chart &chart, int level) {
        try {
            (void)Opponent(chart, level, 0);
        } catch (const std::invalid_argument &) {
            return true;
        }
        return false;
    };
    require(invalid({{0, 3, 0}}, 0) && invalid({{0, 0, 0}, {0, 0, 1}}, 1) &&
                invalid({{0, 1, 300}, {250, 1, 0}}, 1) && invalid({}, -1) && invalid({}, 5),
            "Bad chart or level accepted");
}
} // namespace

int main() {
    try {
        repeatability();
        chordsAndHolds();
        rehearsal();
        validation();
        std::cout << "Battle opponent OK: seeded inputs, levels, real judgement and two battle turns\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
