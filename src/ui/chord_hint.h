#pragma once
#include "../rhythm/session.h"
#include <string>

// Include after ui.h. Use the same calibrated clock as the judge, before
// visual lead. Never replace an error or the independent extra-pick label.
namespace highwayui {
inline void drawHitFeedback(const rhythm::Session &session, int now, const std::string &message, C tint) {
    if (now < session.last || now - session.last >= 470)
        return;

    box(14, 533, 278, 54, alpha(black, 215));
    if (message == "PERFEITO!" || message == "BOA!" || message == "QUASE!") {
        if (const auto chord = session.partialChord(now)) {
            const auto progress = std::to_string(chord->hit) + "/" + std::to_string(chord->total);
            txt("ACORDE " + progress, 153, 560, 32, white, true, 256);
            return;
        }
    }
    txt(message, 153, 560, 32, tint, true, 256);
}
} // namespace highwayui
