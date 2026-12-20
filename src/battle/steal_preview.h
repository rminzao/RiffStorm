#pragma once
#include "charge_transfer.h"
#include <optional>

namespace battle {
enum class StealStatus { Closed, Paused, WrongTurn, Committed, NoCharge, Ready };

struct StealPreview {
    StealStatus status = StealStatus::Closed;
    Side payer = Side::None, defender = Side::None;
    ChargeBalances now{}, paid{};
    int opensAt = -1, closesAt = -1, defenseAt = -1, settlesAt = -1;
    std::optional<TransferReceipt> direct, block, reverse, interrupted;

    bool canArm() const { return status == StealStatus::Ready; }
    bool reverseAvailable() const { return reverse.has_value(); }
};

// Read again at confirmation. Only the current arm window is actionable.
// The match supplies the current defender setting. A panel which shows
// only costs may omit the reversal scenario to avoid leaking the defence.
inline StealPreview previewSteal(const Duel &duel, Side payer, bool allowReverse = true) {
    const auto player = duel.view(Side::Player);
    StealPreview out;
    out.now.total = {player.charges, duel.view(Side::Rival).charges};
    out.paid = out.now;
    out.payer = payer;
    if (payer == Side::Player || payer == Side::Rival)
        out.defender = payer == Side::Player ? Side::Rival : Side::Player;

    const auto version =
        duel.end() == Duel::duration(Arrangement::Stage) ? Arrangement::Stage : Arrangement::Rehearsal;
    if (!player.round || duel.end() != Duel::duration(version))
        return out;
    const int start = Duel::introMs + (player.round - 1) * Duel::roundMs;
    out.opensAt = start + Duel::armAt;
    out.closesAt = start + Duel::guardAt;
    out.defenseAt = start + Duel::previewAt;
    out.settlesAt = start + Duel::impactAt;
    if (player.phase != Phase::Arm)
        return out;
    if (player.paused)
        out.status = StealStatus::Paused;
    else if (payer != player.attacker)
        out.status = StealStatus::WrongTurn;
    else if (player.power != Power::None)
        out.status = StealStatus::Committed;
    else if (!out.now.total[int(payer)])
        out.status = StealStatus::NoCharge;
    else
        out.status = StealStatus::Ready;
    if (!out.canArm())
        return out;

    --out.paid.total[int(payer)];
    const auto project = [&](Defense defense, bool interrupted = false) {
        auto snapshot = out.paid;
        if (defense == Defense::Reverse)
            --snapshot.total[int(out.defender)];
        // Each scenario spends only a private copy, never the live balance.
        ChargeTransfer transfer(version);
        return transfer.settle(out.settlesAt, payer, defense, snapshot, interrupted);
    };
    out.direct = project(Defense::None);
    out.block = project(Defense::Block);
    if (allowReverse && out.paid.total[int(out.defender)] > 0)
        out.reverse = project(Defense::Reverse);
    out.interrupted = project(Defense::None, true);
    return out;
}
} // namespace battle
