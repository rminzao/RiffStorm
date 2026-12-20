#pragma once
#include "../stage/sabara.h"
#include "betim_route.h"
#include <vector>

// A short, read-only conversation. Construct from the history so a card from
// one profile cannot be displayed alongside another profile's dialogue.
namespace betimui {
namespace sabara_ui {
namespace story = riffstorm::stage::betim::sabara;
using career::betim::Visit;
using story::Afternoon;
using story::Scene;

inline Panel card(const Visit &v, const Scene &s) {
    auto p = route::card(v.journey().chapter(), v.balance(), v.reputation());
    p.place = s.tapePending() ? "CONTAGEM, MG   •   2006" : "SABARÁ, MG   •   2006";
    p.title = s.tapePending() ? "FITA POR GRAVAR" : "NO CAMARIM";
    p.amp = tour::gear::project(v).label;
    if (s.rejectedMemory)
        p.notice = "Ensaio sem salvar. Lembrança incompatível ignorada.";
    else if (s.afternoon == Afternoon::Pending)
        p.notice = "Ensaio sem salvar. Tarde em Divinópolis sem registro.";
    else if (s.tapePending())
        p.notice = "Ensaio sem salvar. Seleção ainda em aberto.";
    return p;
}

inline void summary(Panel &p, const Visit &v, const Scene &s) {
    using story::Route;
    p.role = "FITA ISOLANTE   /   RESUMO";
    if (s.tapePending()) {
        p.speech = "A banda recusou as datas e voltou à garagem.";
        p.continuation = "A vaga em Sabará depende da fita e da seleção.";
    } else {
        const auto &r = *s.previous;
        p.title = "DA ÚLTIMA VIAGEM";
        if (r.route == Route::SeteLagoas)
            p.speech = "Sete Lagoas   /   " + std::to_string(*r.payers) +
                       (*r.payers == 1 ? " pagante" : " pagantes");
        else if (r.route == Route::Divinopolis)
            p.speech = "Divinópolis   /   Cachê garantido   " + money(r.gross);
        else
            p.speech = "Belo Horizonte   /   Comissão de Dário   " + money(r.commission);
        const auto net = r.result();
        p.continuation = "Resultado da viagem   ";
        if (net)
            p.continuation += net < 0 ? "−" : "+";
        p.continuation += money(net < 0 ? -net : net);
    }
    if (v.owesJo())
        p.context = "Caixa de Jô, favor pendente.";
    else if (v.amp() == career::betim::Amp::Jo)
        p.context = "Caixa de Jô, favor pago.";
    else
        p.context = "Caixa própria em Betim.";
    if (const int delta = v.ninaTrustDelta()) {
        p.context += " / Confiança da Nina em Betim ";
        if (delta > 0)
            p.context += "+";
        p.context += std::to_string(delta);
    }
    if (s.promise)
        p.detail = "Lia pediu o próximo acordo por escrito.";
    else if (s.afternoon == Afternoon::ExtraLia)
        p.detail = "Lia ensaiou a entrada de baixo para um possível bis.";
    else if (s.afternoon == Afternoon::HelpedJo)
        p.detail = "A banda ajudou Jô na montagem em Divinópolis.";
    else if (s.afternoon == Afternoon::Pending)
        p.detail = "A passagem extra com Lia não está confirmada.";
    else if (v.ninaTrustDelta() > 0)
        p.detail = "A banda cumpriu a promessa de sábado a Jô.";
    route::choice(p, 0, "SAIR DO ENSAIO");
}
} // namespace sabara_ui

class SabaraReview {
    std::vector<Panel> pages;
    int page = 0, jumpedFrom = -1;

  public:
    explicit SabaraReview(const career::betim::events::History &history,
                          const std::optional<career::betim::festival::Record> &memory = std::nullopt,
                          bool interactiveCable = false) {
        auto s = sabara_ui::story::prepare(history, memory);
        // The playable request has its own page after the summary.
        if (interactiveCable && s.previous)
            s.cable = {};
        if (!s.visible())
            return;
        const auto v = history.visit().value();
        const auto base = sabara_ui::card(v, s);
        // Pair adjacent lines in the same five text rows used by the pool table.
        bool second = false;
        for (const auto &line :
             {s.entrance, s.road, s.terms, s.rehearsal, s.favor, s.promise, s.pedal, s.cable}) {
            if (!line)
                continue;
            if (!second) {
                auto &p = pages.emplace_back(base);
                // A later favour can be proven even when there is no record
                // of a submitted tape. Keep the two facts independent.
                if (s.tapePending() && line == s.favor && !v.owesJo())
                    p.role = "JÔ VIANA   /   LEMBRANÇA DA MONTAGEM";
                else
                    p.role = line.role;
                p.speech = line.speech;
                p.continuation = line.continuation;
            } else {
                auto &p = pages.back();
                p.context = std::string(line.role.substr(0, line.role.find(' '))) + "   /   " +
                            std::string(line.speech);
                p.detail = line.continuation;
            }
            second = !second;
        }
        for (auto &p : pages) {
            const bool last = &p == &pages.back();
            route::choice(p, 0, last ? "VER RESUMO" : "CONTINUAR");
            if (!last)
                route::choice(p, 1, "PULAR PARA O FIM");
        }
        sabara_ui::summary(pages.emplace_back(base), v, s);
    }
    bool finished() const { return page >= int(pages.size()); }
    bool atSummary() const { return !finished() && page + 1 == int(pages.size()); }
    Panel panel() const { return finished() ? Panel{} : pages[page]; }
    bool skip() {
        if (finished() || atSummary())
            return false;
        jumpedFrom = page;
        page = int(pages.size()) - 1;
        return true;
    }
    bool back() {
        if (finished())
            return false;
        if (jumpedFrom >= 0) {
            page = jumpedFrom;
            jumpedFrom = -1;
        } else if (page)
            --page;
        else
            page = int(pages.size());
        return true;
    }
    bool choose(int row) {
        if (finished() || row < 0 || row >= pages[page].count())
            return false;
        if (row == 1)
            return skip();
        ++page;
        return true;
    }
};

[[nodiscard]] inline Panel sabaraPanel(const SabaraReview &review) {
    return review.panel();
}
} // namespace betimui