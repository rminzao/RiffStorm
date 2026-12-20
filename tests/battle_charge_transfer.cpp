#include "../src/battle/charge_transfer.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using J = rhythm::Judgement;
using R = TransferResult;
using F = ChargeRefund;
constexpr Side player = Side::Player, rival = Side::Rival;
void check(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}

// Rows are the original attacker's remaining charges, columns the defender's.
// Both costs were paid upstream. Table entries cover even synthetic conflicts
// where an external award has since filled the paying side.
struct Expected {
    int payer, defender;
    R result;
    F attack = F::NotDue, reverse = F::NotDue;
};
constexpr Expected direct[3][3]{
    {{1, 0, R::NoFreeCharge, F::Returned}, {1, 0, R::Moved}, {1, 1, R::Moved}},
    {{2, 0, R::NoFreeCharge, F::Returned}, {2, 0, R::Moved}, {2, 1, R::Moved}},
    {{2, 0, R::NoFreeCharge, F::AtCap}, {2, 1, R::Full, F::AtCap}, {2, 2, R::Full, F::AtCap}}};
constexpr Expected reversed[3][3]{
    {{1, 1, R::NoFreeCharge, F::Returned, F::Returned},
     {1, 2, R::NoFreeCharge, F::Returned, F::Returned},
     {1, 2, R::NoFreeCharge, F::Returned, F::AtCap}},
    {{0, 1, R::Moved}, {0, 2, R::Moved}, {2, 2, R::Full, F::Returned, F::AtCap}},
    {{1, 1, R::Moved}, {1, 2, R::Moved}, {2, 2, R::Full, F::AtCap, F::AtCap}}};

int matrix(Arrangement version, int round) {
    const int at = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    const Side payer = round % 2 ? player : rival, defender = round % 2 ? rival : player;
    const int a = int(payer), b = int(defender);
    int cases = 0;
    auto trial = [&](ChargeBalances bank, Defense defense, bool interrupted) {
        ChargeTransfer op(version);
        const auto before = bank;
        const int p = bank.total[a], d = bank.total[b];
        Expected expected = defense == Defense::Reverse ? reversed[p][d] : direct[p][d];
        const auto source = defense == Defense::Reverse ? payer : defender;
        if (bank.reserved[int(source)] && bank.total[int(source)] == bank.reserved[int(source)]) {
            const bool returned = defense == Defense::Reverse;
            expected = {std::min(2, p + 1), std::min(2, d + int(returned)), R::NoFreeCharge,
                        p < 2 ? F::Returned : F::AtCap,
                        !returned ? F::NotDue
                        : d < 2   ? F::Returned
                                  : F::AtCap};
        }
        const bool stopped = interrupted || defense == Defense::Block;
        if (stopped)
            expected = {p, d, interrupted ? R::Interrupted : R::Blocked};
        const auto receipt = op.settle(at, payer, defense, bank, interrupted);
        check(receipt && receipt->at == at && receipt->payer == payer &&
                  receipt->victim == (stopped ? Side::None : source) && receipt->before == before &&
                  receipt->after == bank && receipt->result == expected.result &&
                  receipt->attackRefund == expected.attack && receipt->reverseRefund == expected.reverse,
              "Recibo de transferência");
        check(bank.valid() && bank.total[a] == expected.payer && bank.total[b] == expected.defender &&
                  bank.reserved == before.reserved &&
                  bank.total[a] + bank.total[b] ==
                      p + d + int(expected.attack == F::Returned) + int(expected.reverse == F::Returned),
              "Cobrança dupla, reserva roubada ou saldo fora dos limites");
        check(!op.settle(at, payer, defense, bank, interrupted) &&
                  !op.settle(at, payer, Defense::Reverse, bank) && bank == receipt->after,
              "Reaplicação");
        ++cases;
    };
    for (int p = 0; p <= 2; ++p)
        for (int d = 0; d <= 2; ++d)
            for (int rp = 0; rp <= p; ++rp)
                for (int rd = 0; rd <= d; ++rd) {
                    const ChargeBalances bank{{p, d}, {rp, rd}};
                    for (auto defense : {Defense::None, Defense::Block, Defense::Reverse})
                        trial(bank, defense, false);
                    trial(bank, Defense::None, true);
                }
    return cases;
}

void conflicts(Arrangement version) {
    ChargeTransfer op(version);
    for (int round = 0; round < Duel::rounds(version); ++round) {
        const int t = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
        const auto payer = round % 2 ? player : rival;
        const auto wrong = round % 2 ? rival : player;
        ChargeBalances bank{{1, 1}};
        const auto before = bank;
        check(!op.settle(t - 1, payer, Defense::None, bank) && !op.settle(t, wrong, Defense::None, bank) &&
                  !op.settle(t, Side::None, Defense::None, bank) && !op.settle(t, payer, Defense(99), bank) &&
                  !op.settle(t, payer, Defense::Block, bank, true) &&
                  !op.settle(t, payer, Defense::Reverse, bank, true) && bank == before,
              "Conflito aceito");
        for (auto broken : {ChargeBalances{{3, 0}}, ChargeBalances{{0, -1}}, ChargeBalances{{1, 0}, {-1, 0}},
                            ChargeBalances{{1, 0}, {0, 1}}}) {
            const auto copy = broken;
            check(!op.settle(t, payer, Defense::None, broken) && copy == broken, "Saldo inválido aceito");
        }
        check(op.settle(t, payer, Defense::None, bank).has_value(), "Corte de impacto recusado");
        const auto after = bank;
        check(!op.settle(t + 1, payer, Defense::None, bank) &&
                  !op.settle(t - Duel::roundMs, wrong, Defense::Reverse, bank) && bank == after,
              "Aplicação retroativa");
        ChargeTransfer late(version);
        check(!late.settle(t + 1, payer, Defense::None, bank), "Cobrança fora do corte");
    }
    ChargeBalances bank{{1, 1}};
    check(!op.settle(Duel::duration(version) + Duel::impactAt, rival, Defense::None, bank),
          "Rodada fora da duração");
}

