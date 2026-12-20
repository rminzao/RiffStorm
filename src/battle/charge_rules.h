#pragma once
#include "side.h"
#include <array>

namespace battle {
enum class Defense { None, Block, Reverse };

// Only the battle charges. Reservations are already included in total.
// The host has paid for arming and any reversal before this snapshot.
struct ChargeBalances {
    static constexpr int limit = 2;
    std::array<int, 2> total{}, reserved{};
    bool operator==(const ChargeBalances &) const = default;

    bool valid() const {
        for (int i = 0; i < 2; ++i)
            if (reserved[i] < 0 || reserved[i] > total[i] || total[i] > limit)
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
    bool operator==(const TransferReceipt &) const = default;
};

// Shared arithmetic for a validated preview and a committed impact.
// No retained balances, timers or write access to the running Duel.
namespace charge_detail {
inline TransferReceipt resolve(int at, Side payer, Defense defense, ChargeBalances balances,
                               bool interrupted = false) {
    const auto before = balances;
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
    const bool full = balances.total[receiver] == ChargeBalances::limit;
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
            if (balances.total[index] == ChargeBalances::limit)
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
} // namespace charge_detail
} // namespace battle
