#pragma once
#include "../game/contract_settlement.h"
#include "betim_route.h"

// Call only for a validated, completed performance. The card shows cash
// now. The receipt separately reports the deposit and the whole trip's net.
namespace betimui {
[[nodiscard]] inline Panel settlementPanel(const tour::settlement::Controller &controller,
                                           bool sabaraReady = false) {
    using career::booking::Route;
    using tour::settlement::Page;
    if (controller.page() == Page::Exit)
        return {};
    const bool paid = controller.page() == Page::Paid;
    const auto visit = controller.visit();
    const auto r = controller.receipt();
    auto p = route::card(visit.journey().chapter(), controller.balance(), visit.reputation());
    p.amp = tour::gear::project(visit).label;
    p.title = paid ? "ACERTO CONFIRMADO" : "CONFERIR O ACERTO";
    p.context = std::string(paid ? "Líquido registrado   " : "Líquido a receber   ") + money(r.payout());
    p.detail = std::string(paid ? "Caixa após o acerto   " : "Caixa se confirmar   ") + money(r.balance);
    switch (r.route) {
    case Route::Divinopolis:
        p.place = "DIVINÓPOLIS, MG   •   2006";
        p.role = "SHOW CONCLUÍDO   /   FESTIVAL";
        p.speech = "Cachê garantido   " + money(r.gross) + "    /    Sem comissão";
        break;
    case Route::SeteLagoas: {
        const auto tally = controller.tally().value();
        p.place = "SETE LAGOAS, MG   •   2006";
        p.role = "SHOW CONCLUÍDO   /   BILHETERIA";
        p.speech = "Pagantes   " + std::to_string(tally.payers) + "    /    Cortesias   " +
                   std::to_string(tally.courtesies);
        p.amp = "PAGOS   /   PRÉ-VENDA " + std::to_string(tally.advancePaid) + "   /   PORTA " +
                std::to_string(tally.doorPaid);
        p.context += "    /    " + money(career::booking::quote(r.route).perPayer) + " por pagante";
        break;
    }
    case Route::BeloHorizonte:
        p.place = "BELO HORIZONTE   •   2006";
        p.role = "SHOW CONCLUÍDO   /   CONTRATO DE UMA NOITE";
        p.speech =
            "Cachê garantido   " + money(r.gross) + "    /    Comissão de Dário   " + money(r.commission);
        break;
    case Route::Decline:
        return {};
    }
    // The journey came out of the balance at departure. Never deduct it
    // from the confirmation amount, even after an unprofitable show.
    p.continuation = r.travel ? "Viagem já paga   " + money(r.travel) : "Viagem por conta da casa";
    const auto net = r.result();
    p.continuation += "    /    Resultado   ";
    if (net)
        p.continuation += net > 0 ? "+" : "−";
    p.continuation += money(net < 0 ? -net : net);
    if (paid) {
        const bool next = sabaraReady && (r.route == Route::BeloHorizonte || r.route == Route::Divinopolis);
        route::choice(p, 0, next ? "SEGUIR PARA SABARÁ" : "SAIR DO ENSAIO");
    } else {
        route::choice(p, 0, "VOLTAR");
        p.buttons[0].action = Command::Back;
        route::choice(p, 1, "CONFIRMAR ACERTO    /    " + money(r.payout()));
    }
    return p;
}
} // namespace betimui