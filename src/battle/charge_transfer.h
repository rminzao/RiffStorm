#pragma once
#include "duel.h"
#include <array>
#include <optional>

namespace battle {
// Only the battle charges. Reservations are already included in total.
// The host has paid for arming and any reversal before this snapshot.
struct ChargeBalances {
    std::array<int, 2> total{}, reserved{};
    bool operator==(const ChargeBalances &) const = default;

    bool valid() const {
        for (int i = 0; i < 2; ++i)
            if (reserved[i] < 0 || reserved[i] > total[i] || total[i] > Duel::maxCharges)
                return false;
        return true;
    }
};

enum class TransferResult { Moved, Blocked, Interrupted, NoFreeCharge, Full };
enum class ChargeRefund { NotDue, Returned, AtCap };
struct TransferReceipt {
    int at;
    Side payer, victim;
    TransferResult result;
    ChargeRefund attackRefund, reverseRefund;
    ChargeBalances before, after;
};

// One instance per match. The host splits delayed frames at the first
// downbeat of bar 10. Never use a balance from later in the round to
// retroactively settle an earlier request.
class ChargeTransfer {
  public:
    explicit ChargeTransfer(Arrangement version) : end(Duel::duration(version)) {}
    ChargeTransfer(const ChargeTransfer &) = delete;
    ChargeTransfer &operator=(const ChargeTransfer &) = delete;

    // A receipt seals the round, including an unsuccessful attempt. Invalid
    // timing, contradictory inputs and duplicate requests change nothing.
    std::optional<TransferReceipt> settle(int at, Side payer, Defense defense, ChargeBalances &balances,
                                          bool interrupted = false) {
        if (at < Duel::introMs || at >= end || at <= last || !balances.valid() ||
            (at - Duel::introMs) % Duel::roundMs != Duel::impactAt)
            return std::nullopt;
        const int round = (at - Duel::introMs) / Duel::roundMs;
        if (payer != (round % 2 ? Side::Player : Side::Rival) ||
            (defense != Defense::None && defense != Defense::Block && defense != Defense::Reverse) ||
            (interrupted && defense != Defense::None))
            return std::nullopt;

        const auto before = balances;
        last = at;
        if (interrupted || defense == Defense::Block)
            return TransferReceipt{at,
                                   payer,
                                   Side::None,
                                   interrupted ? TransferResult::Interrupted : TransferResult::Blocked,
                                   ChargeRefund::NotDue,
                                   ChargeRefund::NotDue,
                                   before,
                                   before};

        const int receiver = defense == Defense::Reverse ? 1 - int(payer) : int(payer);
        const int victim = 1 - receiver;
        const bool empty = balances.total[victim] == balances.reserved[victim];
        const bool full = balances.total[receiver] == Duel::maxCharges;
        const auto result = empty  ? TransferResult::NoFreeCharge
                            : full ? TransferResult::Full
                                   : TransferResult::Moved;
        ChargeRefund attack = ChargeRefund::NotDue, reversal = ChargeRefund::NotDue;
        if (result == TransferResult::Moved) {
            --balances.total[victim];
            ++balances.total[receiver];
        } else {
            // A cancelled reversal must not punish a perfect defence.
            // Each musician recovers only their own cost, up to the cap.
            const auto refund = [&](int index) {
                if (balances.total[index] == Duel::maxCharges)
                    return ChargeRefund::AtCap;
                ++balances.total[index];
                return ChargeRefund::Returned;
            };
            attack = refund(int(payer));
            if (defense == Defense::Reverse)
                reversal = refund(receiver);
        }
        return TransferReceipt{at, payer, Side(victim), result, attack, reversal, before, balances};
    }

  private:
    const int end;
    int last = -1;
};
} // namespace battle
