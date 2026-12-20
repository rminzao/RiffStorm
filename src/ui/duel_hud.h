#pragma once
#include "../battle/cues.h"
#include "../battle/riff_preview.h"
#include "../battle/riff_response.h"

// Include after partida.h. The stage, highway and menu overlays belong to the host.
namespace showduel {
inline void meter(int x, int y, int width, int hp, C accent) {
    box(x, y, width, 9, shade(white, .24f));
    box(x, y, width * clamp(hp, 0, 100) / 100.f, 9, hp <= 20 ? red : accent);
}

inline void musician(int x, const string &name, int hp, int charges, C accent) {
    txt(name, x, 36, 27, accent, false, 70);
    txt(to_string(hp), x + 102, 36, 29, white, true, 58);
    small("CARGAS " + to_string(charges) + "/" + to_string(battle::Duel::maxCharges), x + 190, 36, 17, white,
          true, 110);
    meter(x, 57, 242, hp, accent);
}

// Simple vector marks keep the notice readable without emoji or a colour key.
inline void symbol(battle::CueIcon icon, float x, float y, C tint) {
    using battle::CueIcon;
    auto line = [&](float a, float b, float u, float v) { stroke(x + a, y + b, x + u, y + v, 4, tint); };
    switch (icon) {
    case CueIcon::CrossedArrows:
        for (float sign : {-1.f, 1.f}) {
            line(-16, -11 * sign, 15, 11 * sign);
            line(15, 11 * sign, 4, 11 * sign);
            line(13, 11 * sign, 13, 0);
        }
        break;
    case CueIcon::CrackedSpeaker:
        outline(x - 14, y - 17, 28, 34, tint);
        line(6, -17, -5, -1);
        line(-6, -2, 5, -2);
        line(4, -3, -6, 17);
        break;
    case CueIcon::Riff:
        line(-9, 10, -9, -11);
        line(-11, -10, 13, -15);
        line(11, -16, 11, 7);
        oval(x - 13, y + 11, 7, 5, tint);
        oval(x + 7, y + 7, 7, 5, tint);
        break;
    case CueIcon::ExtraPick:
        // A single eighth note and plus sign, also readable without colour.
        oval(x - 11, y + 10, 7, 5, tint);
        line(-6, 10, -6, -15);
        line(-6, -15, 2, -9);
        line(4, 5, 16, 5);
        line(10, -1, 10, 11);
        break;
    case CueIcon::BrokenString:
        line(-17, 0, -9, 0);
        line(-9, 0, -3, -10);
        line(3, 10, 9, 0);
        line(9, 0, 17, 0);
        break;
    case CueIcon::Steal:
        oval(x + 11, y, 6, 6, tint);
        line(1, 0, -16, 0);
        line(-16, 0, -6, -10);
        line(-16, 0, -6, 10);
        break;
    case CueIcon::Improv:
        // The open ring matches the four-note recovery card.
        line(16, 0, 11, 11);
        line(11, 11, 0, 16);
        line(0, 16, -11, 11);
        line(-11, 11, -16, 0);
        line(-16, 0, -11, -11);
        line(-11, -11, 0, -16);
        line(0, -16, 11, -11);
        break;
    case CueIcon::Shield:
        for (float sign : {-1.f, 1.f}) {
            line(0, -16, sign * 14, -10);
            line(sign * 14, -11, sign * 12, 6);
            line(sign * 13, 5, 0, 17);
        }
        break;
    case CueIcon::Return:
        line(-15, -7, 14, -7);
        line(12, -7, 12, 13);
        line(13, 11, -2, 11);
        line(-15, -7, -5, -16);
        line(-15, -7, -5, 2);
        break;
    case CueIcon::None:
        break;
    }
}

inline void edges(const battle::Cue &c, int now) {
    if (!c.view.staticEdges && !c.edgePixels())
        return;
    const float shift = c.edgePixels() * sinf((now - c.view.startsAt) * .049f);
    for (float side : {-1.f, 1.f}) {
        auto x = [&](float y) { return laneX(2 + 2.5f * side, y) + 11 * side + shift; };
        if (c.view.staticEdges) {
            for (float y = skyline; y < hitY - 16; y += 22)
                stroke(x(y) + side * 7, y, x(y + 14) - side * 3, y + 14, 4, yellow);
        } else {
            stroke(x(skyline), skyline, x(hitY), hitY, 5, yellow);
        }
    }
}

// These are the chart's four answer notes, never the rival's replay.
// A stale call or an unavailable button leaves the regular ALVO line intact.
inline bool drawRiffCall(const battle::Duel &duel, const battle::View &v, battle::Device device,
                         const battle::RiffPreview &riff) {
    using namespace battle;
    if (v.power != Power::Riff || v.phase != Phase::Impact || !v.active || v.target != riff.target ||
        v.endsAt != riff.endsAt || riff.startsAt != v.startsAt + Duel::impactEnd - Duel::impactAt)
        return false;
    std::array<std::string_view, 4> riffButtons;
    for (int i = 0; i < 4; ++i) {
        const auto &n = riff.notes[i];
        riffButtons[i] = buttonLabel(duel, v.target, n.l, n.t, device);
        if (riffButtons[i].empty())
            return false;
    }
    const bool mine = v.target == Side::Player;
    txt(mine ? "VOCÊ RESPONDE" : "JÔ RESPONDE", 570, 158, 24, mine ? cyan : yellow, true, 182);
    for (int i = 0; i < 4; ++i) {
        const int x = 700 + 64 * i;
        box(x - 24, 140, 48, 35, paint[riff.notes[i].l]);
        txt(string(riffButtons[i]), x, 157, 25, black, true, 44);
    }
    if (riff.restOnThree)
        small("PAUSA NO TRÊS", 1024, 158, 18, white, true, 184);
    return true;
}

// The host calls this after highway() and before its pause menu. The 1600x900
// canvas leaves x446..1272 above the skyline free of metadata and artwork.
inline void drawDuelHud(const battle::Duel &duel, battle::Power selected, int playerHp, int rivalHp,
                        bool returnPower = true, bool extraAvailable = true, bool stringAvailable = false,
                        bool stealAvailable = false, bool cutting = false, bool improvAvailable = false,
                        const std::optional<battle::RiffPreview> &riff = std::nullopt,
                        bool guardLost = false,
                        const std::optional<battle::RiffResponse> &response = std::nullopt) {
    using namespace battle;
    const Device device = pad ? Device::DualSense : Device::Keyboard;
    Cue c = cue(duel, device, selected, stringAvailable, stealAvailable, improvAvailable, guardLost);
    const auto &v = c.view;
    box(464, 12, 672, 64, alpha(black, 230));
    musician(478, "VOCÊ", playerHp, v.charges, cyan);
    musician(880, "JÔ", rivalHp, duel.view(Side::Rival).charges, yellow);
    tape(732, 21, 136, 46);
    txt(v.round ? "RODADA " + to_string(v.round) : "DUELO", 800, 44, 24, black, true, 109);
    // During the two pickups the side card asks for 2 of 2. Delay
    // the shield's 2 of 3 prompt until we know a block is needed.
    if (v.paused || v.cut == CutResult::Interrupted || (cutting && v.phase == Phase::Guard))
        return;
    if (v.phase == Phase::Intro) {
        box(464, 80, 672, 106, alpha(black, 234));
        if (duel.time() < 7000) {
            symbol(CueIcon::Shield, 504, 111, cyan);
            txt("ESCUDO    ACERTE 2 DE 3 PARA BLOQUEAR", 823, 111, 28, cyan, true, 590);
            small(returnPower ? "Acerte os 3 com o último Perfeito para devolver por 1 carga."
                  : pad       ? "Devolução desligada. Ative com Triângulo na pausa."
                              : "Devolução desligada. Ative com P na pausa.",
                  800, 158, 20, white, true, 636);
        } else {
            if (improvAvailable || stealAvailable) {
                // Preserve the existing attack shortcuts on either side of Tremor.
                string first = "INVERSÃO   /   TREMOR   /   DESAFIO DE RIFF";
                if (improvAvailable && stealAvailable)
                    first += "   /   ROUBO DE CARGA";
                txt(first, 800, 99, 21, yellow, true, 636);
                string rest;
                auto append = [&](const char *name) {
                    if (!rest.empty())
                        rest += "   /   ";
                    rest += name;
                };
                if (!improvAvailable)
                    append("ROUBO DE CARGA");
                if (extraAvailable)
                    append("PALHETADA EXTRA");
                if (improvAvailable)
                    append("IMPROVISO");
                if (stringAvailable)
                    append("CORDA ROMPIDA");
                txt(rest, 800, 128, 21, yellow, true, 636);
            } else if (stringAvailable && extraAvailable)
                txt("INVERSÃO / TREMOR / DESAFIO DE RIFF / PALHETADA EXTRA / CORDA ROMPIDA", 800, 111, 19,
                    yellow, true, 636);
            else if (stringAvailable)
                txt("INVERSÃO   /   TREMOR   /   DESAFIO DE RIFF   /   CORDA ROMPIDA", 800, 111, 23, yellow,
                    true, 636);
            else if (extraAvailable)
                txt("INVERSÃO   /   TREMOR   /   DESAFIO DE RIFF   /   PALHETADA EXTRA", 800, 111, 23, yellow,
                    true, 636);
            else
                txt("INVERSÃO    /    TREMOR    /    DESAFIO DE RIFF", 800, 111, 28, yellow, true, 636);
            if (improvAvailable && duel.time() >= 12000)
                small("Improviso recupera por acertos. Só o corte interrompe.", 800, 162, 20, white, true,
                      636);
            else
                small(pad ? "Escolha com esquerda ou direita e arme com Triângulo."
                          : "Use as setas para escolher e P para armar.",
                      800, (stealAvailable || improvAvailable) ? 162 : 158, 20, white, true, 636);
        }
        return;
    }
    if (c.title.empty())
        return;
    edges(c, duel.time());
    const auto subject = c.icon == CueIcon::Improv ? v.attacker : v.target;
    const C tint = subject == Side::Rival ? yellow : cyan;
    if (c.name.empty()) {
        box(634, 80, 332, 54, alpha(black, 234));
        symbol(c.icon, 666, 107, tint);
        txt(string(c.title), c.icon == CueIcon::None ? 800 : 823, 107, 29, white, true, 258);
        return;
    }

    box(464, 80, 672, 106, alpha(black, 234));
    symbol(c.icon, 498, 111, tint);
    const Power shown = c.canArm ? selected : v.power;
    txt(string(c.name), 685, 111, shown == Power::Difficulty || shown == Power::Steal ? 30 : 34, tint, true,
        251);
    if (c.canArm) {
        for (float side : {-1.f, 1.f}) {
            const float x = 685 + side * 149;
            stroke(x, 111, x - side * 10, 100, 4, white);
            stroke(x, 111, x - side * 10, 122, 4, white);
        }
    }
    const bool reply = v.power == Power::Riff && v.phase == Phase::Response;
    // Only the player's own response can replace this prompt. The squares
    // still come from completed attacks, and HP settles after the phrase.
    if (reply && v.active && v.target == Side::Player && response) {
        switch (response->goal) {
        case RiffGoal::Open:
            if (response->restOnThree) {
                c.title = "TRÊS VAZIO";
                c.instruction = "META   3 DE 4";
            }
            break;
        case RiffGoal::Pending:
            c.title = "TOQUE PENDENTE";
            c.instruction = "META   3 DE 4";
            break;
        case RiffGoal::Met:
            c.title = "META ATINGIDA";
            c.instruction = v.replyHits == 4 ? "4 DE 4" : "3 DE 4";
            break;
        case RiffGoal::OutOfReach:
            c.title = "META PERDIDA";
            c.instruction = "NOTAS VALEM PONTOS";
            break;
        }
    }
    txt(string(c.title), 949, 111, 25, white, true, 200);
    if (c.seconds())
        txt(to_string(c.seconds()) + " s", 1092, 111, 32, tint, true, 67);

    if (riff && drawRiffCall(duel, v, device, *riff))
        return;
    if (!c.target.empty())
        small("ALVO   " + string(c.target), 566, 158, 19, white, true, 172);
    const bool guard = v.phase == Phase::Guard && c.icon != CueIcon::Improv;
    if (guard || reply) {
        small(string(c.instruction), 815, 158, 19, white, true, 276);
        int hits = guard ? v.guardHits : v.replyHits;
        for (int i = 0; i < (guard ? 3 : 4); ++i) {
            int x = 980 + 36 * i;
            outline(x, 148, 24, 20, white);
            if (i < hits)
                box(x + 3, 151, 18, 14, tint);
        }
    } else if (v.power == Power::Invert && c.confirmed && v.target == Side::Player) {
        // Preview the confirmed mapping without changing the receptors early.
        small("BOTÕES", 746, 158, 19, white, true, 100);
        for (int i = 0; i < rhythm::laneCount; ++i) {
            auto label = buttonLabel(duel, Side::Player, i, v.startsAt, device);
            if (label.empty())
                continue;
            int x = 836 + i * 60;
            box(x - 24, 140, 48, 35, paint[i]);
            txt(string(label), x, 157, 25, black, true, 44);
        }
    } else if (!c.instruction.empty()) {
        small(string(c.instruction), c.target.empty() ? 800 : 886, 158, 20, white, true, 446);
    }
}

// The existing results scene draws its dimmed stage before this panel.
inline void drawDuelResult(bool won, bool tied, int playerHp, int rivalHp, int playerHits = -1,
                           int rivalHits = -1, int playerPerfect = -1, int rivalPerfect = -1,
                           bool visiting = false, bool eliminated = false) {
    box(358, 97, 884, 690, alpha(black, 236));
    tape(489, 140, 622, 85);
    txt(tied ? "EMPATE" : won ? "VOCÊ VENCEU" : "JÔ VENCEU", 800, 181, 56, black, true, 558);
    txt("ENSAIO DE BETIM", 800, 257, 32, white, true, 520);
    auto score = [](int x, const string &name, int hp, C accent) {
        txt(name, x, 309, 32, accent, true, 300);
        txt(to_string(hp), x, 385, 78, white, true, 300);
        meter(x - 143, 444, 286, hp, accent);
    };
    score(600, "VOCÊ", playerHp, cyan);
    score(1000, "JÔ VIANA", rivalHp, yellow);
    txt("X", 800, 385, 43, dim, true);

    // Counts are completed attacks, not individual fingers on a chord. Leave
    // missing data blank when called by a host that only provides the meters.
    auto row = [](int y, const string &label, int left, int right, bool decisive) {
        if (left < 0 || right < 0)
            return;
        const C tint = decisive ? yellow : white;
        txt(to_string(left), 600, y, 27, tint, true, 136);
        txt(label, 800, y, 22, tint, true, 248);
        txt(to_string(right), 1000, y, 27, tint, true, 136);
    };
    // Match resolves elimination before comparing the three score columns.
    // A simultaneous extra pick must never be described as a tiebreaker.
    const bool knockout = eliminated || playerHp == 0 || rivalHp == 0;
    const bool levelHp = !knockout && playerHp == rivalHp;
    const bool byHits = !tied && levelHp && playerHits >= 0 && rivalHits >= 0 && playerHits != rivalHits;
    const bool byPerfect = !tied && levelHp && playerHits >= 0 && playerHits == rivalHits &&
                           playerPerfect >= 0 && rivalPerfect >= 0 && playerPerfect != rivalPerfect;
    row(481, "ATAQUES COMPLETOS", playerHits, rivalHits, byHits);
    row(520, "PERFEITOS", playerPerfect, rivalPerfect, byPerfect);
    const char *reason = "Desempenho final";
    if (knockout)
        reason = tied  ? "Os dois zeraram o desempenho"
                 : won ? "O desempenho de Jô chegou a zero"
                       : "Seu desempenho chegou a zero";
    else if (byHits)
        reason = "Desempate por ataques completos";
    else if (byPerfect)
        reason = "Desempate por ataques perfeitos";
    else if (tied && levelHp && playerHits >= 0 && playerHits == rivalHits && playerPerfect >= 0 &&
             playerPerfect == rivalPerfect)
        reason = "Mesmo desempenho, ataques completos e perfeitos";
    small(reason, 800, 565, 22, byHits || byPerfect ? yellow : white, true, 760);
    if (visiting) {
        small(tied  ? "Repita a disputa. A banda mantém o acordo do camarim."
              : won ? "Você decide quem abre o sábado. O cachê vem depois do show."
                    : "Jô ficou com o sábado. A Fita Isolante toca domingo às 16h.",
              800, 610, 22, cyan, true, 760);
        chip(417, 660, 365, 72, string(pad ? "X    " : "ENTER    ") + (tied ? "REVANCHE" : "CONTINUAR"), true,
             30);
        chip(818, 660, 365, 72, pad ? "CÍRCULO    SAIR DO ENSAIO" : "ESC    SAIR DO ENSAIO", false, 27);
        return;
    }
    small("O ensaio não altera seus recordes nem a carreira.", 800, 610, 22, cyan, true, 760);
    chip(417, 660, 365, 72, pad ? "X    REVANCHE" : "ENTER    REVANCHE", true, 30);
    chip(818, 660, 365, 72, pad ? "CÍRCULO    SETLIST" : "ESC    SETLIST", false, 30);
}
} // namespace showduel
