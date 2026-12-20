#pragma once
#include "../game/garage_take.h"
#include <string>

namespace betimui {
struct GarageTakeResult {
    std::string line, primary, secondary, label;
    bool visible() const { return !line.empty(); }

    // Below the two result actions. Keep drawing and pointer tests on
    // the same logical rectangle, including when the window is scaled.
    static constexpr int labelX = 570, labelY = 740, labelW = 460, labelH = 40;
    bool labelHit(int x, int y) const {
        return !label.empty() && x >= labelX && x < labelX + labelW && y >= labelY && y < labelY + labelH;
    }
    void drawLabel(const auto &drawChip) const {
        if (!label.empty())
            drawChip(labelX, labelY, labelW, labelH, label, false, 23);
    }
};

// Read after report(). OK returns to the two cuts. Back leaves this
// rehearsal. Square and Restart replay exactly the same arrangement.
[[nodiscard]] inline GarageTakeResult garageTakeResult(const tour::garage::Controller &room, bool gamepad,
                                                       bool canReview = false) {
    using tour::garage::Phase;
    const auto phase = room.phase();
    if (phase != Phase::Finished && phase != Phase::Failed)
        return {};

    GarageTakeResult result;
    result.line = phase == Phase::Finished ? "Tomada concluída." : "Tomada interrompida.";
    result.line += " Fita sem envio. ";
    result.line += gamepad ? "Quadrado para repetir." : "R para repetir.";
    result.primary = gamepad ? "X    TROCAR VERSÃO" : "ENTER    TROCAR VERSÃO";
    result.secondary = gamepad ? "CÍRCULO    SAIR DO ENSAIO" : "ESC    SAIR DO ENSAIO";
    if (phase == Phase::Finished && canReview)
        result.label = gamepad ? "TRIÂNGULO    ETIQUETAR TOMADA" : "P    ETIQUETAR TOMADA";
    return result;
}
} // namespace betimui
