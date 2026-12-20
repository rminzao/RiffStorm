#pragma once
#include "duel.h"
#include "charge_rules.h"
#include <optional>

namespace battle {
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

        last = at;
        const auto receipt = charge_detail::resolve(at, payer, defense, balances, interrupted);
        balances = receipt.after;
        return receipt;
    }

  private:
    const int end;
    int last = -1;
};
} // namespace battle
