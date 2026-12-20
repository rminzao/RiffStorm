#include "base.h"
#include "../src/battle/groups.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Duel;
using battle::Side;
using rhythm::Judgement;
using rhythm::Keys;

// Keep the lead-in sustain, both cuts and all three regular defence
// notes. Use original timestamps, including Easy's earlier response.
Chart phrase(const Chart &score, int start, int level) {
    const int first = start + Duel::guardAt;
    const array expected{first - 500,  first,       first + 500, first + (level ? 2000 : 1500),
                         first + 2500, first + 3500};
    Chart notes;
    for (const auto &n : score)
        if (n.t >= expected.front() && n.t < start + Duel::previewAt)
            notes.push_back(n);
    check(notes.size() == expected.size(), "Acorde ou nota extra na frase");
    for (size_t i = 0; i < expected.size(); ++i) {
        const auto &n = notes[i];
        check(n.t == expected[i] && n.l == array{1, 0, 1, 2, 1, 0}[i] &&
                  n.technique == rhythm::Technique::Pick && n.d == (i ? 0 : 380),
              "Mudou o desenho de preparação, corte ou defesa");
    }
    return notes;
}

void exercise(const Chart &score, const Chart &notes, int level, int round, Arrangement version, bool assist,
              bool play) {
    const int start = Duel::introMs + round * Duel::roundMs;
    const Side attacker = round % 2 ? Side::Player : Side::Rival;
    const Side defender = round % 2 ? Side::Rival : Side::Player;
    Duel duel({level}, {level}, Duel::rounds(version));
    int previous = -1;
    for (const auto &note : score)
        if (note.t >= start && note.t < start + Duel::armAt && previous != note.t) {
            duel.judge(attacker, note.t, Judgement::Perfect);
            previous = note.t;
        }
    check(duel.advance(start + Duel::armAt) && duel.attack(attacker, battle::Power::Invert),
          "A carga real não armou a inversão");
    battle::Groups groups(duel, notes, notes);
    rhythm::Session game;
    game.reset(notes, level, 0, false, assist);
    game.observe(true);
    const int window = game.window();
    const int first = notes[1].t - window;
    const int release = notes[0].t + notes[0].d;
    game.step(notes[0].t, {false, true});
    if (play && first < release) {
        // The earliest L2 overlaps the tail of L1, but they are different
        // buttons. Do not force a release or move either attack.
        game.step(first, {true, true});
        game.step(release, {true});
    } else {
        game.step(release, {});
        if (play)
            game.step(first, {true});
    }
    game.step(notes[1].t, {});
    if (play)
        game.step(notes[2].t + window, {false, true});
    game.step(notes[2].t + window + 1, {});
    for (int i = 3; i < 6; ++i) {
        Keys keys{};
        keys[notes[i].l] = true;
        game.step(notes[i].t - window, keys);
        game.step(notes[i].t - window + 1, {});
    }
    check(!game.broken && !game.failed && game.mistakes == (play ? 0 : 2), "Colisão na sustentação");
    check(groups.consume(defender, game.events) == 6 && groups.advance(start + Duel::previewAt),
          "Perda de eventos em quadro longo");
    const auto &resolved = groups.resolved();
    check(resolved.size() == 6 && resolved[0].at == release && !resolved[1].accepted &&
              !resolved[2].accepted && resolved[2].at == notes[2].t + window + !play,
          "O corte já era usado pela defesa");
    const auto view = duel.view(defender);
    check(view.guardHits == 3 && view.defense == battle::Defense::Block,
          "A defesa comum perdeu algum dos três ataques");
}

void inspect(const Chart &score, int level, int round, Arrangement version) {
    const int start = Duel::introMs + round * Duel::roundMs;
    const auto notes = phrase(score, start, level);
    for (bool assist : {false, true}) {
        const int w = rhythm::hitWindow(level, assist);
        const int entry = notes[1].t - w;
        const int lastMiss = notes[2].t + w + 1;
        const int gap = notes[3].t - w - lastMiss;
        check(entry > start + Duel::armAt && entry < start + Duel::guardAt &&
                  notes[1].t + w + 1 < notes[2].t - w && lastMiss < notes[1].t + 1000 && gap > 0 &&
                  notes[5].t + w + 1 < start + Duel::previewAt,
              "Falta espaço antes do primeiro toque, da pausa ou da prévia");
        for (bool play : {false, true})
            exercise(score, notes, level, round, version, assist, play);
        if (assist)
            cout << level << " R" << round + 1 << " " << notes[1].t << "/" << notes[2].t << " reserve "
                 << entry - start - Duel::armAt << " ms, overlap " << max(0, notes[0].t + notes[0].d - entry)
                 << ", gap to guard " << gap << " ms\n";
    }
}
} // namespace

int main(int argc, char **argv) {
    try {
        const auto version =
            argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        Song song;
        song.dir = fs::current_path();
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto score = song.load(level, true);
            battle::checkRehearsalChart(score, level, version);
            for (int r = 0; r < Duel::rounds(version); ++r)
                inspect(score, level, r, version);
        }
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
