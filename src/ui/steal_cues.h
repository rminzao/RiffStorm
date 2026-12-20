#pragma once
#include "../battle/charge_transfer.h"
#include <array>
#include <string>
#include <string_view>

// This card shares the side slot with the string effect. Only the selected
// power owns that slot. Balances are charges, never the guitar's power meter.
namespace showduel {
struct StealCue {
    static constexpr int left = 1170, top = 166, width = 412, height = 160;
    std::string_view title, detail;
    std::array<int, 2> balances{};
    std::array<std::string_view, 2> change{};
    bool visible() const { return !title.empty(); }
    bool operator==(const StealCue &) const = default;
};

// Both costs were already charged before the transfer. Never infer a loss
// by comparing against the balances at the start of the round.
[[nodiscard]] inline StealCue stealCue(const std::optional<battle::TransferReceipt> &receipt,
                                       const battle::Duel &duel) {
    using namespace battle;
    const auto state = duel.view(Side::Player);
    if (!receipt || state.paused || state.phase != Phase::Impact)
        return {};
    const auto &r = *receipt;
    const int at = Duel::introMs + (state.round - 1) * Duel::roundMs + Duel::impactAt;
    if (r.at != at || r.payer != state.attacker || !r.before.valid() || !r.after.valid())
        return {};
    StealCue cue;
    cue.balances = r.after.total;
    cue.change.fill("Sem transferência");
    const bool mine = r.payer == Side::Player;
    const bool lost = r.victim == Side::Player;
    if (r.result == TransferResult::Blocked) {
        cue.title = "ROUBO BLOQUEADO";
        cue.detail = mine ? "Jô bloqueou o seu ataque." : "Você bloqueou o ataque de Jô.";
    } else if (r.result == TransferResult::Interrupted) {
        cue.title = "ROUBO INTERROMPIDO";
        cue.detail = mine ? "Seu ataque foi interrompido." : "A preparação de Jô foi interrompida.";
    } else {
        if (r.victim != Side::Player && r.victim != Side::Rival)
            return {};
        if (r.result == TransferResult::Moved) {
            cue.title = r.victim == r.payer ? "ROUBO DEVOLVIDO" : "CARGA ROUBADA";
            cue.detail = lost ? "Jô recebeu uma carga sua." : "Você recebeu uma carga de Jô.";
            cue.change[int(r.victim)] = "−1 carga";
            cue.change[1 - int(r.victim)] = "+1 carga";
        } else {
            cue.title = "ROUBO CANCELADO";
            if (r.result == TransferResult::NoFreeCharge)
                cue.detail = lost ? "Você não tinha carga livre." : "Jô não tinha carga livre.";
            else if (r.result == TransferResult::Full)
                cue.detail = lost ? "Jô já estava no limite." : "Você já estava no limite.";
            else
                return {};
            auto refund = [](ChargeRefund value) {
                switch (value) {
                case ChargeRefund::Returned:
                    return "Reembolso +1";
                case ChargeRefund::AtCap:
                    return "No limite";
                case ChargeRefund::NotDue:
                    return "Sem transferência";
                }
                return "";
            };
            cue.change[int(r.payer)] = refund(r.attackRefund);
            cue.change[1 - int(r.payer)] = refund(r.reverseRefund);
        }
    }
    return cue;
}

inline void drawStealCue(const StealCue &cue) {
    if (!cue.visible())
        return;
    constexpr int x = StealCue::left, y = StealCue::top;
    box(x, y, StealCue::width, StealCue::height, alpha(black, 234));
    txt(std::string(cue.title), x + 206, y + 24, 27, white, true, 388);
    small(std::string(cue.detail), x + 206, y + 60, 19, white, true, 388);
    for (int i = 0; i < 2; ++i) {
        const int row = y + 97 + 36 * i;
        const auto accent = i ? yellow : cyan;
        txt(i ? "JÔ" : "VOCÊ", x + 55, row, 23, accent, true, 84);
        txt(std::to_string(cue.balances[i]) + " / " + std::to_string(battle::Duel::maxCharges), x + 143, row,
            23, white, true, 78);
        small(std::string(cue.change[i]), x + 296, row, 19, accent, true, 206);
    }
}
} // namespace showduel