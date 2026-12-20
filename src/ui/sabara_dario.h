#pragma once
#include "../game/sabara_dario.h"
#include "sabara.h"

namespace betimui {
// The next encounter belongs to the host. Leaving this conversation neither
// accepts a date nor settles a second fee for the Belo Horizonte show.
[[nodiscard]] inline Panel sabaraDarioPanel(const tour::sabara::dario::Menu &menu) {
    using tour::sabara::dario::Choice;
    using tour::sabara::dario::Page;
    if (menu.finished())
        return {};

    const auto &history = menu.history();
    auto p = sabara_ui::card(history.visit().value(), sabara_ui::story::prepare(history));
    constexpr auto dario = "DÁRIO   /   EMPRESÁRIO";
    constexpr auto nina = "NINA   /   BATERIA";
    switch (menu.page()) {
    case Page::Offer:
        p.title = "A SEGUNDA VIA";
        p.role = dario;
        p.speech = "“Tá certo, Nina. Minha parte era só em BH.";
        p.continuation = "Posso falar da próxima praça?”";
        p.context = "Nina mostrou a segunda via. Dário retirou a cobrança.";
        p.detail = "Voltar encerra a conversa sem responder.";
        route::choice(p, 0, "OUVIR A PROPOSTA DE DÁRIO");
        route::choice(p, 1, "DISPENSAR DÁRIO");
        break;

    case Page::Review: {
        const bool listen = menu.review() == Choice::Listen;
        p.title = listen ? "OUVIR DÁRIO?" : "DISPENSAR DÁRIO?";
        p.role = nina;
        if (listen) {
            p.speech = "“Quer ouvir o homem? Eu seguro a caneta.";
            p.continuation = "Vai que ele assina até no meu bumbo.”";
            p.context = "Ouvir a proposta não fecha outra data.";
        } else {
            p.speech = "“Quer que eu despache o Dário?";
            p.continuation = "A baqueta ainda tá aqui, ó.”";
            p.context = "A banda dispensa Dário sem ouvir a proposta.";
        }
        p.detail = "Voltar deixa a pergunta em aberto.";
        route::choice(p, 0, "VOLTAR");
        p.buttons[0].action = Command::Back;
        route::choice(p, 1, listen ? "CONFIRMAR E OUVIR" : "CONFIRMAR E DISPENSAR");
        break;
    }

    case Page::Heard:
    case Page::Dismissed:
        if (menu.page() == Page::Heard) {
            p.title = "O SOLO INTEIRO";
            p.role = dario;
            p.speech = "“E se a gente achar uma casa onde caiba";
            p.continuation = "aquele solo que cês cortaram em BH?”";
            p.context = "A banda ouviu a proposta. Nenhuma data fechada.";
        } else {
            p.title = "PODE GUARDAR";
            p.role = nina;
            p.speech = "“Guarda o carbono, Dário. Hoje o único";
            p.continuation = "papel que eu quero é o repertório.”";
            p.context = "A banda dispensou Dário sem ouvir a proposta.";
        }
        p.detail = "Voltar encerra a conversa e mantém a resposta.";
        route::choice(p, 0, "CONTINUAR");
        break;

    case Page::Exit:
        return {};
    }
    return p;
}
} // namespace betimui
