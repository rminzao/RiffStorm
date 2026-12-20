#include "base.h"
#include "../src/battle/match.h"
#include <iostream>
#include <tuple>

namespace {
using namespace battle;
using enum Side;
using rhythm::Session;
using Game = Match<Session>;

struct Coverage {
    int frames = 0, guards = 0, riffs = 0, inverted = 0;
} seen;

auto performance(const Session &s) {
    return std::tie(s.score, s.hp, s.combo, s.best, s.hits, s.perfect, s.assisted, s.mistakes, s.failed,
                    s.power, s.boost, s.broken, s.held, s.state, s.events);
}

// Play the same physical tape twice in lockstep. Only the second Match sees
// HUD queries. Draw neither, one, or both, including a redraw during pause.
void replay(const Chart &chart, int level, Arrangement version, bool skipGuard) {
    Session a, b;
    a.reset(chart, level, 0, false, skipGuard);
    b.reset(chart, level, 0, false, skipGuard);
    Game silent(a, 100, 2019, true, version, true, true, true, true);
    Game drawn(b, 100, 2019, true, version, true, true, true, true);
    const Opponent musician(chart, level, 2006);
    const auto &tape = musician.replay();
    auto edge = tape.begin();

    auto compare = [&](const Game &view, bool paused = false) {
        const int mode = paused ? 3 : ++seen.frames % 4;
        if (mode & 1) {
            const auto guard = view.guardMarks();
            check(!view.guardLost() || (!guard && !paused && view.duel.view(Player).target == Player),
                  "Anunciou derrota de Jô ou pediu defesa impossível");
            check(!paused || !guard, "Escudo na pausa");
            seen.guards += guard.has_value();
        }
        if (mode & 2) {
            const auto riff = view.riffCall();
            check(!paused || !riff, "Resposta na pausa");
            seen.riffs += riff.has_value();
        }
        const int t = silent.duel.time();
        seen.inverted += silent.duel.mapping(Player, t).inverted;
        check(view.duel.time() == t && silent.selected == view.selected && silent.result() == view.result() &&
                  silent.cutAvailable() == view.cutAvailable() && silent.lastSteal() == view.lastSteal(),
              "Consulta alterou relógio, poder ou resultado");
        for (const auto side : {Player, Rival})
            check(silent.duel.view(side) == view.duel.view(side) &&
                      silent.attacks(side) == view.attacks(side) &&
                      silent.perfectAttacks(side) == view.perfectAttacks(side),
                  "Consulta alterou ataques, alvo ou saldo");
        check(performance(a) == performance(b) &&
                  performance(silent.opponent()) == performance(view.opponent()),
              "Consulta alterou uma execução");
        for (int lane = 0; lane < a.lanes; ++lane)
            check(a.receptorButton(lane, t) == b.receptorButton(lane, t), "Botão físico divergente");
    };
    rhythm::Keys keys{};
    auto advance = [&](int t) {
        silent.step(t, keys);
        drawn.step(t, keys);
        compare(drawn);
    };
    // Let both hostile powers through on one run. Dropping complete groups
    // keeps the observed decision independent of any preview output.
    const int limit = 28500 + a.window(); // Last chance for two hits after missing slot one.
    for (int stamp : {26100, limit, limit + 1, limit + 1001, 29999, 30000, 33800, 34000,  38000,  56000,
                      58000, 66000, 70000,     80000,        90100, 94000, 98000, 102000, 106000, 144000}) {
        if (stamp > silent.duel.end())
            break;
        if (stamp == 56000)
            for (auto *match : {&silent, &drawn}) {
                match->enqueue(stamp, Command::Next); // Shake -> Riff
                match->enqueue(stamp, Command::Arm);
            }
        while (edge != tape.end() && edge->ms <= stamp) {
            const int ms = edge->ms;
            const bool guarding = (ms >= 27000 && ms < 30000) || (ms >= 91000 && ms < 94000);
            keys = skipGuard && guarding ? rhythm::Keys{} : edge->keys;
            advance(ms);
            ++edge;
        }
        advance(stamp);
        if (skipGuard && stamp >= limit && stamp <= 30000) {
            check(drawn.guardLost() == (stamp > limit && stamp < 30000) &&
                      drawn.guardMarks().has_value() == (stamp == limit),
                  "Escudo ainda sugerido ou encerrado antes da última chance");
            compare(drawn);
        }
        if (stamp == 26100 || stamp == 66000 || stamp == 98000) {
            silent.pause();
            drawn.pause();
            compare(drawn, true);
            silent.resume(keys);
            drawn.resume(keys);
            compare(drawn);
        }
    }
    check(silent.result() != Outcome::Playing, "Partida incompleta");
}
} // namespace

int main(int argc, char **argv) {
    try {
        const auto version =
            argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        Song song;
        song.dir = fs::current_path();
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto chart = roundChart(song.load(level, true), version);
            for (bool skipGuard : {false, true})
                replay(chart, level, version, skipGuard);
        }
        check(seen.guards && seen.riffs && seen.inverted, "Prévia ou inversão não exercitada");
        cout << "Match observer OK: " << seen.frames << " snapshots, " << seen.guards << " guards, "
             << seen.riffs << " riffs, " << seen.inverted << " inverted\n";
    } catch (const exception &error) {
        cerr << error.what() << '\n';
        return 1;
    }
}
