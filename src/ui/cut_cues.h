#pragma once
#include "../battle/cut_attempt.h"
#include <array>
#include <string>
#include <string_view>

namespace showduel {
struct CutCue {
    static constexpr int left = 1170, top = 166, width = 412, height = 160;
    std::string_view title, status, instruction;
    std::string detail;
    bool player = false;
    bool visible() const { return !title.empty(); }
    bool operator==(const CutCue &) const = default;
};

// Use the live duel clock, after collecting this frame's groups. No cursor,
// input binding or charge change belongs here. The central shield keeps all
// three ordinary guard marks; release this slot before their first onset.
[[nodiscard]] inline CutCue cutCue(const battle::CutAttempt &attempt, const battle::Duel &duel,
                                   bool enabled = false, int alreadyReserved = 0, bool gamepad = false,
                                   bool improvising = false, bool pending = false) {
    using namespace battle;
    if (!enabled || attempt.paused())
        return {};
    const auto &plan = attempt.plan();
    const auto view = duel.view(Side::Player);
    const int now = duel.time();
    const int early = plan.notes.front().t - plan.reserveUntil;
    if (view.paused || (view.phase != Phase::Arm && view.phase != Phase::Guard) || now < plan.armAt ||
        now >= plan.defenseAt - early || plan.defender == Side::None || view.attacker == plan.defender)
        return {};

    const bool player = plan.defender == Side::Player;
    const auto state = attempt.state();
    if (state == CutState::Interrupted || state == CutState::Failed) {
        // A result is public only after both individual judgements, including
        // an expired note. A delayed draw must not predict a later frame.
        if (attempt.resolvedAt() < 0 || attempt.resolvedAt() > now || attempt.hits() + attempt.misses() != 2)
            return {};
        // A successful cut clears View::power. The live recovery observer
        // identifies the phrase, and View::cut confirms the charge outcome.
        if (improvising) {
            if (state == CutState::Interrupted && view.cut == CutResult::Interrupted)
                return {"CORTE CERTO", "2 DE 2 ACERTOS",
                        player ? "Você cortou o improviso de Jô." : "Jô cortou seu improviso.",
                        player ? "Você manteve a carga." : "Jô manteve a carga.", player};
            if (state == CutState::Failed && view.cut == CutResult::Failed)
                return {"CORTE FALHOU", player ? "VOCÊ GASTOU 1 CARGA" : "JÔ GASTOU 1 CARGA",
                        player ? "O improviso de Jô continua." : "Seu improviso continua.",
                        "O bônus depende dos acertos.", player};
            return {};
        }
        if (state == CutState::Interrupted)
            return {"CORTE CERTO", "2 DE 2 ACERTOS",
                    player ? "Você interrompeu o ataque de Jô." : "Jô interrompeu seu ataque.",
                    player ? "Você manteve a carga." : "Jô manteve a carga.", player};
        return {"CORTE FALHOU", "1 CARGA GASTA",
                player ? "A defesa continua valendo." : "Jô ainda pode se defender.",
                player ? "Acerte 2 de 3 para bloquear." : "O seu ataque continua.", player};
    }

    // Never show the rival's unannounced plan or consume the space used by
    // the player's steal preview. Late arming cannot reopen a closed offer.
    if (improvising || !player || !view.warning || view.target != plan.defender ||
        view.power == Power::None || state == CutState::Expired)
        return {};

    if (state == CutState::Ready) {
        if (now >= plan.reserveUntil || alreadyReserved < 0 || alreadyReserved > view.charges)
            return {};
        if (view.charges == alreadyReserved)
            return {"CURTO-CIRCUITO", "SEM CARGA LIVRE", "Siga para a defesa.",
                    "Acerte 2 de 3 para bloquear.", true};
        if (!attempt.available(duel, alreadyReserved))
            return {};
    }
    constexpr std::array names{"VERDE", "VERMELHA", "AMARELA", "AZUL", "LARANJA"};
    const int a = plan.notes[0].l, b = plan.notes[1].l;
    if (a < 0 || b < 0 || a >= rhythm::laneCount || b >= rhythm::laneCount)
        return {};
    const bool trying = state == CutState::Reserved;
    return {"CURTO-CIRCUITO",
            trying    ? "1 CARGA RESERVADA"
            : gamepad ? "TRIÂNGULO   /   1 CARGA EM RISCO"
                      : "P   /   1 CARGA EM RISCO",
            !trying                 ? "Só perde a carga se errar o corte."
            : pending               ? "Toque recebido. Aguarde."
            : attempt.hits() == 1   ? "1 de 2 acertos. Falta uma."
            : attempt.misses() == 1 ? "Uma passou. Siga o riff."
                                    : "Acerte as 2 notas do corte.",
            std::string(names[a]) + "   /   " + names[b], true};
}

inline void drawCutCue(const CutCue &cue) {
    if (!cue.visible())
        return;
    constexpr int x = CutCue::left, y = CutCue::top;
    const auto accent = cue.player ? cyan : yellow;
    box(x, y, CutCue::width, CutCue::height, alpha(black, 234));
    // A static plug, distinct from both a broken string and the guard boxes.
    stroke(x + 11, y + 27, x + 22, y + 27, 4, accent);
    outline(x + 22, y + 16, 18, 22, accent);
    for (int dy : {21, 33})
        stroke(x + 40, y + dy, x + 50, y + dy, 3, accent);
    stroke(x + 58, y + 15, x + 58, y + 39, 4, accent);
    txt(std::string(cue.title), x + 230, y + 27, 26, white, true, 316);
    txt(std::string(cue.status), x + 206, y + 65, 23, accent, true, 388);
    small(std::string(cue.instruction), x + 206, y + 99, 19, white, true, 388);
    small(cue.detail, x + 206, y + 132, 19, white, true, 388);
}
} // namespace showduel
