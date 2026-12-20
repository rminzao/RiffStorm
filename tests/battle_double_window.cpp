#include "base.h"
#include "../src/battle/rehearsal_chart.h"
#include <array>
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Duel;
constexpr array beats{0, 500, 1500, 2000, 3500};

// battle_pair_window checks one chart's spacing. Here compare all five
// fingerings of the same recording. Different colours in different levels
// are alternatives, never evidence of simultaneous notes on one level.
void audit(const array<Chart, rhythm::levels> &levels, int round) {
    const int start = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    array<int, beats.size()> coverage{}, pairs{};
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto &track = levels[level];
        const auto begin = lower_bound(track.begin(), track.end(), Note{start, 0, 0});
        const auto end = lower_bound(begin, track.end(), Note{start + 4000, 0, 0});
        for (size_t i = 0; i < beats.size(); ++i) {
            const int count =
                int(count_if(begin, end, [&](const auto &note) { return note.t == start + beats[i]; }));
            coverage[i] += count > 0;
            pairs[i] += count == 2;
        }

        // The accessible two downbeats are already playable as written.
        // Hit both at the last assisted millisecond, then the other two
        // on time, with only one held button and no extra chart rows.
        rhythm::Session judge;
        judge.reset(Chart(begin, end), level, 0, false, true);
        int marked = 0;
        for (const auto &note : judge.notes) {
            check(note.l >= 0 && note.l < rules[level].lanes && note.d == 0 &&
                      note.technique == rhythm::Technique::Pick,
                  "A chamada exige outro gesto");
            const bool accent = (note.t - start) % 2000 == 0;
            const int stamp = note.t + (accent ? judge.window() : 0);
            rhythm::Keys key{};
            key[note.l] = true;
            judge.step(stamp, key);
            judge.step(stamp + 40, {});
            marked += accent;
        }
        check(marked == 2 && judge.hits == 4 && judge.assisted == 2 && !judge.broken && !judge.mistakes,
              "Dois acentos simples não cabem sem alterar o arranjo");
    }
    check(coverage == array{5, 4, 1, 5, 5}, "Mudou a união das palhetadas entre níveis");
    check(pairs == array<int, beats.size()>{}, "Acorde novo requer revisão musical e de botões");
    cout << "R" << round + 1 << " picks (ms/levels/pairs)";
    for (size_t i = 0; i < beats.size(); ++i)
        cout << " " << start + beats[i] << "/" << coverage[i] << "/" << pairs[i];
    cout << '\n';
}
} // namespace

int main(int argc, char **argv) {
    try {
        const auto version =
            argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        Song song;
        song.dir = fs::current_path();
        array<Chart, rhythm::levels> charts;
        for (int i = 0; i < rhythm::levels; ++i) {
            charts[i] = song.load(i, true);
            battle::checkRehearsalChart(charts[i], i, version);
        }
        for (int round = 0; round < Duel::rounds(version); ++round)
            audit(charts, round);
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
