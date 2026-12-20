#include "base.h"
#include "../src/battle/coda.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>
#include <iterator>

namespace {
using battle::Arrangement;
using battle::CodaDecision;
using battle::compareCoda;
using battle::Duel;
using battle::needsCoda;
using Events = std::vector<rhythm::HitEvent>;
using Grade = rhythm::Judgement;
constexpr int finish = 152000;

Duel played(int rounds = 4) {
    Duel duel({}, {}, rounds);
    check(duel.advance(duel.end()), "Relógio do duelo");
    return duel;
}

template <class Callback> void refused(Callback evaluate) {
    try {
        evaluate();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Observação incorreta aceita");
}

void eligibility() {
    Duel pending;
    pending.advance(143999);
    const auto stage = played();
    check(!needsCoda(played(2), 67, 67) && !needsCoda(pending, 67, 67) && !needsCoda(stage, 67, 66) &&
              needsCoda(stage, 67, 67),
          "Coda sem empate no palco");
    pending.fail(battle::Side::Player);
    check(!needsCoda(pending, 0, 0), "Coda após nocaute");
    check(compareCoda(stage, 67, 66, {}, 2, {}, {}, 144000).decision == CodaDecision::NotPlayed &&
              compareCoda(played(2), 67, 67, {}, 2, {}, {}, finish).decision == CodaDecision::NotPlayed,
          "O ensaio curto ou a vitória ativou a coda");
    const Chart tail{{151500, 0, 300}};
    const Events hit{{151500, 151490, Grade::Perfect, 0}};
    for (int early : {151500, 151799, 151999})
        refused([&] { compareCoda(stage, 50, 50, tail, 2, hit, hit, early); });
    refused([&] { compareCoda(stage, 50, 50, {{143500, 0, 0}}, 2, {}, {}, finish); });
    refused([&] { compareCoda(stage, 50, 50, tail, 2, {{151500, 151500, Grade::Perfect, 1}}, {}, finish); });
    refused([&] { compareCoda(stage, 50, 50, tail, 2, {{151400, 151500, Grade::Perfect, 0}}, {}, finish); });
}

void chordAndTiming() {
    const auto duel = played();
    const Chart notes{{144000, 0, 0}, {144000, 2, 0}, {146000, 1, 0}, {151500, 0, 300}};
    auto compare = [&](const Events &a, const Events &b) {
        return compareCoda(duel, 80, 80, notes, 2, a, b, finish);
    };
    const Events all{{144000, 143880, Grade::Assisted, 0},
                     {144000, 144035, Grade::Perfect, 1},
                     {146000, 146070, Grade::Good, 2},
                     {151500, 151500, Grade::Perfect, 3}};
    const auto clean = compare(all, all);
    check(clean.decision == CodaDecision::ExactTie && clean.player.complete == 3 &&
              clean.player.fingers == 4 && clean.player.absoluteMs == 225 &&
              clean.player.afterBar == std::array{31, 31, 28, 26} && !clean.player.mistakes,
          "Pontos por dedo ou perda da antecipação");
    auto twice = all;
    twice.insert(twice.end(), all.begin(), all.end());
    std::reverse(twice.begin(), twice.end());
    check(compare(twice, all) == clean, "Repetir eventos alterou os pontos");

    auto broken = all;
    broken.push_back({151500, 151700, Grade::Dropped, 3});
    const auto dropped = compare(broken, all);
    check(dropped.decision == CodaDecision::Rival && dropped.player.hp == 19 &&
              dropped.player.complete == 2 && dropped.player.mistakes == 1,
          "A última sustentação interrompida valeu pontos");
    auto partial = all;
    partial.erase(partial.begin() + 1);
    partial.push_back({144000, 144151, Grade::Passed, 0});
    auto wrong = all;
    wrong.push_back({144000, 144035, Grade::Wrong, 0});
    wrong.push_back({144000, 144035, Grade::Wrong, 0});
    const auto missed = compare(partial, wrong);
    check(missed.decision == CodaDecision::ExactTie && missed.player.complete == 2 &&
              missed.player.fingers == 2 && missed.player.absoluteMs == 70 && missed.player.mistakes == 1 &&
              missed.player == missed.rival,
          "O acorde parcial ganhou pontos ou um erro foi duplicado");
    auto stray = all;
    stray.push_back({147200, 147200, Grade::Wrong, -1});
    stray.push_back(stray.back());
    const auto extra = compare(stray, all);
    check(extra.player.hp == clean.player.hp - 5 && extra.player.complete == 3 &&
              extra.player.mistakes == 1 && extra.decision == CodaDecision::Rival,
          "Botão avulso alterou um ataque ou foi cobrado em dobro");

    // One complete chord versus one complete single note. The HP and whole
    // attacks tie. Neither integer division nor raw sums can order 39/2, 40/2
    // and 41/2 correctly against 20/1.
    Events chord{{144000, 143980, Grade::Perfect, 0}, {144000, 144019, Grade::Perfect, 1}};
    const Events single{{146000, 146020, Grade::Perfect, 2}};
    for (auto expected : {CodaDecision::Player, CodaDecision::ExactTie, CodaDecision::Rival}) {
        const auto result = compare(chord, single);
        check(result.player.hp == result.rival.hp && result.player.complete == 1 &&
                  result.rival.complete == 1 && result.decision == expected,
              "Erro médio truncado");
        ++chord[1].at;
    }
    const auto silence = compare({}, {});
    check(silence.decision == CodaDecision::ExactTie && !silence.player.fingers && !silence.player.complete &&
              silence.player.mistakes == 3,
          "Empate sem acertos");
}

void realChordAndRelease() {
    const Chart notes{{144000, 0, 0}, {144000, 2, 0}, {151500, 1, 300}};
    const auto play = [&](bool secondFinger, int release) {
        rhythm::Session session;
        session.reset(notes, 2, 0, true, true);
        session.observe(true);
        session.step(144135, {true});
        if (secondFinger)
            session.step(144200, {true, false, true});
        session.step(144205, {});
        session.step(151500, {false, true});
        session.step(release, {});
        session.step(finish, {});
        return session.events;
    };
    const auto held = play(true, 151725);
    const auto dropped = play(true, 151724);
    const auto partial = play(false, 151725);
    check(held.size() == 3 && held[1].result == Grade::Assisted && partial.size() == 3 &&
              partial[1].result == Grade::Passed && partial[1].at == 144206 && dropped.size() == 4 &&
              dropped.back().result == Grade::Dropped,
          "Prazos da observação de dedos ou cauda");
    const auto duel = played();
    const auto last = compareCoda(duel, 55, 55, notes, 2, held, dropped, finish);
    check(last.player.absoluteMs == 335 && last.player.fingers == 3 && last.player.complete == 2 &&
              last.rival.mistakes == 1 && last.decision == CodaDecision::Player,
          "Tolerância de soltura alterou a média de entrada");
    const auto early = compareCoda(duel, 55, 55, notes, 2, partial, held, finish);
    check(early.player.fingers == 1 && !early.player.absoluteMs && early.player.mistakes == 1 &&
              early.decision == CodaDecision::Rival,
          "O acorde parcial alterou a precisão");
}

Events observe(const Chart &notes, int level, bool drop) {
    rhythm::Session session;
    session.reset(notes, level, 0, true, true);
    session.observe(true);
    for (std::size_t i = 0; i < notes.size();) {
        const int t = notes[i].t;
        rhythm::Keys keys{};
        int release = t + 60;
        do {
            const auto &n = notes[i++];
            keys[n.l] = true;
            release = std::max(release, t + n.d);
        } while (i < notes.size() && notes[i].t == t);
        const int offset = t == 144000 ? -30 : t == 151500 ? 40 : 0;
        session.step(t + offset, keys);
        session.step(drop && t == 151500 ? 151700 : release, {});
    }
    session.step(finish, {});
    check(session.hits == int(notes.size()) && session.broken == int(drop), "Fita real da coda");
    return session.events;
}

void longMaps() {
    Song song;
    song.dir = fs::current_path();
    const auto duel = played();
    constexpr int totals[] = {11, 13, 13, 15, 17};
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto notes = song.load(level, true);
        battle::checkRehearsalChart(notes, level, Arrangement::Stage);
        const auto first = std::lower_bound(notes.begin(), notes.end(), Note{144000, 0, 0});
        const Chart coda(first, notes.end());
        const auto a = observe(coda, level, false);
        const auto b = observe(coda, level, true);
        const auto result = compareCoda(duel, 55, 55, coda, level, a, b, finish);
        const auto fingers = std::count_if(coda.begin(), coda.end(), [](auto &n) { return n.t == 144000; });
        check(result.decision == CodaDecision::Player && result.player.hp == 20 + 2 * totals[level] &&
                  result.player.complete == totals[level] && result.player.fingers == int(coda.size()) &&
                  result.player.absoluteMs == 30 * fingers + 40 && !result.player.mistakes &&
                  result.rival.complete == totals[level] - 1 && result.rival.mistakes == 1 &&
                  result.rival.hp == result.player.hp - 2 - rules[level].penalty,
              "Desempate com entradas reais");
        const auto exact = compareCoda(duel, 55, 55, coda, level, a, a, finish);
        check(exact.decision == CodaDecision::ExactTie && exact.player == exact.rival,
              "A fita idêntica não empatou");
        Events head;
        std::copy_if(a.begin(), a.end(), std::back_inserter(head), [](auto &e) { return e.stamp == 144000; });
        const auto count = compareCoda(duel, 55, 55, coda, level, head, {}, finish);
        check(!count.player.hp && !count.rival.hp && count.player.complete == 1 &&
                  count.decision == CodaDecision::Player,
              "Empate de desempenho ignorou os grupos");
        std::cout << diffName[level] << " " << result.player.complete << " ataques OK\n";
    }
}
} // namespace

int main(int argc, char **argv) {
    try {
        check(argc == 1 || (argc == 2 && std::string(argv[1]) == "--long"), "Opção inválida");
        eligibility();
        chordAndTiming();
        realChordAndRelease();
        if (argc == 2)
            longMaps();
        std::cout << "Coda OK\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
