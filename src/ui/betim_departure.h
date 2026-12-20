#pragma once
#include "../game/betim_departure.h"
#include "../stage/betim_departure.h"
#include "betim_route.h"

// Dispatch the selected row to Controller::choose and the footer to back().
// No event is appended by a preview or by a redraw after arrival.
namespace betimui {
namespace departure_ui {
namespace scene = riffstorm::stage::betim::departure;
using career::booking::Route;
using scene::Moment;
using tour::departure::Page;

inline void say(Panel &p, const career::betim::Visit &v, Moment moment) {
    const auto text = scene::line(v, moment);
    p.role = text.role;
    p.speech = text.speech;
    p.continuation = text.continuation;
}

inline std::string reminder(const career::betim::Visit &v) {
    if (v.liaWantsWrittenDeal())
        return v.owesJo() ? "Favor a Jô pendente. Lia quer tudo por escrito."
                          : "Lia quer o próximo acordo por escrito.";
    if (v.owesJo())
        return v.date()->route() == Route::Divinopolis ? "A montagem com Jô coincide com a passagem de Lia."
                                                       : "Ainda falta ajudar Jô em Sabará.";
    if (v.ninaTrustDelta() > 0)
        return "Nina lembra que você cumpriu a promessa a Jô.";
    if (v.exitChoice() == career::betim::Exit::LoadGear)
        return "A banda já ajudou Jô em Betim.";
    return {};
}
} // namespace departure_ui

[[nodiscard]] inline Panel departurePanel(const tour::departure::Controller &c, bool repertoireReady = false,
                                          bool tapeReady = false) {
    using namespace departure_ui;
    using Key = tour::departure::Command;
    const auto page = c.page();
    if (page == Page::Exit)
        return {};
    const auto v = c.visit();
    auto p = route::card(v.journey().chapter(), c.balance(), v.reputation());
    const auto cost = money(c.terms().travel);
    const auto city = c.route() == Route::Divinopolis  ? "DIVINÓPOLIS"
                      : c.route() == Route::SeteLagoas ? "SETE LAGOAS"
                                                       : "BELO HORIZONTE";
    p.place = "CONTAGEM, MG     •     2006";
    const auto gear = tour::gear::project(v);
    p.amp = c.route() == Route::Decline ? gear.label : route::stageAmp(gear.contract);

    switch (page) {
    case Page::Preview: {
        p.title = std::string("PRA ") + city;
        say(p, v, Moment::Pack);
        // Use the two supporting rows for Nina's aside while loading the van.
        for (auto moment : {Moment::Gear, Moment::Favor, Moment::Saturday})
            if (const auto note = scene::line(v, moment)) {
                p.context = std::string(note.role.substr(0, note.role.find(' '))) + "   /   " +
                            std::string(note.speech);
                p.detail = note.continuation;
                break;
            }
        if (p.context.empty()) {
            p.context = "A data está assinada. A banda ainda não saiu.";
            p.detail = "Confira o caixa antes de pegar a estrada.";
        }
        break;
    }
    case Page::Confirm:
        p.title = "PEGAR A ESTRADA?";
        say(p, v, Moment::Confirm);
        p.context = "Viagem   " + cost + "    /    Caixa após a saída   " + money(c.afterTravel());
        p.detail = "O acerto do show fica para depois de tocar.";
        break;
    case Page::Arrived:
        p.place = std::string(city) + "   •   2006";
        if (c.route() == Route::SeteLagoas) {
            // Capacity is contractual. Without verified stubs the count is unknown.
            p.title = "PORTARIA PENDENTE";
            p.role =
                "NINA   /   LIMITE DE " + std::to_string(c.terms().capacity) + "   /   PÚBLICO A CONFERIR";
            p.speech = "“Asfalto com o solo inteiro, porra! Ô, porteiro!";
            p.continuation = "Antecipada e porta, cada canhoto uma vez só.”";
            p.context = "Viagem paga   " + cost + "   /   Cortesia ocupa vaga e não rende.";
            p.notice = "Voltar encerra o ensaio. A carreira salva não muda.";
        } else {
            p.title = c.route() == Route::Divinopolis ? "NO FESTIVAL" : "NA COXIA";
            say(p, v, Moment::Arrival);
            p.context = "Viagem   " + cost + "    /    A banda ainda não tocou.";
        }
        p.detail = reminder(v);
        if (p.detail.empty())
            p.detail = c.terms().perPayer ? "O acerto depende dos ingressos pagos."
                                          : "O cachê ainda não entrou no caixa.";
        break;
    case Page::Declined:
        p.title = "FITA DA GARAGEM";
        say(p, v, Moment::Garage);
        p.context = "Sem viagem nem cachê. A fita não conta como show.";
        p.detail = reminder(v);
        if (p.detail.empty())
            p.detail = "A data ficou para outra banda.";
        break;
    case Page::Exit:
        return {};
    }
    for (int row = 0; row < c.count(); ++row)
        switch (c.command(row)) {
        case Key::Review:
            route::choice(p, row, "CONFERIR A VIAGEM    /    " + cost);
            break;
        case Key::Back:
            route::choice(p, row, "VOLTAR");
            p.buttons[row].action = Command::Back;
            break;
        case Key::Depart:
            route::choice(p, row, std::string("SAIR PARA ") + city + "    /    " + cost);
            break;
        case Key::Done:
            if (tapeReady && page == Page::Declined && c.route() == Route::Decline) {
                route::choice(p, row, "ENSAIAR A FITA");
                break;
            }
            route::choice(p, row,
                          c.route() == Route::Divinopolis                        ? "IR À PASSAGEM DE SOM"
                          : repertoireReady && c.route() == Route::BeloHorizonte ? "CONFERIR REPERTÓRIO"
                                                                                 : "SAIR DO ENSAIO");
            break;
        case Key::None:
            break;
        }
    return p;
}
} // namespace betimui