struct Totals {
    int unavailable = 0, moved = 0, blocked = 0, refunded = 0, reversals = 0;
};

// Use a real, already supported attack only to exercise Duel's payment
// and defence. The transfer itself operates exclusively on a local copy.
void actual(Arrangement version, int round, int level, int a, int b, Defense request, Totals &counts) {
    Duel duel({level, 100, true}, {level, 100, true}, Duel::rounds(version));
    const int base = Duel::introMs + round * Duel::roundMs;
    const auto payer = round % 2 ? player : rival;
    const auto other = round % 2 ? rival : player;
    constexpr int offsets[]{0, 250, 500, 750, 1500, 1750};
    constexpr int minimum[]{0, 1, 0, 3, 0, 4};
    int index = 0;
    for (int bar = 0; bar < 4; ++bar)
        for (int i = 0; i < 6; ++i) {
            if (level < minimum[i])
                continue;
            const int stamp = base + 2000 * bar + offsets[i];
            for (auto side : {payer, other}) {
                const int wanted = side == payer ? a : b;
                if (wanted == 2 || (wanted == 1 && index < 4))
                    check(duel.judge(side, stamp, J::Perfect), "Carga de teste");
            }
            ++index;
        }
    duel.advance(base + Duel::armAt);
    check(duel.view(payer).charges == a && duel.view(other).charges == b, "Cargas iniciais");
    if (!a) {
        check(!duel.attack(payer, Power::String), "Armar sem saldo");
        ++counts.unavailable;
        return;
    }
    check(duel.attack(payer, Power::String), "Armar com carga");
    if (request != Defense::None) {
        check(duel.judge(other, base + (level ? 12000 : 11500), J::Good) &&
                  duel.judge(other, base + 12500, J::Assisted),
              "Bloqueio real");
        if (request == Defense::Reverse)
            check(duel.judge(other, base + 13500, J::Perfect), "Terceiro ataque de defesa");
    }
    duel.advance(base + Duel::previewAt);
    const auto defense = request == Defense::Reverse && !b ? Defense::Block : request;
    check(duel.view(payer).defense == defense, "Defesa sem reserva");
    duel.advance(base + Duel::impactAt);
    const auto human = duel.view(player), jo = duel.view(rival);
    ChargeBalances bank{{human.charges, jo.charges}};
    check(bank.total[int(payer)] == a - 1 && bank.total[int(other)] == b - int(defense == Defense::Reverse),
          "Custo prévio divergente");
    ChargeTransfer transfer(version);
    const auto receipt = transfer.settle(duel.time(), payer, defense, bank).value();
    const Expected expected = defense == Defense::Block     ? Expected{a - 1, b, R::Blocked}
                              : defense == Defense::Reverse ? reversed[a - 1][b - 1]
                                                            : direct[a - 1][b];
    check(receipt.result == expected.result && receipt.attackRefund == expected.attack &&
              receipt.reverseRefund == expected.reverse && bank.total[int(payer)] == expected.payer &&
              bank.total[int(other)] == expected.defender && receipt.victim == human.target &&
              human == duel.view(player) && jo == duel.view(rival),
          "O protótipo divergiu do cenário ou alterou o Duel");
    counts.moved += receipt.result == R::Moved;
    counts.blocked += receipt.result == R::Blocked;
    counts.refunded += receipt.attackRefund == F::Returned;
    counts.reversals += receipt.reverseRefund == F::Returned;
}
} // namespace

int main() {
    try {
        Totals counts;
        int cases = 0;
        for (const auto version : {Arrangement::Rehearsal, Arrangement::Stage}) {
            conflicts(version);
            for (int round = 0; round < Duel::rounds(version); ++round) {
                cases += matrix(version, round);
                for (int level = 0; level < rhythm::levels; ++level)
                    for (int a = 0; a <= Duel::maxCharges; ++a)
                        for (int b = 0; b <= Duel::maxCharges; ++b)
                            for (auto defense : {Defense::None, Defense::Block, Defense::Reverse})
                                actual(version, round, level, a, b, defense, counts);
            }
        }
        check(cases == 864 && counts.unavailable == 270 && counts.blocked == 240 && counts.moved == 180 &&
                  counts.refunded == 120 && counts.reversals == 60,
              "Cobertura incompleta");
        std::cout << cases << " synthetic, " << counts.unavailable << " no charge, " << counts.blocked
                  << " blocked, " << counts.moved << " moved, " << counts.refunded << " attack refunds, "
                  << counts.reversals << " reversal refunds\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
