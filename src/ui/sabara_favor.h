#pragma once
#include "../game/sabara_favor.h"
#include "sabara.h"

namespace betimui {
// Menu owns confirmation and History. Dispatch row hits to choose(row) and
// the footer to back(). Never append a Reunion while constructing this card.
[[nodiscard]] inline Panel sabaraFavorPanel(const tour::sabara::Menu &menu) {
    using sabara_ui::Afternoon;
    using tour::sabara::Page;
    if (menu.finished())
        return {};

    const auto &scene = menu.scene();
    const auto &history = menu.history();
    const auto band = history.visit().value();
    auto p = sabara_ui::card(band, sabara_ui::story::prepare(history, menu.record()));
    p.role = scene.jo.role;
    p.speech = scene.jo.speech;
    p.continuation = scene.jo.continuation;
    if (scene.lia)
        p.detail = "Lia ainda quer o próximo acordo por escrito.";
    else if (scene.afternoon == Afternoon::ExtraLia)
        p.detail = "A passagem extra com Lia continua valendo.";
    else
        p.detail = "A ajuda não muda o caixa da banda.";

    switch (menu.page()) {
    case Page::Offer:
        p.title = "A OUTRA ALÇA";
        p.context = "Ajudar quita o favor. Adiar mantém a pendência.";
        route::choice(p, 0, "REVISAR AJUDA A JÔ");
        route::choice(p, 1, "ADIAR E SAIR DO ENSAIO");
        break;
    case Page::Review: {
        p.title = "AJUDAR JÔ?";
        p.role = "FITA ISOLANTE   /   MONTAGEM";
        p.speech = "Carregar a caixa quita o favor com Jô.";
        p.continuation = "O caixa da banda fica igual.";
        // Lia's written agreement is independent of the favour. Preserve
        // her voice even if Nina has brought the contract from BH.
        const auto &line = scene.lia ? scene.lia : scene.context;
        if (line) {
            p.context =
                std::string(line.role.substr(0, line.role.find(' '))) + "   /   " + std::string(line.speech);
            p.detail = line.continuation;
        } else {
            p.context = "Voltar deixa a decisão em aberto.";
            p.detail.clear();
        }
        route::choice(p, 0, "VOLTAR");
        p.buttons[0].action = Command::Back;
        route::choice(p, 1, "CONFIRMAR AJUDA A JÔ");
        break;
    }
    case Page::Done:
        p.title = "FAVOR PAGO";
        p.context = "Nesta visita a Sabará não há compras.";
        route::choice(p, 0, "SAIR DO ENSAIO");
        break;
    case Page::Exit:
        return {};
    }
    return p;
}
} // namespace betimui
