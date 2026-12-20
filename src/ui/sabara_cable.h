#pragma once
#include "../game/sabara_cable.h"
#include "sabara.h"

namespace betimui {
// Rows belong to Menu::choose. In Lent the single row inspects the tape,
// whereas the footer calls Menu::back and leaves the loan unresolved.
[[nodiscard]] inline Panel sabaraCablePanel(const tour::sabara::cable::Menu &menu) {
    using tour::sabara::cable::Choice;
    using tour::sabara::cable::Page;
    if (menu.finished())
        return {};

    const auto &history = menu.history();
    auto p = sabara_ui::card(history.visit().value(), sabara_ui::story::prepare(history, menu.record()));
    switch (menu.page()) {
    case Page::Offer: {
        const auto &request = menu.prompt();
        p.title = "A FITA VERMELHA";
        p.role = request.role;
        p.speech = request.speech;
        p.continuation = request.continuation;
        p.context = "É o cabo que a banda reformou em Betim.";
        p.detail = "Revise a resposta antes de confirmar.";
        route::choice(p, 0, "EMPRESTAR O CABO");
        route::choice(p, 1, "GUARDAR O CABO");
        break;
    }
    case Page::Review: {
        const bool lend = menu.review() == Choice::Lend;
        p.title = lend ? "EMPRESTAR O CABO?" : "GUARDAR O CABO?";
        p.role = "NINA   /   BATERIA";
        if (lend) {
            p.speech = "“Lembra da fita no plugue? Se for emprestar,";
            p.continuation = "confere a marca na hora de pegar de volta.”";
            p.context = "A outra banda fica com o cabo por enquanto.";
        } else {
            p.speech = "“A gente acabou de arrumar esse cabo.";
            p.continuation = "Quer deixar no nosso estojo?”";
            p.context = "O cabo fica com a Fita Isolante.";
        }
        p.detail = "Voltar deixa a resposta em aberto.";
        route::choice(p, 0, "VOLTAR");
        p.buttons[0].action = Command::Back;
        route::choice(p, 1, lend ? "CONFIRMAR EMPRÉSTIMO" : "CONFIRMAR QUE O CABO FICA");
        break;
    }
    case Page::Lent:
        p.title = "CABO EMPRESTADO";
        p.role = "NINA   /   BATERIA";
        p.speech = "“Olha a pilha de cabo preto aí no chão.";
        p.continuation = "Bora procurar o da fita vermelha?”";
        p.context = "O cabo foi emprestado à outra banda.";
        p.detail = "Voltar encerra sem confirmar a devolução.";
        route::choice(p, 0, "CONFERIR A FITA COM NINA");
        break;
    case Page::Kept:
        p.title = "O CABO FICA";
        p.role = "VOCÊ   /   GUITARRA";
        p.speech = "“Foi mal, a gente precisa desse aqui.";
        p.continuation = "Já deu uma trabalheira pra pôr ele de pé.”";
        p.context = "A Fita Isolante guardou o cabo no estojo.";
        route::choice(p, 0, "SAIR DO ENSAIO");
        break;
    case Page::Returned:
        p.title = "CABO DE VOLTA";
        p.role = "NINA   /   BATERIA";
        p.speech = "“Ó a fita vermelha no plugue! É o nosso.";
        p.continuation = "Agora enrola essa porra direito.”";
        p.context = "Nina reconheceu a marca. A banda recuperou o cabo.";
        route::choice(p, 0, "SAIR DO ENSAIO");
        break;
    case Page::Exit:
        return {};
    }
    return p;
}
} // namespace betimui
