#pragma once
#include "../game/visit_gear.h"
#include "../stage/betim_visit.h"
#include <array>
#include <string>

// Include after ui.h, like backstage.h. The host dispatches commands and owns
// the visit, selection and audio. This panel only reads the current cut.
namespace betimui {
using riffstorm::stage::betim::VisitSequence;

enum class Command {
    None,
    Back,
    Skip,
    Promise,
    InviteLia,
    StartDuel,
    GiveSaturday,
    KeepSaturday,
    LoadGear,
    SkipRadio,
    Radio,
    StartOpening
};

struct Rect {
    int x, y, w, h;
    bool contains(int px, int py) const { return x <= px && px < x + w && y <= py && py < y + h; }
};

struct Button {
    Rect bounds;
    Command action = Command::None;
    std::string text;
};

struct Panel {
    bool visible = false;
    std::string title, role, speech, continuation, context, detail;
    std::string notice = "Este ensaio não altera a carreira salva.";
    std::string cash, stats, guitar, amp;
    static constexpr int noHit = -1, back = -2;
    Rect backArea{95, 773, 236, 68};
    std::array<Button, 2> buttons{
        {{{96, 577, 758, 76}, Command::None, {}}, {{96, 668, 758, 76}, Command::None, {}}}};

    std::string place = "BETIM, MG     •     2006";

