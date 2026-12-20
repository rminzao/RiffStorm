#include "base.h"
#include "../src/battle/rehearsal_chart.h"
#include <array>
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Duel;

struct Attack {
    int stamp, fingers, settled;
    bool picked;
};

// A final missed head can be reported one millisecond after the window.
// The second finger of a multi-button attack can extend that deadline.
std::vector<Attack> groups(const Chart &notes, int level) {
    const int window = rhythm::hitWindow(level, true);
    std::vector<Attack> out;
    for (auto it = notes.begin(); it != notes.end();) {
        const int t = it->t;
        int tail = t, fingers = 0;
        bool picked = true;
        while (it != notes.end() && it->t == t) {
            tail = std::max(tail, t + it->d);
            picked &= it->technique == rhythm::Technique::Pick && !it->d;
            ++fingers;
            ++it;
        }
        const int deadline = t + window + (fingers > 1 ? rhythm::chordGraceMs : 0) + 1;
        out.push_back({t, fingers, std::max(tail, deadline), picked});
    }
    return out;
}

void inspect(const std::vector<Attack> &score, int level, int round) {
    const int t = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    const int window = rhythm::hitWindow(level, true);
    const std::array expected{t, t + (level ? 500 : 1500), t + 2000, t + 3500};
    auto it =
        std::lower_bound(score.begin(), score.end(), t, [](const Attack &a, int ms) { return a.stamp < ms; });
    check(it != score.begin() && score.end() - it >= 5 && it[4].stamp == t + 4000,
          "Fronteiras da chamada não encontradas");
    int pairs = 0, singles = 0, margin = 4000;
    const int entry = t - window - it[-1].settled;
    check(entry > 0, "Abertura sobrepõe o fim da frase anterior");
    for (int i = 0; i < 4; ++i) {
        const auto &a = it[i];
        const int beat = (a.stamp - t) % 2000;
        check(a.stamp == expected[i] && a.picked && (beat < 1000 || beat >= 1500),
              "Ataque ausente, ligado, sustentado ou dentro da pausa");
        singles += a.fingers == 1;
        pairs += a.fingers == 2;
        // Neither pick needs a press or a held button on beat three.
        // The optional early tolerance of beat four may open during the rest.
        if (beat < 1000)
            check(a.settled < a.stamp - beat + 1000, "Ataque anterior chega ao três");
        margin = std::min(margin, it[i + 1].stamp - window - a.settled);
    }
    check(margin > 0, "Janela sobreposta à palhetada seguinte ou à resposta");
    // This is an audit of the committed arrangement. A new two-colour
    // shape requires another review, never an automatically invented fret.
    check(!pairs && singles == 4, "A chamada mudou de forma, revisar as duplas");
    std::cout << diffName[level] << " R" << round + 1 << " double " << pairs << ", singles " << expected[0]
              << "/" << expected[1] << " " << expected[2] << "/" << expected[3] << ", entry " << entry
              << " ms, min gap " << margin << " ms\n";
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto chart = song.load(level, true);
            battle::checkRehearsalChart(chart, level, version);
            const auto score = groups(chart, level);
            for (int round = 0; round < Duel::rounds(version); ++round)
                inspect(score, level, round);
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
