#pragma once
#include "../stage/festival.h"
#include "betim_route.h"

// Render only the afternoon in Divinópolis. The host owns menu focus,
// confirmation and history. The first row of any review cancels the review.
namespace betimui {
[[nodiscard]] inline Panel festivalPanel(const career::betim::festival::Session &session,
                                         std::optional<career::betim::festival::Choice> review = std::nullopt,
                                         bool repertoireReady = false) {
    namespace stage = riffstorm::stage::betim::festival;
    using stage::Cut;
    const auto frame = stage::frame(session, review);
    if (!frame.visible())
        return {};
    const auto v = session.visit();
    auto p = route::card(v.journey().chapter(), session.balance(), v.reputation());
    p.amp = route::stageAmp(tour::gear::project(v).contract);
    p.place = "DIVINÓPOLIS, MG   •   2006";
    p.role = frame.line.role;
    p.speech = frame.line.speech;
    p.continuation = frame.line.continuation;
    p.context = frame.context;
    p.detail = frame.detail;
    switch (frame.cut) {
    case Cut::Clash:
        p.title = "UM HORÁRIO SÓ";
        route::choice(p, 0, "AJUDAR JÔ NA MONTAGEM");
        route::choice(p, 1, "PASSAGEM EXTRA COM LIA");
        break;
    case Cut::Free:
        p.title = "ANTES DA PASSAGEM";
        route::choice(p, 0, "PASSAGEM EXTRA COM LIA");
        break;
    case Cut::ReviewJo:
    case Cut::ReviewLia: {
        const bool jo = frame.cut == Cut::ReviewJo;
        p.title = jo ? "MONTAR COM JÔ?" : "ENSAIAR COM LIA?";
        route::choice(p, 0, "VOLTAR");
        p.buttons[0].action = Command::Back;
        route::choice(p, 1, jo ? "CONFIRMAR A MONTAGEM COM JÔ" : "CONFIRMAR A PASSAGEM COM LIA");
        break;
    }
    case Cut::Helped:
    case Cut::Rehearsed:
        p.title = frame.cut == Cut::Helped ? "PALCO MONTADO" : "O BAIXO DE LIA";
        route::choice(p, 0, repertoireReady ? "CONFERIR REPERTÓRIO" : "SAIR DO ENSAIO");
        break;
    case Cut::Hidden:
        return {};
    }
    return p;
}
} // namespace betimui