    int count() const { return !visible ? 0 : buttons[1].action == Command::None ? 1 : 2; }
    int move(int row, int direction) const {
        if (!visible)
            return noHit;
        if (row < 0 || row >= count() || count() == 1)
            return 0;
        return direction ? 1 - row : row;
    }
    int hit(int x, int y) const {
        if (visible && backArea.contains(x, y))
            return back;
        for (int i = 0; i < count(); ++i)
            if (buttons[i].bounds.contains(x, y))
                return i;
        return noHit;
    }
    Command command(int row) const {
        if (visible && row == back)
            return Command::Back;
        return row >= 0 && row < count() ? buttons[row].action : Command::None;
    }
};

inline std::string money(career::booking::Cents cents) {
    std::string text = "R$ " + std::to_string(cents / 100);
    if (const auto fraction = cents % 100)
        text += std::string(fraction < 10 ? ",0" : ",") + std::to_string(fraction);
    return text;
}

// Use Visit's own immutable projection so the offer cannot drift from the
// payout rules. The projection never replaces the balance on the band card.
inline std::string offer(const career::betim::Visit &scheduled) {
    return money(scheduled.finishOpening().balance() - scheduled.balance());
}

inline std::string openingTerms(const career::betim::Visit &scheduled) {
    const int rep = scheduled.finishOpening().reputation() - scheduled.reputation();
    return offer(scheduled) + "   /   +" + std::to_string(rep) + " de reputação";
}

inline void caption(Panel &p, std::string_view line) {
    // The camera may point at Nina while Jô is speaking.
    constexpr std::string_view dash = " — ";
    if (auto pos = line.find(dash); pos != std::string_view::npos) {
        const auto speaker = line.substr(0, pos);
        p.role = speaker == "Nina" ? "NINA   /   BATERIA"
                 : speaker == "Jô" ? "JÔ VIANA   /   PONTO DE SOLDA"
                                   : "BETO   /   BAR DO VIADUTO";
        line.remove_prefix(pos + dash.size());
        p.speech = "“" + std::string(line) + "”";
    } else {
        p.speech = line;
    }
    // Break at a space, never in the middle of an accented UTF-8 character.
    if (p.speech.size() > 55) {
        const auto split = p.speech.rfind(' ', 50);
        if (split != std::string::npos) {
            p.continuation = p.speech.substr(split + 1);
            p.speech.resize(split);
        }
    }
}

inline Panel panel(const VisitSequence &v) {
    using namespace riffstorm::stage::betim;
    using career::betim::Exit;
    using career::betim::Slot;
    const auto f = v.frame();
    Panel p;
    if (v.sequence().playing() || f.prompt == Prompt::Results)
        return p;
    p.visible = true;
    const auto &visit = v.visit();
    const auto journey = visit.journey();
    const bool loan = v.sequence().borrowed();
    p.cash = money(visit.balance());
    p.stats = "Reputação   " + std::to_string(visit.reputation()) + "     /     Entrosamento   " +
              std::to_string(journey.chapter().chemistry);
    p.guitar = v.sequence().instrument();
    p.amp = tour::gear::project(visit).label;
    p.title = f.shot == "BET-01"   ? "PASSAGEM DE SOM"
              : f.shot == "BET-02" ? "NO CAMARIM"
              : f.shot == "BET-03" ? "O BAIXO DE LIA"
              : f.shot == "BET-04" ? "A CHAMADA"
                                   : "DEPOIS DO DUELO";
    p.role = "FITA ISOLANTE   /   BETIM";
    caption(p, f.caption);
    auto addChoice = [&](int i, Command command, const char *label) {
        p.buttons[i].action = command;
        p.buttons[i].text = label;
    };

    if (v.readyForOpening()) {
        p.title = "A ABERTURA";
        p.context = "Após a abertura   /   " + openingTerms(visit);
        p.detail = v.pendingExit() == Exit::LoadGear ? "Ajudar Jô com a caixa vai liberar a bancada."
                   : v.pendingExit() != Exit::Radio  ? "Depois do show, voltar sem entrevista."
                   : loan ? "Rádio   /   +3 de reputação. O favor a Jô fica pendente."
                          : "Rádio depois do show   /   +3 de reputação.";
        addChoice(0, Command::StartOpening, "INICIAR A ABERTURA");
    } else if (f.prompt == Prompt::Reply) {
        p.context = "Se a banda vencer, você decide quem toca sábado.";
        p.detail = "Nina está ouvindo a resposta.";
        addChoice(0, Command::Promise, "PROMETER O SÁBADO PARA JÔ");
        addChoice(1, Command::InviteLia, "TOCAR COM LIA ANTES DE DECIDIR");
    } else if (f.prompt == Prompt::Start) {
        p.context = "Deixa o três vazio   /   Duelo com Jô Viana";
        p.detail = "O duelo decide o horário. Quem paga é o show.";
        addChoice(0, Command::StartDuel, "SUBIR NO PALCO");
    } else if (f.prompt == Prompt::Saturday) {
        p.title = "O HORÁRIO DE SÁBADO";
        // An early win bypasses the backstage line. Both paths must recall the agreement.
        p.speech = visit.answer() == career::betim::Reply::PromiseSaturday
                       ? "Você prometeu o sábado pra Jô. Nina ouviu."
                       : "Você tocou com Lia sem prometer o sábado.";
        p.continuation = "A banda só recebe depois de tocar a abertura.";
        auto terms = [&](Slot slot) { return openingTerms(visit.duel(career::betim::Result::Won, slot)); };
        p.context = "Domingo às 16h   /   " + terms(Slot::Sunday);
        p.detail = "Sábado às 22h   /   " + terms(Slot::Saturday);
        addChoice(0, Command::GiveSaturday, "JÔ TOCA SÁBADO    /    A GENTE TOCA DOMINGO");
        addChoice(1, Command::KeepSaturday, "A GENTE TOCA SÁBADO    /    JÔ TOCA DOMINGO");
    } else if (f.prompt == Prompt::Departure) {
        p.title = "PLANO PRA SAÍDA";
        p.continuation = visit.slot() == Slot::Saturday ? "Depois da abertura de sábado às 22h."
                                                        : "Depois da abertura de domingo às 16h.";
        p.context =
            loan ? "Ajudar Jô com a caixa libera a bancada." : "A caixa é nossa. Não devemos favor a Jô.";
        p.detail = loan ? "Rádio   /   +3 de reputação. O favor a Jô fica pendente."
                        : "A entrevista na rádio rende +3 de reputação.";
        addChoice(0, loan ? Command::LoadGear : Command::SkipRadio,
                  loan ? "AJUDAR JÔ A CARREGAR" : "VOLTAR SEM ENTREVISTA");
        addChoice(1, Command::Radio, "IR À RÁDIO");
    } else {
        if (visit.openingPlayed())
            p.title = "FIM DA ABERTURA";
        if (f.shot == "BET-01") {
            p.role = "BETIM   /   DUAS SEMANAS DEPOIS";
            p.context =
                journey.transport()->firstSoundcheck()
                    ? "Perua de Contagem   /   " + money(journey.transport()->cost * 100) + " já descontados."
                    : "Beto guardou o ampli da banda depois do bar.";
            p.detail = loan ? "A caixa emprestada leva a marca do bar." : "A banda trouxe a própria caixa.";
        }
        addChoice(0, Command::Skip, "AVANÇAR");
    }
    return p;
}

// Reuse the chapter-one card, typography, tape and two 758 x 76 hit areas.
inline void draw(const Panel &p, int row, int profile = 0) {
    if (!p.visible)
        return;
    blit(menuArt);
    box(0, 0, 1600, 900, alpha(black, 69));
    box(50, 46, 864, 808, alpha(black, 235));
    tape(88, 71, 480, 57);
    txt("CARREIRA   /   CAPÍTULO 02", 111, 100, 33, black, false, 430);
    small(p.place, 604, 99, 18, cyan, false, 265);
    txt(p.title, 93, 196, 76, white, false, 760);
    auto line = [](const std::string &text, int y, C c = white) {
        if (!text.empty())
            small(text, 99, y, 24, c, false, 754);
    };
    line(p.role, 285, cyan);
    line(p.speech, 336);
    line(p.continuation, 375);
    line(p.context, 451);
    line(p.detail, 492);
    line(p.notice, 536, yellow);

    box(1082, 62, 468, 278, alpha(black, 235));
    tape(1105, 83, 351, 54);
    txt("FITA ISOLANTE", 1126, 110, 37, black, false, 302);
    txt("0" + std::to_string(profile + 1), 1499, 111, 37, cyan, true, 74);
    txt(p.cash, 1117, 184, 67, white, false, 406);
    small(p.stats, 1119, 247, 20, cyan, false, 406);
    small(p.guitar, 1119, 298, 19, white, false, 405);
    if (!p.amp.empty()) {
        box(1082, 350, 468, 64, alpha(black, 235));
        txt(p.amp, 1316, 382, 26, cyan, true, 440);
    }
    for (int i = 0; i < p.count(); ++i) {
        const auto &b = p.buttons[i];
        const auto &r = b.bounds;
        chip(r.x, r.y, r.w, r.h, b.text, p.move(row, 0) == i, 31);
    }
    txt(pad ? "CÍRCULO   VOLTAR" : "ESC   VOLTAR", 99, 805, 27, dim, false, 232);
    small(pad ? "Direcional   /   X para confirmar" : "Setas   /   Enter para confirmar", 646, 805, 19, white,
          true, 395);
}
} // namespace betimui
