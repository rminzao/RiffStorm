#include "base.h"
#include "../src/battle/coda_session.h"
#include "../src/battle/match.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::CodaSession;
using battle::Duel;
using battle::Opponent;
using rhythm::Keys;
using Events = std::vector<rhythm::HitEvent>;
using Tape = std::vector<Opponent::Transition>;

Duel finished(int rounds = 4) {
    Duel duel({}, {}, rounds);
    check(duel.advance(duel.end()), "Fim do duelo");
    return duel;
}

Tape performance(const Chart &notes, bool drop) {
    Tape inputs;
    for (std::size_t i = 0; i < notes.size();) {
        const int t = notes[i].t;
        Keys keys{};
        int release = t + 65;
        do {
            const auto &n = notes[i++];
            keys[n.l] = true;
            release = std::max(release, t + n.d);
        } while (i < notes.size() && notes[i].t == t);
        inputs.push_back({t == 144000 ? 143970 : t, keys});
        inputs.push_back({drop && t == 151500 ? 151700 : release, {}});
    }
    return inputs;
}

Events originalReplay(const Chart &full, int level) {
    // Independent reference. Let Jo play from the count-in, extract the
    // actual coda judgements and convert their indices to the local slice.
    Opponent original(full, level, 2019);
    original.judge().practice = true;
    original.judge().observe(true);
    check(original.advance(152000), "Fita original interrompida");
    const int skip = int(battle::roundChart(full, Arrangement::Stage).size());
    Events result;
    for (auto event : original.music().events) {
        if (event.stamp < 144000)
            continue;
        if (event.note >= 0)
            event.note -= skip;
        result.push_back(event);
    }
    return result;
}

struct Run {
    battle::CodaResult result;
    Events human, rival;
    bool operator==(const Run &) const = default;
};

Run perform(const Chart &full, int level, int period, bool drop) {
    CodaSession host(full, level, true);
    const auto tape = performance(host.player().notes, drop);
    const auto first = tape.front();
    // A held note in bar 72 ends at 143880. Route the next press away
    // from that Session so it is not charged as a stray in the last round.
    rhythm::Session last;
    last.reset({{143500, 1, 380}}, level, 0, true, true);
    for (auto edge : Tape{{143500, {false, true}}, {143880, {}}, first}) {
        check(host.remember(edge.ms, edge.keys), "Entrada antecipada rejeitada");
        last.step(edge.ms, host.stageKeys());
    }
    last.step(144000, host.stageKeys());
    check(!last.broken && !last.mistakes && last.hits == 1 && !host.player().hits,
          "A última sustentação e a coda compartilharam uma entrada");
    check(!host.result() && !host.step(144000, first.keys), "Coda liberada sem empate");
    const auto duel = finished();
    check(host.start(duel, 71, 71) && host.time() == 144000 && !host.start(duel, 71, 71) &&
              !host.remember(143990, {}) && !host.step(143999, {}) && !host.result(),
          "Passagem entre as sessões");
    check(host.player().practice && host.opponent().practice &&
              host.player().hits == int(std::count(first.keys.begin(), first.keys.end(), true)) &&
              host.player().events.front().at == 143970,
          "Primeira entrada perdeu o tempo real");

    Keys held = first.keys;
    std::size_t cursor = 1;
    while (host.time() < 152000) {
        const int next = std::min(host.time() + period, host.time() < 151650 ? 151650 : 152000);
        while (cursor < tape.size() && tape[cursor].ms <= next) {
            const auto &edge = tape[cursor++];
            held = edge.keys;
            check(host.step(edge.ms, held), "Transição ignorada");
        }
        check(host.step(next, held) && host.time() == next, "Quadro fora do relógio");
        if (next < 152000)
            check(!host.result(), "Resultado antes do fim da observação");
        if (next == 151650) {
            host.pause();
            const auto a = host.player().events, b = host.opponent().events;
            check(!host.step(152000, {}) && host.time() == next && !host.result() &&
                      host.player().events == a && host.opponent().events == b &&
                      host.player().held == held && !host.player().broken,
                  "Pausa alterou a última sustentação");
            host.resume();
        }
    }
    check(host.result().has_value() && !host.step(152100, {true}) && !host.player().power &&
              !host.opponent().power && !host.player().failed && !host.opponent().failed,
          "A coda ganhou carga, falhou ou reabriu");
    const auto &out = *host.result();
    const int expected = int(std::count(first.keys.begin(), first.keys.end(), true)) * 30;
    check(out.player.absoluteMs == expected && out.player.mistakes == int(drop) &&
              host.player().broken == int(drop),
          "Perda do toque inicial ou da cauda");
    return {out, host.player().events, host.opponent().events};
}

