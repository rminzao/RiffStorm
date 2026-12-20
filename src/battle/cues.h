#pragma once
#include "duel.h"
#include <string_view>

namespace battle {
enum class Device { DualSense, Keyboard };
enum class CueIcon {
    None,
    CrossedArrows,
    CrackedSpeaker,
    Riff,
    Shield,
    Return,
    ExtraPick,
    BrokenString,
    Steal,
    Improv
};

// The banner belongs to the player's highway. Keep the source view for round,
// charges, hit counters and accessibility. All text refers to static literals.
struct Cue {
    View view;
    CueIcon icon = CueIcon::None;
    std::string_view title, name, target, instruction;
    int remainingMs = 0;
    bool canArm = false, confirmed = false;

    int seconds() const { return (remainingMs + 999) / 1000; }
    float edgePixels() const { return view.paused ? 0.f : view.edgePixels; }
};

// Use the chart onset for an approaching note or held tail, and the audio time
// for an idle receptor. A late chord keeps its original physical button.
inline std::string_view buttonLabel(const Duel &duel, Side side, int lane, int noteMs, Device device) {
    constexpr std::string_view pad[] = {"L2", "L1", "R1", "R2", "X"};
    constexpr std::string_view keys[] = {"A", "S", "D", "F", "G"};
    if (lane < 0 || lane >= rhythm::laneCount)
        return {};
    int button = duel.mapping(side, noteMs).button[lane];
    if (button < 0)
        return {};
    return device == Device::DualSense ? pad[button] : keys[button];
}

inline Cue cue(const Duel &duel, Device device, Power selected = Power::Shake, bool stringAvailable = false,
               bool stealAvailable = false, bool improvAvailable = false, bool guardLost = false) {
    Cue c;
    c.view = duel.view(Side::Player);
    const auto &v = c.view;
    const bool choosing = v.phase == Phase::Arm && v.power == Power::None;
    const bool mine = v.attacker == Side::Player;
    const bool incoming = v.target == Side::Player;
    const int now = duel.time();
    // Two bars each for defense, confirmed preview and the riff call at 120 BPM.
    constexpr int phraseMs = 4000;
    c.confirmed = (v.phase == Phase::Preview && v.warning) || v.active;
    if (v.target != Side::None)
        c.target = incoming ? "VOCÊ" : "JÔ";

    // Match exposes each optional power independently. A stale cursor must
    // never advertise one, but the opponent's committed attack still matters.
    if ((selected == Power::String && !stringAvailable) || (selected == Power::Steal && !stealAvailable) ||
        (selected == Power::Improv && !improvAvailable))
        selected = Power::None;
    const auto shown = choosing && mine && v.charges ? selected : v.power;
    switch (shown) {
    case Power::Invert:
        c.name = "INVERSÃO";
        c.icon = CueIcon::CrossedArrows;
        break;
    case Power::Shake:
        c.name = "TREMOR";
        c.icon = CueIcon::CrackedSpeaker;
        break;
    case Power::Riff:
        c.name = "DESAFIO DE RIFF";
        c.icon = CueIcon::Riff;
        break;
    case Power::Difficulty:
        c.name = "PALHETADA EXTRA";
        c.icon = CueIcon::ExtraPick;
        break;
    case Power::String:
        c.name = "CORDA ROMPIDA";
        c.icon = CueIcon::BrokenString;
        break;
    case Power::Steal:
        c.name = "ROUBO DE CARGA";
        c.icon = CueIcon::Steal;
        break;
    case Power::Improv: {
        // This is a recovery phrase in place of an attack. It can be cut,
        // never blocked or reversed. The side card owns bars 12 and 13.
        c.target = {};
        c.confirmed = false;
        if (v.paused) {
            c.title = "PAUSA";
            return c;
        }
        const int base = Duel::introMs + (v.round - 1) * Duel::roundMs;
        if (v.cut == CutResult::Interrupted || (!choosing && !v.warning))
            return c;
        c.name = "IMPROVISO";
        c.icon = CueIcon::Improv;
        if (choosing) {
            c.canArm = true;
            c.title = "CURA PRÓPRIA";
            c.remainingMs = base + Duel::guardAt - now;
            c.instruction = device == Device::DualSense ? "TRIÂNGULO / 1 CARGA EM VEZ DE ATACAR"
                                                        : "P   /   1 CARGA EM VEZ DE ATACAR";
        } else {
            c.title = mine ? "SUA FRASE" : "FRASE DE JÔ";
            c.remainingMs = v.startsAt - now;
            c.instruction = now < base + Duel::previewAt ? "SEM ESCUDO OU DEVOLUÇÃO"
                                                         : "NO FIM / 3 ACERTOS +6 / 4 ACERTOS +10";
        }
        return c;
    }
    case Power::None:
        break;
    }

    if (choosing) {
        c.canArm = !v.paused && mine && !c.name.empty();
        c.title = !mine ? "VEZ DE JÔ" : !v.charges ? "SEM CARGA" : "SUA VEZ";
        if (c.canArm)
            c.instruction = device == Device::DualSense ? "TRIÂNGULO PARA ARMAR" : "P PARA ARMAR";
    } else if (v.phase == Phase::Preview && v.defense == Defense::Block) {
        c.title = mine ? "JÔ BLOQUEOU" : "VOCÊ BLOQUEOU";
        c.icon = CueIcon::Shield;
    } else if (v.warning) {
        if (v.phase == Phase::Arm) {
            c.title = "PODER ARMADO";
            c.remainingMs = v.startsAt - 2 * phraseMs - now;
        } else if (v.phase == Phase::Guard) {
            c.title = incoming ? "DEFENDA" : "JÔ DEFENDE";
            c.icon = CueIcon::Shield;
            c.instruction = incoming ? "ACERTE 2 DE 3" : "2 ACERTOS BLOQUEIAM";
            c.remainingMs = v.startsAt - phraseMs - now;
        } else {
            if (v.defense == Defense::Reverse) {
                c.title = mine ? "JÔ DEVOLVEU" : "VOCÊ DEVOLVEU";
                c.icon = CueIcon::Return;
            } else {
                c.title = "ALVO CONFIRMADO";
            }
            c.remainingMs = v.startsAt - now;
        }
    } else if (v.active) {
        c.title = "EM EFEITO";
        c.remainingMs = v.endsAt - now;
        if (v.power == Power::Riff) {
            if (v.phase == Phase::Impact) {
                c.title = "CHAMADA";
                c.remainingMs = v.startsAt + phraseMs - now;
            } else {
                c.title = incoming ? "RESPONDA" : "JÔ RESPONDE";
                c.instruction = incoming ? "ACERTE 3 DE 4" : "3 ACERTOS EM 4";
            }
        } else if (incoming && v.power == Power::Invert) {
            c.instruction = "SIGA OS BOTÕES INDICADOS";
        }
    }
    // Shake marks the rails, never the gems. Announce the opening attacks
    // only after the target is public, then use the duel's settled groups.
    if (incoming && v.power == Power::Shake && c.confirmed) {
        if (v.shakeMisses)
            c.instruction = "SIGA A MÚSICA";
        else if (v.shakeHits)
            c.instruction = "1 DE 2 ATAQUES";
        else if (v.shakeRequired == 1)
            c.instruction = "ACERTE O PRIMEIRO ATAQUE";
        else if (v.shakeRequired == 2)
            c.instruction = "ACERTE OS 2 PRIMEIROS ATAQUES";
    }
    // Only one pick is added to the call. The level, button count and
    // hit window stay the same. Follow the actual target after a return.
    if (shown == Power::Difficulty) {
        if (c.canArm)
            c.instruction = device == Device::DualSense ? "TRIÂNGULO   /   +1 NOTA NO RIFF DE JÔ"
                                                        : "P   /   +1 NOTA NO RIFF DE JÔ";
        else if (v.phase == Phase::Guard)
            c.instruction = incoming ? "2 DE 3 EVITAM A NOTA" : "JÔ EVITA COM 2 DE 3";
        else if (v.warning)
            c.instruction = incoming ? "VEM UMA NOTA EXTRA NO SEU RIFF" : "MAIS UMA NOTA NO RIFF DE JÔ";
        else if (v.active)
            c.instruction = incoming ? "SEU RIFF GANHOU UMA NOTA" : "O RIFF DE JÔ GANHOU UMA NOTA";
    }
    // Only the side panel knows the two repair results. A reversed
    // attack follows the final target and never changes button labels.
    if (shown == Power::String) {
        if (c.canArm)
            c.instruction = device == Device::DualSense ? "TRIÂNGULO   /   ROMPER A CORDA DE JÔ"
                                                        : "P   /   ROMPER A CORDA DE JÔ";
        else if (v.phase == Phase::Guard)
            c.instruction = incoming ? "2 DE 3 PROTEGEM A CORDA" : "JÔ BLOQUEIA COM 2 DE 3";
        else if (v.phase == Phase::Arm)
            c.instruction = incoming ? "JÔ MIRA SUA GUITARRA" : "VOCÊ MIRA A GUITARRA DE JÔ";
        else if (v.warning || v.active)
            c.instruction = incoming ? "OS BOTÕES CONTINUAM IGUAIS" : "JÔ SEGUE O RIFF DELA";
    }
    // No transfer is guaranteed. Defense is private until the preview,
    // and only the side receipt knows the final balances at impact.
    if (shown == Power::Steal) {
        if (c.canArm)
            c.instruction = device == Device::DualSense ? "TRIÂNGULO   /   ARMAR POR 1 CARGA"
                                                        : "P   /   ARMAR POR 1 CARGA";
        else if (v.phase == Phase::Guard)
            c.instruction = incoming ? "2 DE 3 BLOQUEIAM" : "JÔ BLOQUEIA COM 2 DE 3";
        else if (v.phase == Phase::Arm)
            c.instruction = incoming ? "JÔ MIRA SUAS CARGAS" : "VOCÊ MIRA AS CARGAS DE JÔ";
        else if (v.warning)
            c.instruction = "SÓ VALE CARGA LIVRE";
    }
    // A missed cut leaves only a block, even with another charge and
    // automatic reversal enabled. The next round keeps the user's setting.
    if (v.phase == Phase::Guard && v.cut == CutResult::Failed)
        c.instruction = incoming ? "SÓ BLOQUEIO   /   2 DE 3" : "JÔ SÓ BLOQUEIA   /   2 DE 3";
    // Only the player's resolved guard may end its prompt early. The rival's
    // response stays private until the existing preview boundary.
    if (v.phase == Phase::Guard && incoming && c.icon == CueIcon::Shield) {
        const int start = Duel::introMs + (v.round - 1) * Duel::roundMs;
        if (v.guardHits >= 2) {
            c.title = "DEFESA";
            c.instruction = v.guardHits == 2 ? "2 ACERTOS" : "3 ACERTOS";
        } else if (guardLost) {
            c.title = "SEM BLOQUEIO";
            c.instruction = "SIGA A MÚSICA";
        } else if (v.cut == CutResult::None && now < start + Duel::guardAt + 1000) {
            // The first two beats (26 and 26.5 s) belong only to the cut.
            c.instruction = "2 DE 3 APÓS A DUPLA";
        }
    }
    if (v.paused) {
        c.title = "PAUSA";
        c.instruction = {};
    }
    return c;
}
} // namespace battle
