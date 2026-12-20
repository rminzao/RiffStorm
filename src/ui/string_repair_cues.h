#pragma once
#include "../battle/string_effect.h"
#include <array>
#include <string>
#include <string_view>

// Include after ui.h. The core reports the two chart attacks, not extra
// controls. Never colour or move a receptor to indicate a broken string.
namespace showduel {
struct StringRepairCue {
    enum class Mark { Pending, Hit, Miss };
    static constexpr int left = 1170, top = 166, width = 412, height = 160, recoveryMs = 1600;
    std::string_view title, target, cord, detail;
    std::array<Mark, 2> marks{};
    int lane = -1, hits = 0, seconds = 0;
    bool player = false, restored = false;
    bool visible() const { return !title.empty(); }
    bool operator==(const StringRepairCue &) const = default;
};

// Read after StringEffect::advance using the same song time. Only the
// actual target has a cue, including when the defence returned the power.
[[nodiscard]] inline StringRepairCue stringRepairCue(const battle::StringEffect &effect, battle::Side target,
                                                     int songMs, bool playing = true) {
    using Mark = StringRepairCue::Mark;
    using State = battle::StringState;
    using J = rhythm::Judgement;
    if (!playing || songMs < 0)
        return {};
    const auto view = effect.view(target);
    if (view.state == State::Hidden || view.lane < 0 || view.lane >= rhythm::laneCount)
        return {};
    constexpr std::array names{"VERDE", "VERMELHA", "AMARELA", "AZUL", "LARANJA"};
    StringRepairCue cue;
    cue.player = target == battle::Side::Player;
    cue.target = cue.player ? "VOCÊ" : "JÔ";
    cue.lane = view.lane;
    cue.cord = names[cue.lane];
    cue.hits = view.hits;
    bool missed = false;
    for (int i = 0; i < 2; ++i) {
        const auto result = view.results[i];
        if (result == J::Idle)
            continue;
        const bool hit = result == J::Perfect || result == J::Good || result == J::Assisted;
        cue.marks[i] = hit ? Mark::Hit : Mark::Miss;
        missed |= !hit;
    }
    if (view.warning()) {
        const int until = view.startsAt - songMs;
        if (until <= 0 || until > battle::Duel::impactAt - battle::Duel::previewAt)
            return {};
        cue.title = "CORDA VAI ROMPER";
        cue.seconds = (until + 999) / 1000;
        cue.detail =
            cue.player ? "O reparo usa as 2 primeiras do riff." : "Jô repara com as 2 primeiras do riff.";
    } else if (view.altered()) {
        if (songMs < view.startsAt || songMs >= view.endsAt)
            return {};
        cue.seconds = (view.endsAt - songMs + 999) / 1000;
        if (missed) {
            cue.title = "REPARO INTERROMPIDO";
            cue.detail = cue.player ? "Siga o riff. O som volta sozinho." : "O reparo de Jô será automático.";
        } else {
            cue.title = "CORDA ROMPIDA";
            if (cue.hits)
                cue.detail = cue.player ? "Falta 1 palhetada do riff." : "Falta 1 palhetada no riff de Jô.";
            else
                cue.detail =
                    cue.player ? "Acerte as 2 primeiras do riff." : "Jô precisa acertar as 2 do riff.";
        }
    } else {
        // Leave room for the next phrase even though the effect retains
        // the outcome until the end of the round.
        if (view.restoredAt < 0 || songMs < view.restoredAt || songMs - view.restoredAt >= cue.recoveryMs)
            return {};
        cue.restored = true;
        cue.title = view.state == State::Repaired ? "CORDA REPARADA" : "REPARO AUTOMÁTICO";
        cue.detail = cue.player ? "Sua guitarra voltou ao normal." : "Jô voltou ao riff.";
    }
    return cue;
}

inline void drawStringRepairCue(const StringRepairCue &c) {
    if (!c.visible() || c.lane < 0 || c.lane >= rhythm::laneCount)
        return;
    using Mark = StringRepairCue::Mark;
    constexpr int x = StringRepairCue::left, y = StringRepairCue::top;
    const auto accent = c.player ? cyan : yellow;
    box(x, y, StringRepairCue::width, StringRepairCue::height, alpha(black, 234));
    // Two bent ends join into one line at recovery. Name the affected
    // colour too: the repair picks themselves use different strings.
    const auto wire = paint[c.lane];
    if (c.restored)
        stroke(x + 10, y + 29, x + 54, y + 29, 4, wire);
    else {
        stroke(x + 10, y + 29, x + 21, y + 29, 4, wire);
        stroke(x + 21, y + 29, x + 29, y + 19, 4, wire);
        stroke(x + 35, y + 39, x + 43, y + 29, 4, wire);
        stroke(x + 43, y + 29, x + 54, y + 29, 4, wire);
    }
    txt(std::string(c.title), x + 198, y + 29, 26, white, true, 260);
    if (c.seconds)
        txt(std::to_string(c.seconds) + " s", x + 368, y + 29, 28, accent, true, 62);
    small(std::string(c.target) + "   /   CORDA " + std::string(c.cord), x + 206, y + 66, 20, accent, true,
          390);
    small(std::string(c.detail), x + 206, y + 100, 19, white, true, 390);
    txt(std::to_string(c.hits) + " / 2 ATAQUES", x + 155, y + 134, 22, white, true, 178);
    for (int i = 0; i < 2; ++i) {
        const int a = x + 264 + 43 * i;
        outline(a, y + 122, 29, 24, white);
        if (c.marks[i] == Mark::Hit) {
            stroke(a + 5, y + 134, a + 13, y + 140, 3, accent);
            stroke(a + 13, y + 140, a + 24, y + 127, 3, accent);
        } else if (c.marks[i] == Mark::Miss) {
            stroke(a + 7, y + 128, a + 22, y + 140, 3, white);
            stroke(a + 7, y + 140, a + 22, y + 128, 3, white);
        }
    }
}
} // namespace showduel