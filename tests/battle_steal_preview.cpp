#include "../src/battle/steal_preview.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using S = StealStatus;
using F = ChargeRefund;
using R = TransferResult;
constexpr Side player = Side::Player, rival = Side::Rival;

void check(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}

StealPreview read(const Duel &duel, Side side, S status, bool allow = true) {
    const auto a = duel.view(player), b = duel.view(rival);
    const int time = duel.time();
    auto p = previewSteal(duel, side, allow);
    check(duel.time() == time && duel.view(player) == a && duel.view(rival) == b,
          "A consulta alterou a partida");
    check(p.status == status && p.canArm() == (status == S::Ready) &&
              p.now.total == std::array{a.charges, b.charges},
          "Situação ou saldo incorreto");
    if (!p.canArm())
        check(p.paid == p.now && !p.direct && !p.block && !p.reverse && !p.interrupted,
              "Prévia cobrou uma opção indisponível");
    return p;
}

void projection(const StealPreview &p, int a, int d, bool reverse) {
    const int x = int(p.payer), y = int(p.defender);
    check(p.paid.total[x] == a - 1 && p.paid.total[y] == d && p.direct && p.block && p.interrupted &&
              p.reverseAvailable() == (reverse && d > 0),
          "Custo projetado");
    const auto &direct = *p.direct;
    check(direct.before == p.paid && direct.victim == p.defender && direct.at == p.settlesAt &&
              direct.after.total[x] == a && direct.after.total[y] == (d ? d - 1 : d) &&
              direct.result == (d ? R::Moved : R::NoFreeCharge) &&
              direct.attackRefund == (d ? F::NotDue : F::Returned) && direct.reverseRefund == F::NotDue,
          "Roubo ou estorno do ataque");
    check(p.block->result == R::Blocked && p.interrupted->result == R::Interrupted &&
              p.block->after == p.paid && p.interrupted->after == p.paid,
          "Defesa sem devolução");
    if (p.reverse) {
        const auto &back = *p.reverse;
        const bool ineffective = a == 1;
        const auto refund = ineffective ? F::Returned : F::NotDue;
        check(back.before.total[x] == a - 1 && back.before.total[y] == d - 1 && back.victim == p.payer &&
                  back.after.total[x] == (ineffective ? a : a - 2) && back.after.total[y] == d &&
                  back.result == (ineffective ? R::NoFreeCharge : R::Moved) && back.attackRefund == refund &&
                  back.reverseRefund == refund,
              "Projeção da devolução");
    }
}

void run(Arrangement version, int round, int a, int d, bool reverse) {
    const int start = Duel::introMs + round * Duel::roundMs;
    const int arm = start + Duel::armAt, close = start + Duel::guardAt;
    const auto payer = round % 2 ? player : rival, other = round % 2 ? rival : player;
    Duel duel({0, 100, reverse}, {0, 100, reverse}, Duel::rounds(version));
    read(duel, payer, S::Closed);
    constexpr int stamps[]{0, 500, 1500, 2000, 2500, 3500, 4000, 4500, 5500, 6000, 6500, 7500};
    for (int offset : stamps)
        for (auto side : {payer, other}) {
            const int wanted = side == payer ? a : d;
            if (wanted == 2 || (wanted == 1 && offset <= 2000))
                check(duel.judge(side, start + offset, rhythm::Judgement::Perfect), "Frase inicial");
        }
    duel.advance(arm - 1);
    read(duel, payer, S::Closed);
    duel.advance(arm);
    read(duel, Side::None, S::WrongTurn);
    read(duel, other, S::WrongTurn);
    const auto ready = a ? S::Ready : S::NoCharge;
    auto p = read(duel, payer, ready, reverse);
    check(p.opensAt == arm && p.closesAt == close && p.defenseAt == start + Duel::previewAt &&
              p.settlesAt == start + Duel::impactAt && p.payer == payer && p.defender == other,
          "Limites da janela");
    if (a)
        projection(p, a, d, reverse);
    duel.pause();
    read(duel, payer, S::Paused);
    check(!duel.advance(close), "A pausa abriu uma nova escolha");
    duel.resume();
    duel.advance(close - 1);
    for (int i = 0; i < 3; ++i) {
        auto last = read(duel, payer, ready, reverse);
        if (a)
            projection(last, a, d, reverse);
    }
    Duel confirmed = duel;
    if (a) {
        check(confirmed.attack(payer, Power::String), "Faltou custo real depois da prévia");
        read(confirmed, payer, S::Committed);
        check(confirmed.view(payer).charges == a - 1, "A consulta cobrou novamente");
    }
    check(confirmed.fail(other), "Derrota de teste");
    read(confirmed, payer, S::Closed);
    duel.advance(close);
    read(duel, payer, S::Closed);
    check(!duel.attack(payer, Power::String), "Janela aberta no primeiro instante da defesa");
    duel.advance(duel.end());
    read(duel, payer, S::Closed);
}
} // namespace

int main() {
    try {
        int count = 0;
        for (auto version : {Arrangement::Rehearsal, Arrangement::Stage})
            for (int r = 0; r < Duel::rounds(version); ++r)
                for (int a = 0; a <= Duel::maxCharges; ++a)
                    for (int d = 0; d <= Duel::maxCharges; ++d)
                        for (bool reverse : {false, true}) {
                            run(version, r, a, d, reverse);
                            ++count;
                        }
        std::cout << count << " previews OK\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
