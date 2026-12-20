#pragma once
#include "sabara_reprise.h"
#include <array>

// Include after palco.h. The caller samples the clip once for the title and
// picking hand. The phase belongs to the six-second excerpt, not to BET-03.
namespace betimui {
namespace sabara_ui {
constexpr int bassPose(int audioMs, bool animated) {
    if (audioMs < 0 || audioMs >= 6000)
        return -1;
    if (animated) {
        // Recorded bass onsets, including the pickup between beats (1,750).
        // Both empty third beats and the final decay use the resting hand.
        for (int onset : std::array{0, 500, 1500, 1750, 2000, 3500})
            if (audioMs >= onset && audioMs < onset + 125)
                return 1;
    }
    return 0;
}
} // namespace sabara_ui

inline void drawLiaFocus(const SabaraReview &review, const sabara_ui::Entry &entry, int audioMs,
                         int row, int profile, bool animated) {
    const auto card = sabaraReprisePanel(review, entry, audioMs, true);
    if (!card.visible)
        return;
    draw(card, row, profile);
    const int pose = sabara_ui::bassPose(audioMs, animated);
    if (pose < 0 || !show::artSet.bass)
        return;

    // The 1774 x 887 atlas has four cells per row. Align the bridge of
    // cell one by one source pixel. Keep the stock player's face out.
    SDL_Rect hand{60 + pose * 444, 235, 208, 180};
    box(1082, 430, 468, 424, black);
    blit(show::artSet.bass, 1108, 462, 416, 360, &hand);
}
} // namespace betimui
