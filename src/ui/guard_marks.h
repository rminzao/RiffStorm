#pragma once
#include "../battle/guard_preview.h"

// Include after the highway geometry. This is an ornament on an existing
// pick, never a receptor or another judgement.
namespace showduel {
inline void drawGuardMark(const battle::GuardPreview &guard, const rhythm::Note &note, float y) {
    if (guard.defender != battle::Side::Player || note.technique != rhythm::Technique::Pick || note.d ||
        y >= hitY + 32 || std::find(guard.notes.begin(), guard.notes.end(), note) == guard.notes.end())
        return;

    // Leave the head and physical label readable. Fade in once the whole
    // shield fits inside even the outermost lane, including its bright rail.
    const float width = fretWidth(y);
    const float r = std::clamp(width * .18f, 11.f, 16.f);
    const float bottom = std::min(y - width * .16f - 4, hitY - 34);
    const float fade = std::clamp((bottom - 2 * r - skyline - 66) / 20, 0.f, 1.f);
    const int opacity = int(255 * fade);
    if (!opacity)
        return;
    const float cy = bottom - r;
    const float x = laneX(note.l, cy);
    // Match the pointed shield in the duel banner. The additional inner rim
    // remains distinct in monochrome. No light or time-dependent pulse.
    auto shield = [&](float size, C ink) {
        const float w = size * .84f;
        poly({{x, cy - size},
              {x + w, cy - size * .64f},
              {x + w * .87f, cy + size * .35f},
              {x, cy + size},
              {x - w * .87f, cy + size * .35f},
              {x - w, cy - size * .64f}},
             alpha(ink, opacity));
    };
    shield(r, black);
    shield(r - 2, cyan);
    shield(r - 5, black);
    if (guard.canReverse && note == guard.notes.back()) {
        shield(r - 7, white);
        shield(r - 9, black);
    }
}
} // namespace showduel
