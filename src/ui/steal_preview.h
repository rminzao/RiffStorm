#pragma once
#include "../battle/steal_preview.h"
#include "steal_cues.h"

namespace showduel {
// Query the current frame, never a cached offer. A selection is not an
// attack. Neither the rival's reversal setting nor any forecast is shown.
[[nodiscard]] inline StealCue stealPreviewCue(const battle::Duel &duel, bool selected) {
    using namespace battle;
    if (!selected)
        return {};
    const auto offer = previewSteal(duel, Side::Player, false);
    if (!offer.canArm() && offer.status != StealStatus::NoCharge)
        return {};
    StealCue cue;
    cue.title = offer.canArm() ? "ROUBO DE CARGA" : "ROUBO INDISPONÍVEL";
    cue.detail = "Armar custa 1 carga.";
    cue.balances = offer.now.total;
    const int payer = int(offer.payer), rival = int(offer.defender);
    const auto free = offer.now.total[rival] - offer.now.reserved[rival];
    cue.change[payer] = !offer.canArm()           ? "Falta 1 carga"
                        : offer.paid.total[payer] ? "Sobra 1 carga"
                                                  : "Sobram 0 cargas";
    cue.change[rival] = !free ? "Sem carga livre" : offer.canArm() ? "1 carga em risco" : "Sem risco agora";
    return cue;
}
} // namespace showduel