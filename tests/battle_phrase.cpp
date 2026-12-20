#include "../src/battle/duel.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using rhythm::Chart;
using rhythm::Judgement;
using rhythm::Keys;
using rhythm::Session;
constexpr auto player = Side::Player, rival = Side::Rival;

void require(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}

// First four bars, attack break, cut and three marked guard notes of Betim.
// The hard chart has 20 notes but only 16 charge opportunities.
Chart phrase(int level, int start) {
    Chart chart;
    for (int bar = 0; bar < 4; ++bar) {
        const int t = start + bar * 2000;
        const int base = level == 0 ? 0 : (bar == 3 ? 1 : bar);
        chart.push_back({t, base, 0});
        if (level == 2) {
            chart.push_back({t, base + 2, 0});
            chart.push_back({t + 250, base + 1, 0});
        }
        chart.push_back({t + 500, base + 2, 0});
        chart.push_back({t + 1500, base + 1, 260});
    }
    chart.push_back({start + 8000, 0, 640});
    chart.push_back({start + 9500, 1, 380});
    chart.push_back({start + 10000, 0, 0});
    chart.push_back({start + 10500, 1, 0});
    chart.push_back({start + (level == 0 ? 11500 : 12000), 2, 0});
    chart.push_back({start + 12500, 1, 0});
    chart.push_back({start + 13500, 0, 0});
    return chart;
}

// All judgements come from Session. A pending chord has no final group result.
Judgement playGroup(Session &music, Duel &duel, Side side, int first, int past, int late,
                    bool missLast = false) {
    auto note = music.notes[first];
    Keys keys{};
    Judgement result = Judgement::Idle;
    for (int index = first; index < past - int(missLast); ++index) {
        const int at = index == past - 1 ? note.t + late : note.t;
        keys[music.notes[index].l] = true;
        result = music.step(at, keys).last;
        require(music.state[index] == 1, "Music engine rejected a scheduled press");
        if (index != past - 1) {
            require(music.state[past - 1] == 0, "Second finger counted before landing");
            require(!duel.judge(side, note.t, Judgement::Idle), "Charged before completing a chord");
        }
    }
    if (missLast) {
        result = music.step(note.t + 200, {}).last;
        require(result == Judgement::Passed && music.state[past - 1] == 2, "Missing finger not judged");
    } else {
        music.step(note.t + (note.d ? note.d : late + 10), {});
    }
    return result;
}

void round(Duel &duel, int level, int start, Side attacker, bool reflect) {
    auto notes = phrase(level, start);
    Session one, two;
    one.reset(notes, level);
    two.reset(notes, level);
    for (int first = 0; first < int(notes.size());) {
        const int t = notes[first].t;
        int past = first + 1;
        while (past < int(notes.size()) && notes[past].t == t)
            ++past;
        if (t == start + 8000) {
            duel.advance(t);
            require(duel.view(player).charges == 2 && duel.view(rival).charges == 2, "Wrong phrase charge");
            require(duel.attack(attacker, Power::Invert), "Attacker could not spend a charge");
            require(duel.view(player).warning && duel.view(rival).startsAt == start + 18000,
                    "Missing warning");
        }
        const int delay = t == start + 13500 ? 0 : 60;
        const auto p = playGroup(one, duel, player, first, past, delay);
        const auto r = playGroup(two, duel, rival, first, past, delay);
        duel.advance(t + delay);
        const bool charge = t < start + 8000, guard = t >= start + 11500;
        require(duel.judge(player, t, p) == (charge || (guard && attacker == rival)), "Player event routing");
        require(duel.judge(rival, t, r) == (charge || (guard && attacker == player)), "Rival event routing");
        require(!duel.judge(player, t, p) && !duel.judge(rival, t, r), "Replayed group");
        first = past;
    }
    require(one.pct() == 100 && two.pct() == 100 && one.score == two.score && !one.mistakes && !two.mistakes,
            "Battle changed the music results");
    duel.advance(start + 14000);
    const Side defender = attacker == player ? rival : player;
    const auto guard = duel.view(defender);
    require(guard.guardHits == 3 && guard.defense == (reflect ? Defense::Reverse : Defense::Block),
            "Failed to resolve real guard notes");
    require(guard.charges == (reflect ? 1 : 2) && duel.view(attacker).charges == 1,
            "Incorrect attack or defense cost");
    duel.advance(start + 18000);
    require(duel.mapping(attacker, duel.time()).inverted == reflect &&
                !duel.mapping(defender, duel.time()).inverted,
            "Attack reached the wrong player");
    duel.advance(start + 22000);
    require(!duel.view(attacker).active && !duel.mapping(attacker, duel.time()).inverted, "Attack stuck");
}

void incompleteChords(bool missExtra) {
    Duel duel({2}, {2});
    auto notes = phrase(2, 16000);
    Session music;
    music.reset(notes, 2);
    for (int first = 0; notes[first].t < 24000;) {
        const int t = notes[first].t;
        const bool chord = notes[first + 1].t == t;
        const int past = first + (chord ? 2 : 1);
        const bool miss = chord || (missExtra && t == 16250);
        auto grade = playGroup(music, duel, rival, first, past, 60, miss);
        duel.advance(t + (miss ? 200 : 60));
        require(duel.judge(rival, t, grade), "Missing final group result");
        first = past;
    }
    duel.advance(24000);
    // Missing a finger at the start of each bar leaves four runs of three.
    // One more missed tap drops the phrase below 75% without reducing hits to zero.
    require(music.hits == (missExtra ? 15 : 16) && music.mistakes == (missExtra ? 5 : 4),
            "Wrong partial-chord credit");
    require(duel.view(rival).charges == (missExtra ? 0 : 1) && duel.attack(rival, Power::Riff) == !missExtra,
            "Individual fingers counted as complete attack groups");
}
} // namespace

int main() {
    try {
        for (int level : {0, 2}) {
            Duel duel({level, 0, true}, {level, 100, false}, 2);
            round(duel, level, 16000, rival, true);
            round(duel, level, 48000, player, false);
            duel.advance(80000);
            require(duel.view(player).phase == Phase::Finished, "Demo did not end");
        }
        incompleteChords(false);
        incompleteChords(true);
        std::cout << "Battle phrase OK: real rhythm groups, partial chords, warning, return and block\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
