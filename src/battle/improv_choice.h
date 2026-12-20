#pragma once
#include "improv_attempt.h"

namespace battle {
enum class ImprovChoice { Unavailable, NoCharge, KeepLead, Reserve };

// Evaluate once when the player confirms Improv. The only inputs are
// the two public timing windows and the resources visible at that instant.
// The caller still has to reserve via CutAttempt and judge both actual picks.
[[nodiscard]] constexpr ImprovChoice chooseImprovCut(const ImprovWindow &call, const CutWindow &cut, int at,
                                                     int freeCharges, int playerHp, int rivalHp) noexcept {
    if (call.owner != Side::Player || call.defender != Side::Rival || cut.defender != call.defender ||
        call.armAt != cut.armAt || at < call.armAt || at >= cut.reserveUntil || freeCharges < 0 ||
        freeCharges > Duel::maxCharges || playerHp <= 0 || playerHp > 100 || rivalHp <= 0 || rivalHp > 100)
        return ImprovChoice::Unavailable;
    if (!freeCharges)
        return ImprovChoice::NoCharge;

    // A perfect recovery is worth ten. If it cannot even tie the current
    // lead, save the charge. Do not predict damage between arm and reply.
    constexpr int maxRecovery = 10;
    return rivalHp - playerHp > maxRecovery ? ImprovChoice::KeepLead : ImprovChoice::Reserve;
}
} // namespace battle