void boundaries(const Chart &full, int level) {
    const auto duel = finished();
    CodaSession early(full, level, true);
    const auto first = performance(early.player().notes, false).front().keys;
    Duel pending;
    pending.advance(143999);
    check(!early.start(pending, 61, 61) && !early.result(), "Preparação antecipada");
    check(early.remember(143700, first) && early.remember(143970, first) && early.stageKeys() == first &&
              early.start(duel, 61, 61) && !early.player().hits,
          "Tecla mantida virou um toque");
    early.step(144000, first);
    check(!early.player().hits, "A fronteira repetiu uma tecla");
    early.step(144010, {});
    early.step(144020, first);
    check(early.player().hits == int(std::count(first.begin(), first.end(), true)),
          "Soltar e pressionar não gerou nova entrada");

    CodaSession used(full, level, true);
    used.remember(143700, {});
    used.remember(143970, first, first);
    check(used.stageKeys() == first && used.start(duel, 51, 51) && !used.player().hits,
          "Uma entrada da quarta rodada foi reaproveitada");

    CodaSession shortTap(full, level, true);
    shortTap.remember(143700, {});
    const int earliest = 144000 - shortTap.player().window();
    shortTap.remember(earliest, first);
    shortTap.remember(143990, {});
    check(shortTap.start(duel, 99, 99) && shortTap.player().held == Keys{} &&
              shortTap.player().assisted == int(std::count(first.begin(), first.end(), true)),
          "Toque assistido inteiramente anterior à coda foi perdido");

    for (int rounds : {2, 4}) {
        CodaSession refused(full, level);
        refused.remember(143970, first);
        check(!refused.start(finished(rounds), 80, rounds == 2 ? 80 : 79) && !refused.step(152000, {}) &&
                  !refused.result() && !refused.player().hits && !refused.opponent().hits,
              "Coda após ensaio ou vitória");
    }
}

void sharedKey(Chart full, int level) {
    // A legal edit puts a fourth-round note on the same lane as the coda.
    // It can still be hit late at 143970. Other chord fingers belong to the
    // coda, but this key has to be released before it can count again.
    const int last = 144000 - rhythm::hitWindow(level, true) - 10;
    const Note extra{last, 0, 0};
    full.insert(std::lower_bound(full.begin(), full.end(), extra), extra);
    CodaSession host(full, level, true);
    rhythm::Session prior;
    prior.reset({extra}, level, 0, true, true);
    const auto first = performance(host.player().notes, false).front().keys;
    const Keys taken{true};
    host.remember(143700, {});
    check(host.rememberStage(prior, 143970, first) && !prior.hits && !prior.mistakes,
          "A verificação alterou a sessão anterior");
    prior.step(143970, host.stageKeys());
    check(host.stageKeys() == taken && prior.hits == 1 && !prior.mistakes, "Tecla da quarta rodada perdida");
    check(host.start(finished(), 80, 80) &&
              host.player().hits + 1 == std::count(first.begin(), first.end(), true),
          "O mesmo dedo acertou a rodada e a coda");
    host.step(144050, {});
    host.step(144250, {});
    check(host.player().mistakes == 1, "Primeiro acorde parcial não expirou");
    host.step(152000, {});
    check(host.result() && !host.result()->player.complete && !host.result()->player.fingers,
          "Acorde parcial somou pontos na coda");
}

void matchHandoff(const Chart &full, int level) {
    // Identical input tapes with automatic reversal disabled tie at 144 s.
    // Hand the actual frozen HP to the new session. The early first chord
    // must not break this tie by causing a stray in the previous Session.
    CodaSession host(full, level);
    const auto rounds = battle::roundChart(full, Arrangement::Stage);
    rhythm::Session human;
    human.reset(rounds, level);
    battle::Match<rhythm::Session> match(human, 100, 2019, false, Arrangement::Stage);
    const Opponent copy(rounds, level, 2019);
    for (const auto &edge : copy.replay()) {
        host.rememberStage(human, edge.ms, edge.keys);
        match.step(edge.ms, host.stageKeys());
    }
    const auto first = performance(host.player().notes, false).front();
    host.rememberStage(human, first.ms, first.keys);
    match.step(first.ms, host.stageKeys());
    match.step(144000, host.stageKeys());
    check(match.result() == battle::Outcome::Tie && host.start(match.duel, human.hp, match.opponent().hp) &&
              host.player().hits > 0,
          "O empate real não abriu a coda");
    check(host.step(152000, {}) && host.result() && host.result()->player.complete == 1,
          "O primeiro toque da coda foi perdido");
}

void longMaps() {
    Song song;
    song.dir = fs::current_path();
    constexpr int totals[]{11, 13, 13, 15, 17};
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto notes = song.load(level, true);
        const auto reference = originalReplay(notes, level);
        boundaries(notes, level);
        sharedKey(notes, level);
        matchHandoff(notes, level);
        for (bool drop : {false, true}) {
            const auto fast = perform(notes, level, 5, drop);
            const auto slow = perform(notes, level, 311, drop);
            check(fast == slow && fast.rival == reference, "A cadência ou a fita de Jô mudou");
            check(fast.result.player.complete == totals[level] - int(drop) &&
                      fast.result.player.hp ==
                          20 + 2 * totals[level] - int(drop) * (2 + rules[level].penalty),
                  "Total de ataques incorreto");
        }
        std::cout << diffName[level] << " " << reference.size() << " eventos de Jô OK\n";
    }
}
} // namespace

int main(int argc, char **argv) {
    try {
        check(argc == 1 || (argc == 2 && std::string(argv[1]) == "--long"), "Opção inválida");
        bool refused = false;
        try {
            CodaSession incomplete({{144000, 0, 0}}, 0);
        } catch (const std::invalid_argument &) {
            refused = true;
        }
        check(refused, "O hospedeiro aceitou uma coda sem as quatro rodadas");
        if (argc == 2)
            longMaps();
        std::cout << "Coda session OK\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
