#include "base.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/battle/steal_preview.h"
#include <iostream>
#include <vector>

namespace {
using namespace battle;
using J = rhythm::Judgement;
constexpr Side player = Side::Player, rival = Side::Rival;
enum class Path { Wait, Late, Direct, Block, Reverse, Disabled, Toggle };
struct Totals {
    int unavailable = 0, skipped = 0, compared = 0, stale = 0, capped = 0, moved = 0, cancelled = 0;
};

// Extract real attack times from the loaded arrangement. Chord fingers
// belong to the same group, as in the production Groups adapter.
std::vector<int> phrase(const Chart &chart, int first, int end) {
    std::vector<int> stamps;
    auto it = std::lower_bound(chart.begin(), chart.end(), Note{first, 0, 0});
    for (; it != chart.end() && it->t < end; ++it)
        if (stamps.empty() || it->t != stamps.back())
            stamps.push_back(it->t);
    return stamps;
}

void earn(Duel &duel, const Chart &chart, int start, int level, Side payer, int a, int d) {
    const auto stamps = phrase(chart, start, start + Duel::armAt);
    constexpr int sizes[]{12, 16, 16, 20, 24};
    check(int(stamps.size()) == sizes[level], "Frase de carga inesperada");
    for (int i = 0; i < int(stamps.size()); ++i)
        for (const Side side : {player, rival}) {
            const int wanted = side == payer ? a : d;
            const bool hit = wanted == 2 || (wanted == 1 && i < 4);
            check(duel.judge(side, stamps[i], hit ? J::Perfect : J::Passed), "Ataque de carga ignorado");
        }
    duel.advance(start + Duel::armAt);
}

bool same(const TransferReceipt &a, const TransferReceipt &b) {
    return a.at == b.at && a.payer == b.payer && a.victim == b.victim && a.result == b.result &&
           a.attackRefund == b.attackRefund && a.reverseRefund == b.reverseRefund && a.before == b.before &&
           a.after == b.after;
}

void run(const Chart &chart, int level, Arrangement version, int round, Path path, int a, int d,
         Totals &totals) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const Side payer = round % 2 ? player : rival;
    const Side defender = round % 2 ? rival : player;
    bool reverse = path != Path::Disabled;
    Duel duel({level, 100, reverse}, {level, 100, reverse}, Duel::rounds(version));
    if (round && (a == 2 || d == 2)) {
        earn(duel, chart, base - Duel::roundMs, level, payer, a == 2, d == 2);
        check(duel.view(payer).charges == int(a == 2) && duel.view(defender).charges == int(d == 2),
              "Reserva da rodada anterior");
        ++totals.capped;
    }
    earn(duel, chart, base, level, payer, a, d);
    const auto choice = previewSteal(duel, payer, reverse);
    check(choice.now.total[int(payer)] == a && choice.now.total[int(defender)] == d &&
              choice.canArm() == (a != 0),
          "Saldo de abertura ou teto");
    if (!a) {
        check(!duel.attack(payer, Power::String) && !choice.direct, "Sem custo disponível");
        ++totals.unavailable;
        return;
    }

    duel.pause();
    check(previewSteal(duel, payer, reverse).status == StealStatus::Paused &&
              !duel.advance(choice.settlesAt) && !duel.attack(payer, Power::String),
          "Comando na pausa");
    duel.resume();
    if (path == Path::Wait || path == Path::Late) {
        duel.advance(path == Path::Wait ? choice.settlesAt : choice.closesAt);
        check(!previewSteal(duel, payer, reverse).canArm() && !duel.attack(payer, Power::String) &&
                  duel.view(payer).power == Power::None && duel.view(payer).charges == a &&
                  duel.view(defender).charges == d,
              "A previsão disparou sozinha ou após o limite");
        ++totals.skipped;
        return;
    }

    // Toggle is reachable when the player defends. The option changes
    // after the first look. Refresh before confirming to avoid stale cues.
    if (path == Path::Toggle) {
        check(defender == player, "Preferência do músico errado");
        reverse = false;
        duel.setReturn(false);
    }
    duel.advance(choice.closesAt - 1);
    const auto confirmed = previewSteal(duel, payer, reverse);
    check(confirmed.canArm() && confirmed.now == choice.now && confirmed.paid == choice.paid &&
              confirmed.reverseAvailable() == (reverse && d > 0),
          "Confirmação divergente");
    // There is no live Steal power. The existing String power pays exactly
    // the single attack/return costs. Settle the charge copy only.
    check(duel.attack(payer, Power::String) &&
              previewSteal(duel, payer, reverse).status == StealStatus::Committed,
          "Compromisso duplicado");
    const auto guard = phrase(chart, base + 11500, base + Duel::previewAt);
    check(guard.size() == 3, "Defesa da faixa");
    const int hits = path == Path::Direct ? 0 : path == Path::Block ? 2 : 3;
    for (int i = 0; i < 3; ++i)
        check(duel.judge(defender, guard[i], i < hits ? J::Perfect : J::Passed), "Defesa ignorada");

    duel.advance(confirmed.defenseAt);
    const auto actual = duel.view(payer).defense;
    const bool back = hits == 3 && reverse && d > 0;
    const auto expected = hits == 0 ? Defense::None : back ? Defense::Reverse : Defense::Block;
    check(actual == expected, "Regra de devolução divergente");
    const auto &prediction = hits == 0 ? confirmed.direct : back ? confirmed.reverse : confirmed.block;
    duel.advance(confirmed.settlesAt);
    ChargeBalances bank{{duel.view(player).charges, duel.view(rival).charges}};
    ChargeTransfer transfer(version);
    const auto receipt = transfer.settle(duel.time(), payer, actual, bank);
    check(prediction && receipt && same(*prediction, *receipt) && receipt->after == bank,
          "Recibo diferente com entradas iguais");
    if (path == Path::Toggle && d) {
        check(choice.reverse && choice.reverse->after != receipt->after && !confirmed.reverse,
              "A previsão inicial deveria mudar ao desligar a devolução");
        ++totals.stale;
    }
    ++totals.compared;
    totals.moved += receipt->result == TransferResult::Moved;
    totals.cancelled += receipt->attackRefund == ChargeRefund::Returned;
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        Totals totals;
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto chart = song.load(level, true);
            checkRehearsalChart(chart, level, version);
            for (int round = 0; round < Duel::rounds(version); ++round)
                for (int a = 0; a <= Duel::maxCharges; ++a)
                    for (int d = 0; d <= Duel::maxCharges; ++d)
                        for (auto path : {Path::Wait, Path::Late, Path::Direct, Path::Block, Path::Reverse,
                                          Path::Disabled, Path::Toggle})
                            if (path != Path::Toggle || round % 2 == 0)
                                run(chart, level, version, round, path, a, d, totals);
        }
        const int pairs = rhythm::levels * Duel::rounds(version) / 2;
        check(totals.unavailable == 39 * pairs && totals.skipped == 24 * pairs &&
                  totals.compared == 54 * pairs && totals.stale == 4 * pairs && totals.moved == 12 * pairs &&
                  totals.cancelled == 8 * pairs && totals.capped > 0,
              "Cobertura dos caminhos");
        std::cout << totals.compared << " exact projections, " << totals.moved << " moved, "
                  << totals.cancelled << " cancelled, " << totals.unavailable << " no charge, "
                  << totals.skipped << " no fire, " << totals.capped << " carry caps, " << totals.stale
                  << " changed preferences\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
