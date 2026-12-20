#pragma once
#include "betim_scene.h"
#include <utility>

// Same controls as the cut scenes. These menus are dispatched by row, not by
// scene command. Skip marks a selectable row for Panel::count and draw.
namespace betimui {
namespace route {
inline void choice(Panel &p, int row, std::string label) {
    p.buttons[row].action = Command::Skip;
    p.buttons[row].text = std::move(label);
}

inline Panel card(const career::State &band, career::booking::Cents cash, int reputation) {
    Panel p;
    p.visible = true;
    p.cash = money(cash);
    p.stats = "Reputação   " + std::to_string(reputation) + "     /     Entrosamento   " +
              std::to_string(band.chemistry);
    p.guitar = band.guitar == 2 ? "Guitarra 02 · Captador duplo" : "Guitarra 01 · Seis cordas usadas";
    return p;
}

// A new stage's amp is a contract requirement. It does not depend on
// which parts the band bought or which amp it borrowed in Betim.
inline std::string_view stageAmp(tour::setlist::Amplifier source) {
    using tour::setlist::Amplifier;
    if (source == Amplifier::House)
        return "AMPLIFICADOR DA CASA";
    if (source == Amplifier::Band)
        return "AMPLIFICADOR DA BANDA";
    return {};
}

inline std::string openingTime(const career::betim::Visit &visit) {
    return visit.slot() == career::betim::Slot::Saturday ? "SÁBADO ÀS 22H" : "DOMINGO ÀS 16H";
}

inline std::string reais(int amount) {
    return money(career::booking::Cents{amount} * 100);
}
} // namespace route

inline Panel transportPanel(const career::itinerary::Plan &plan) {
    using enum career::itinerary::Transport;
    const auto van = plan.preview(Van);
    const auto beto = plan.preview(LeaveWithBeto);
    // Both offers are affordable on every completed chapter-one route.
    if (plan.transport() || !van || !beto)
        return {};
    const auto band = plan.chapter();
    auto p = route::card(band, career::booking::Cents{plan.balance()} * 100, band.reputation);
    p.amp = "TRANSPORTE A DEFINIR";
    p.title = "NA CALÇADA DO BAR";
    p.place = "CONTAGEM, MG     •     2006";
    p.role = "NINA   /   SAÍDA DO BAR, 00h40";
    p.speech = "“Porra. A gente vendeu o bar inteiro e vai voltar";
    p.continuation = "a pé com uma bateria?”";
    p.context = "De perua, a banda passa o som primeiro em Betim.";
    p.detail = "Beto guarda a caixa até amanhã, ao meio-dia.";
    route::choice(
        p, 0, "PERUA    /    " + route::reais(van->cost) + "    /    SOBRAM " + route::reais(van->balance));
    route::choice(p, 1, "DEIXAR COM BETO    /    FICAM " + route::reais(beto->balance));
    return p;
}

inline Panel ampPanel(const career::betim::Visit &visit) {
    if (visit.amp())
        return {};
    const auto plan = visit.journey();
    const auto ride = *plan.transport();
    auto p = route::card(plan.chapter(), visit.balance(), visit.reputation());
    p.amp = ride.loanOffered() ? "CAIXA GUARDADA COM BETO" : "CAIXA DA BANDA EM BETIM";
    p.title = "QUAL AMPLIFICADOR?";
    route::choice(p, 0, "USAR A CAIXA DA BANDA");
    if (ride.loanOffered()) {
        p.place = "CONTAGEM, MG     •     2006";
        p.role = "JÔ VIANA   /   NO BAR, AO MEIO-DIA";
        p.speech = "“O Beto guardou a tua caixa. Se quiser a minha,";
        p.continuation = "pega a outra alça comigo depois do show.”";
        p.context = "Transporte   " + route::reais(ride.cost) + "     /     A caixa de Jô é emprestada.";
        p.detail = "Quem for à rádio em vez de ajudar fica devendo o favor.";
        route::choice(p, 1, "PEGAR A CAIXA DE JÔ EMPRESTADA");
    } else {
        p.role = "NINA   /   BETIM, DUAS SEMANAS DEPOIS";
        p.speech = "“Chegamos primeiro. Liga aí, quero ouvir esse riff.”";
        p.context = "Perua de Contagem   /   " + route::reais(ride.cost) + " já descontados.";
        p.detail = "A guitarra e a caixa da banda chegaram juntas.";
    }
    return p;
}

inline Panel receiptPanel(const career::betim::Visit &visit) {
    using namespace career::betim;
    using career::booking::Referral;
    // Only at the opening. Later purchases and contracts also affect balance
    // and must never be included in this show's fee.
    if (!visit.openingPlayed() || visit.hasPedal() || visit.hasConnector() || visit.date())
        return {};
    const auto plan = visit.journey();
    const auto paid = visit.balance() - career::booking::Cents{plan.balance()} * 100;
    auto p = route::card(plan.chapter(), visit.balance(), visit.reputation());
    p.title = "ACERTO DO SHOW";
    // This standalone receipt identifies what was used at the opening.
    p.amp = tour::gear::project(visit).betim == Amp::Jo ? "AMPLIFICADOR DE JÔ" : "AMPLIFICADOR DA BANDA";
    p.role = "ABERTURA   /   " + route::openingTime(visit);
    p.speech = "Cachê pago   " + money(paid) + "     /     Transporte já descontado   " +
               route::reais(plan.transport()->cost);
    const int trust = visit.ninaTrustDelta();
    if (trust)
        p.continuation = std::string(trust > 0 ? "Promessa cumprida" : "Promessa quebrada") +
                         "   /   Confiança da Nina   " + (trust > 0 ? "+" : "") + std::to_string(trust);
    else
        p.continuation = visit.answer() == Reply::PromiseSaturday
                             ? "Jô venceu. A promessa do sábado perdeu a validade."
                             : "A banda ensaiou com Lia sem prometer o sábado.";
    p.context = visit.referral() == Referral::Jo     ? "Jô indicou a banda para o festival em Divinópolis."
                : visit.referral() == Referral::Beto ? "Beto indicou a banda para tocar em Sete Lagoas."
                : visit.liaWantsWrittenDeal()        ? "Sem indicação. Lia quer o próximo acordo por escrito."
                                                     : "Sem indicação. Jô ficou com o sábado.";
    p.detail = !visit.exitChoice()                    ? "A banda ainda vai decidir como sair do galpão."
               : visit.owesJo()                       ? "Rádio   /   +3 de reputação. Favor a Jô pendente."
               : visit.exitChoice() == Exit::LoadGear ? "A banda ajudou Jô com a caixa. Bancada liberada."
               : visit.exitChoice() == Exit::Radio    ? "Rádio   /   +3 de reputação. Bancada liberada."
                                                      : "Volta sem entrevista. Bancada liberada.";
    p.buttons[0].action = Command::Back;
    p.buttons[0].text = "SAIR DO ENSAIO";
    return p;
}
} // namespace betimui
