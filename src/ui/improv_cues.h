#pragma once
#include "../battle/improv_attempt.h"
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace showduel {
struct ImprovCue {
    enum class Mark { Pending, Hit, Miss };
    static constexpr int left = 1170, top = 166, width = 412, height = 160, receiptMs = 1600;
    std::string_view title;
    std::string instruction, detail;
    std::array<Mark, 4> marks{};
    int hits = 0;
    bool player = false, interrupted = false;
    bool visible() const { return !title.empty(); }
    bool operator==(const ImprovCue &) const = default;
};

// Use the calibrated duel clock even if the observer stopped on a cut.
// Keep the single recovery receipt emitted at the end of bar 13. The UI
// neither spends charges nor applies or infers a change to performance.
[[nodiscard]] inline ImprovCue
improvCue(const battle::ImprovAttempt &attempt, int songMs,
          const std::optional<battle::ImprovRecovery> &receipt = std::nullopt) {
    using State = battle::ImprovState;
    using J = rhythm::Judgement;
    const auto &plan = attempt.plan();
    const auto state = attempt.state();
    const int start = plan.notes.front().t;
    if (attempt.paused() || state == State::Cancelled || songMs < start || songMs < attempt.time() ||
        songMs >= plan.endMs + ImprovCue::receiptMs)
        return {};

    ImprovCue cue;
    cue.player = plan.owner == battle::Side::Player;
    cue.title = cue.player ? "SEU IMPROVISO" : "IMPROVISO DE JÔ";
    if (state == State::Interrupted) {
        // No pending attacks on a cancelled phrase. Do not repeat the
        // defender's cut card during the earlier reservation or shield.
        if (songMs >= start + ImprovCue::receiptMs)
            return {};
        cue.interrupted = true;
        cue.instruction = cue.player ? "Jô cortou seu improviso." : "Você cortou o improviso de Jô.";
        cue.detail = "Sem bônus de desempenho.";
        return cue;
    }
    cue.hits = attempt.hits();
    for (std::size_t i = 0; i < cue.marks.size(); ++i) {
        const auto result = attempt.results()[i];
        if (result != J::Idle)
            cue.marks[i] = result == J::Good || result == J::Perfect || result == J::Assisted
                               ? ImprovCue::Mark::Hit
                               : ImprovCue::Mark::Miss;
    }
    if (state == State::Closed) {
        if (cue.hits < 3) {
            cue.instruction = "Frase encerrada sem bônus.";
            cue.detail = "Eram necessários 3 acertos.";
            return cue;
        }
        if (!receipt || receipt->owner != plan.owner || receipt->at != plan.endMs ||
            receipt->hits != cue.hits || receipt->bonus != (cue.hits == 4 ? 10 : 6) || receipt->gain < 0 ||
            receipt->gain > receipt->bonus)
            return {};
        const auto &r = *receipt;
        cue.instruction = r.gain ? "Desempenho   +" + std::to_string(r.gain) : "Desempenho já em 100.";
        cue.detail = "Bônus de " + std::to_string(r.bonus) +
                     (r.gain < r.bonus ? " limitado pelo teto de 100." : " aplicado no fim da frase.");
        return cue;
    }
    if (attempt.time() != songMs || songMs >= plan.endMs)
        return {};
    if (attempt.misses() >= 2) {
        cue.instruction = "A meta já ficou fora de alcance.";
        cue.detail = "O riff continua sem bônus.";
    } else {
        constexpr std::array progress{"Faltam 3 acertos para o bônus.", "Faltam 2 acertos para o bônus.",
                                      "Falta 1 acerto para o bônus.", "Falta 1 para o bônus máximo.",
                                      "Frase completa. Aguarde o fim."};
        cue.instruction =
            cue.hits == 3 && attempt.misses() ? "Meta atingida. Aguarde o fim." : progress[cue.hits];
        cue.detail = "No fim   /   3 valem +6   /   4 valem +10";
    }
    return cue;
}

inline void drawImprovCue(const ImprovCue &cue) {
    if (!cue.visible())
        return;
    constexpr int x = ImprovCue::left, y = ImprovCue::top;
    const auto accent = cue.player ? cyan : yellow;
    box(x, y, ImprovCue::width, ImprovCue::height, alpha(black, 234));
    // Open ring, hollow opportunities, ticks and crosses remain distinct
    // with movement disabled or when the player cannot distinguish colours.
    constexpr int ring[][2] = {{50, 28}, {45, 39}, {34, 44}, {23, 39},
                               {18, 28}, {23, 17}, {34, 12}, {45, 17}};
    for (int i = 1; i < 8; ++i)
        stroke(x + ring[i - 1][0], y + ring[i - 1][1], x + ring[i][0], y + ring[i][1], 4, accent);
    txt(std::string(cue.title), x + 230, y + 27, 26, white, true, 316);
    if (cue.interrupted)
        txt("FRASE INTERROMPIDA", x + 206, y + 65, 23, accent, true, 388);
    else {
        txt(std::to_string(cue.hits) + " / 4 ACERTOS", x + 100, y + 65, 22, accent, true, 176);
        for (int i = 0; i < 4; ++i) {
            const int a = x + 208 + i * 49;
            outline(a, y + 53, 31, 24, white);
            if (cue.marks[i] == ImprovCue::Mark::Hit) {
                stroke(a + 5, y + 65, a + 13, y + 71, 3, accent);
                stroke(a + 13, y + 71, a + 25, y + 59, 3, accent);
            } else if (cue.marks[i] == ImprovCue::Mark::Miss) {
                stroke(a + 8, y + 58, a + 23, y + 72, 3, white);
                stroke(a + 8, y + 72, a + 23, y + 58, 3, white);
            }
        }
    }
    small(cue.instruction, x + 206, y + 99, 19, white, true, 388);
    small(cue.detail, x + 206, y + 132, 19, white, true, 388);
}
} // namespace showduel
