#include "base.h"
#include "../src/battle/groups.h"
#include "../src/battle/rehearsal_chart.h"
#include <array>
#include <bit>
#include <iostream>

namespace {
using namespace battle;
using rhythm::Keys;
using rhythm::Session;
using J = rhythm::Judgement;

// Test the price against the real charge phrase. From an empty balance
// skip every third attack, skip every fourth, or play the full phrase.
int charge(const Chart &notes, int level, int base, int rounds, Side owner, int skip) {
    const auto begin = lower_bound(notes.begin(), notes.end(), Note{base, 0, 0});
    const auto end = lower_bound(begin, notes.end(), Note{base + Duel::armAt, 0, 0});
    Session game;
    game.reset(Chart(begin, end), level);
    game.observe(true);
    Duel duel({level}, {level}, rounds);
    Groups groups(duel, game.notes, game.notes);
    int total = 0;
    for (size_t i = 0; i < game.notes.size();) {
        const int stamp = game.notes[i].t;
        Keys keys{};
        int release = stamp + 40;
        do {
            const auto &n = game.notes[i++];
            keys[n.l] = true;
            release = max(release, n.t + n.d);
        } while (i < game.notes.size() && game.notes[i].t == stamp);
        ++total;
        if (!skip || total % skip) {
            game.step(stamp, keys);
            game.step(release, {});
        }
    }
    const int at = base + Duel::armAt;
    game.step(at, {});
    groups.consume(owner, game.events);
    check(groups.advance(at) && int(groups.resolved().size()) == total &&
              duel.view(owner).charges == (skip == 3   ? 0
                                           : skip == 4 ? 1
                                                       : 2) &&
              duel.view(owner).attacker == owner,
          "Quota ou titularidade da carga");
    return total;
}

// The current judge is the control. A future recovery observes completed
// groups once. It must not inject taps, alter score or revive a lost duel.
void play(const Chart &reply, int level, int rounds, Side owner, unsigned mask, int delay, int seal) {
    Session game;
    game.reset(reply, level, 0, false, true);
    game.observe(true);
    Duel duel({level}, {level}, rounds);
    Groups groups(duel, game.notes, game.notes);
    for (size_t i = 0; i < reply.size(); ++i) {
        if (!(mask & (1u << i)))
            continue;
        const auto &n = reply[i];
        Keys keys{};
        keys[n.l] = true;
        game.step(n.t + delay, keys);
        game.step(n.t + delay + 40, {});
    }
    game.step(seal - 1, {});
    groups.consume(owner, game.events);
    check(groups.advance(seal - 1) && groups.resolved().size() == 4, "Resposta ainda pendente");
    int complete = 0;
    for (int i = 0; i < 4; ++i) {
        const auto &group = groups.resolved()[i];
        const bool hit = mask & (1u << i);
        const J expected = !hit ? J::Passed : delay ? J::Assisted : J::Perfect;
        const int at = reply[i].t + (hit ? max(0, delay) : game.window() + 1);
        check(group.side == owner && group.stamp == reply[i].t && group.at == at &&
                  group.result == expected && !group.accepted,
              "O grupo entrou em outra habilidade");
        complete += group.result != J::Passed;
    }
    const int missed = 4 - complete;
    check(complete == popcount(mask) && game.hits == complete && game.mistakes == missed &&
              game.hp == 55 + 2 * complete - rules[level].penalty * missed &&
              game.score == complete * (delay ? 40 : 100) && game.power == 3 * complete,
          "A observação alterou o desempenho normal");
    check(groups.advance(seal) && groups.resolved().empty() && !duel.view(owner).bonus &&
              !duel.view(owner).replyHits && !duel.view(owner).charges,
          "Bônus ou carga sem poder");
}

void inspect(const array<Chart, rhythm::levels> &charts, int level, int round, Arrangement arrangement) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const auto owner = round % 2 ? Side::Player : Side::Rival;
    const int start = base + Duel::impactEnd, seal = base + Duel::replyEnd;
    const auto &notes = charts[level];
    const auto begin = lower_bound(notes.begin(), notes.end(), Note{start, 0, 0});
    const auto end = lower_bound(begin, notes.end(), Note{seal, 0, 0});
    const auto w = rhythm::hitWindow(level, true);
    check(begin != notes.begin() && end != notes.end() && end - begin == 4 && end->t == seal &&
              begin[-1].t + w + 1 < start - w,
          "Entrada da resposta incompatível");
    const Chart reply(begin, end);
    const array expected{start, start + (level ? 500 : 1500), start + 2000, start + 3500};
    const int rounds = Duel::rounds(arrangement);
    int gap = seal - start;
    for (size_t i = 0; i < 4; ++i) {
        const auto &n = reply[i];
        check(n.t == expected[i] && !n.d && n.technique == rhythm::Technique::Pick && n.l >= 0 &&
                  n.l < rules[level].lanes,
              "Palhetada inválida na resposta");
        gap = min(gap, begin[i + 1].t - w - (n.t + w + 1));
    }
    // Beat 2 and beat 4 of bar 12 represent the same repeated pitch.
    // The alternate stamp is in another level. Do not add a fifth attack.
    const int alternate = start + (level ? 1500 : 500);
    const auto &other = charts[level ? 0 : 1];
    auto it = lower_bound(other.begin(), other.end(), Note{alternate, 0, 0});
    check(it != other.end() && it->t == alternate && !it->d && it->technique == rhythm::Technique::Pick &&
              alternate - w > reply.front().t + w + 1 && alternate + w + 1 < reply[2].t - w && gap > 0,
          "A outra palhetada do compasso 12 não cabe");
    for (unsigned mask = 0; mask < 16; ++mask)
        for (int delay : {-w, 0, w})
            play(reply, level, rounds, owner, mask, delay, seal);
    const int total = charge(notes, level, base, rounds, owner, 0);
    check(total == charge(notes, level, base, rounds, owner, 3) &&
              total == charge(notes, level, base, rounds, owner, 4),
          "A contagem da carga depende das falhas");
    cout << diffName[level] << " R" << round + 1 << " quota " << 3 * total / 4 << "/" << total << " picks";
    for (const auto &n : reply)
        cout << " " << n.t << "." << n.l;
    cout << " spare " << alternate << " margin " << seal - (reply.back().t + w + 1) << " gap " << gap << "\n";
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto arrangement =
            argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        array<Chart, rhythm::levels> charts;
        for (int i = 0; i < rhythm::levels; ++i) {
            charts[i] = song.load(i, true);
            battle::checkRehearsalChart(charts[i], i, arrangement);
        }
        for (int round = 0; round < Duel::rounds(arrangement); ++round)
            for (int level = 0; level < rhythm::levels; ++level)
                inspect(charts, level, round, arrangement);
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
