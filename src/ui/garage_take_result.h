#pragma once
#include "../game/garage_take.h"
#include <string>

namespace betimui {
struct GarageTakeResult {
    std::string line, primary, secondary;
    bool visible() const { return !line.empty(); }
};

// Read after report(). OK returns to the two cuts. Back leaves this
// rehearsal. Square and Restart replay exactly the same arrangement.
[[nodiscard]] inline GarageTakeResult garageTakeResult(const tour::garage::Controller &room, bool gamepad) {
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
    return result;
}
} // namespace betimui
