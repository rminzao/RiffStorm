#pragma once
#include "../game/betim_table.h"
#include "../game/workshop_budget.h"
#include "../stage/betim_contract.h"
#include "betim_route.h"
#include "sete_preview.h"

// The controller owns the menu history, decisions and workshop board. As for
// the travel cards, send clicked row indices to choose() and the footer to back().
namespace betimui {
namespace table_ui {
namespace dialogue = riffstorm::stage::betim::contract;
using career::betim::Visit;
using career::betim::workshop::Block;
using career::betim::workshop::Option;
using career::booking::Route;
using dialogue::Line;
using dialogue::Moment;
using Task = career::betim::workshop::Action;
using Key = tour::table::Command;
using Page = tour::table::Page;

inline void say(Panel &p, Line text) {
    p.role = text.role;
    p.speech = text.speech;
    p.continuation = text.continuation;
}

inline std::string quote(Line text) {
    return std::string(text.role.substr(0, text.role.find(' '))) + "   /   " + std::string(text.speech);
}

inline const char *city(Route route) {
    switch (route) {
    case Route::BeloHorizonte:
        return "BELO HORIZONTE";
    case Route::Divinopolis:
        return "DIVINÓPOLIS";
    case Route::SeteLagoas:
        return "SETE LAGOAS";
    case Route::Decline:
        return "CONTAGEM";
    }
    return "";
}

inline std::string rowText(Key key, const std::optional<Option> &focus) {
    switch (key) {
    case Key::Bench:
        return "IR À BANCADA DE JÔ";
    case Key::Guitar:
        return "VER EQUIPAMENTOS";
    case Key::Pedal:
        return "PEDAL DE VOLUME";
    case Key::Connector:
        return "CONECTOR DO CABO";
    case Key::Pool:
        return "IR À MESA DE SINUCA";
    case Key::Offers:
        return "VER PROPOSTAS";
    case Key::Divinopolis:
        return "DIVINÓPOLIS    /    INDICAÇÃO DE JÔ";
    case Key::SeteLagoas:
        return "SETE LAGOAS    /    CONTATO DE BETO";
    case Key::BeloHorizonte:
        return "BELO HORIZONTE    /    DÁRIO";
    case Key::Review:
        return "REVISAR ANTES DE ASSINAR";
    case Key::Simulate:
        return "SIMULAR A BILHETERIA";
    case Key::Refusals:
        return "VER OPÇÕES DE RECUSA";
    case Key::RefuseDario:
        return "DISPENSAR SÓ O DÁRIO";
    case Key::RefuseAll:
        return "FICAR EM CONTAGEM";
    case Key::Buy:
        return std::string(focus->action == Task::Pedal ? "MONTAR O PEDAL" : "REFORMAR O CONECTOR") +
               "    /    " + money(focus->cost);
    case Key::Sign:
        return std::string("ASSINAR    /    ") + city(*focus->route);
    case Key::DeclineDario:
        return "CONFIRMAR    /    DISPENSAR DÁRIO";
    case Key::DeclineAll:
        return "DEVOLVER O TALÃO E RECUSAR TUDO";
    case Key::Done:
        return focus->route == Route::Decline ? "VOLTAR À GARAGEM" : "PREPARAR A VIAGEM";
    case Key::Back:
        return "VOLTAR";
    case Key::None:
        break;
    }
    return {};
}

inline std::string itemState(const Option &item) {
    switch (item.block) {
    case Block::None:
        return money(item.cost);
    case Block::Owned:
        return item.action == Task::Pedal ? "Pedal montado" : "Conector reformado";
    case Block::Blueprint:
        return "Vença Jô para conseguir o projeto.";
    case Block::Favor:
        return "Falta ajudar Jô com a caixa.";
    case Block::Cash:
        return "Falta dinheiro para a montagem.";
    default:
        return "Bancada fechada.";
    }
}

inline void equipment(Panel &p, const Visit &v, const Option &item,
                      const career::betim::workshop::Board &board) {
    const bool pedal = item.action == Task::Pedal;
    p.title = pedal ? "PEDAL DE VOLUME" : "CONECTOR DO CABO";
    say(p, dialogue::line(v, pedal ? Moment::Pedal : Moment::Connector));
    if (const auto estimate = tour::workshop::budget(board, item.action)) {
        const auto left = money(estimate->afterPurchase);
        if (!estimate->bh && !estimate->referral) {
            p.context = "Custo agora   /   " + money(item.cost);
            p.detail = "Se confirmar, sobram " + left + " no caixa.";
            return;
        }
        // Keep the live band balance untouched. Arrival is before the show.
        p.context = "Após a compra   " + left + "   /   Custo da peça   " + money(item.cost);
        p.detail = "Após a ida   ";
        if (estimate->bh)
            p.detail += "BH " + money(estimate->bh->balance);
        if (estimate->referral) {
            if (estimate->bh)
                p.detail += "   /   ";
            p.detail += estimate->referral->route == Route::Divinopolis ? "Divinópolis " : "Sete Lagoas ";
            p.detail += money(estimate->referral->balance);
        }
    } else {
        p.context = itemState(item);
        p.detail =
            item.block == Block::Owned ? "O valor já saiu do caixa." : "A banda pode seguir sem essa peça.";
    }
}

inline std::string net(career::booking::Cents value) {
    return value < 0 ? "−" + money(-value) : money(value);
}

// The low/high figures include the trip. No audience estimate is substituted
// for paid admissions. Signing never changes the band's current balance.
inline void terms(Panel &p, const Option &option) {
    const auto &t = option.terms;
    if (t.perPayer) {
        p.context = "Viagem " + money(t.travel) + "   /   " + money(t.perPayer) + " por pagante   /   Até " +
                    std::to_string(t.capacity);
        p.detail = "De " + net(option.minNet) + " a " + net(option.maxNet) + ". Empata com " +
                   std::to_string(option.breakEven) + " pagantes.";
        p.amp = "SEM GARANTIA   /   SEM ADIANTAMENTO";
    } else {
        p.context = "Garantia   " + money(t.guarantee) + "   /   Viagem   " + money(t.travel);
        if (t.commission)
            p.context += "   /   Dário   " + money(t.commission);
        p.detail = "Depois do show e das despesas, sobram " + net(option.minNet) + ".";
        p.amp = "SEM ADIANTAMENTO";
    }
}

inline void table(Panel &p, const Visit &v) {
    p.title = "MESA DE SINUCA";
    say(p, dialogue::line(v, Moment::Table));
    const auto word = dialogue::line(v, Moment::Saturday);
    p.context = quote(word);
    p.detail = word.continuation;
}

inline void papers(Panel &p, const Visit &v) {
    p.title = "UMA DATA SÓ";
    if (const auto refusal = dialogue::line(v, Moment::DeclinedDario)) {
        say(p, refusal);
        p.context = "Dário saiu da negociação.";
        p.detail = "A banda pode fechar a data por conta própria.";
    } else {
        say(p, dialogue::line(v, Moment::Carbon));
        p.context = quote(dialogue::line(v, Moment::Dario));
        p.detail = quote(dialogue::line(v, Moment::Nina));
    }
}

inline void refusals(Panel &p, const Visit &v, Page page, bool referred) {
    if (page == Page::Refusals) {
        p.title = "RECUSAR PROPOSTAS";
        say(p, dialogue::line(v, Moment::Lia));
        p.context =
            referred ? "Dispensar Dário mantém a indicação em aberto." : "Dário trouxe a única proposta.";
        if (!v.canChoose(Route::BeloHorizonte))
            p.context = "Dário já saiu da negociação.";
        p.detail = "Devolver o talão libera a data para outra banda.";
    } else if (page == Page::RefuseDario) {
        p.title = "DISPENSAR DÁRIO?";
        say(p, dialogue::line(v, Moment::DeclineDario));
        p.context = "A banda abre mão da data em Belo Horizonte.";
        p.detail = referred ? "A indicação continua valendo." : "Não sobra outra proposta para esta data.";
    } else if (page == Page::RefusedDario) {
        p.title = "SEM EMPRESÁRIO";
        say(p, dialogue::line(v, Moment::DeclinedDario));
        p.context = referred ? "A banda ainda pode aceitar a indicação." : "Não há outra proposta.";
        p.detail = "Sem comissão para Dário.";
    } else {
        p.title = "RECUSAR TUDO?";
        say(p, dialogue::offer(v, Route::Decline));
        p.context = "A data vai para outra banda. Sem viagem nem cachê.";
        p.detail =
            v.owesJo() ? "O favor da caixa continua pendente." : "A fita de ensaio não conta como show.";
    }
}
} // namespace table_ui

[[nodiscard]] inline Panel tablePanel(const tour::table::Controller &controller) {
    using namespace table_ui;
    const auto page = controller.page();
    if (page == Page::Exit)
        return {};
    const auto v = controller.visit();
    const auto &board = controller.board();
    const auto focus = controller.focus();
    const bool referred = board.get(Task::Divinopolis).available() || board.get(Task::SeteLagoas).available();
    auto p = page == Page::Receipt ? receiptPanel(controller.opening())
                                   : route::card(v.journey().chapter(), board.balance, v.reputation());
    p.cash = money(board.balance);
    p.amp = tour::gear::project(v).label;
    switch (page) {
    case Page::Receipt: {
        // The ride is already paid on arrival. Only workshop purchases can
        // change the cash between the opening and this return to the receipt.
        const auto &opening = controller.opening();
        p.role =
            route::openingTime(opening) + " / Caixa ao chegar " + route::reais(opening.journey().balance());
        const auto spent = opening.balance() - board.balance;
        if (spent > 0)
            p.role += " / Peças −" + money(spent);
        break;
    }
    case Page::Bench:
        p.title = "BANCADA DE JÔ";
        say(p, dialogue::line(v, Moment::Bench));
        p.context = v.benchOpen() ? "Bancada liberada. Confira as peças antes de comprar."
                                  : "Bancada fechada até ajudar Jô na montagem.";
        p.detail = v.hasBlueprint() ? "A banda já tem o projeto do pedal de volume."
                                    : "O projeto do pedal vem com a vitória no duelo.";
        break;
    case Page::Guitar:
        p.title = "EQUIPAMENTO";
        say(p, dialogue::line(v, Moment::Garage));
        p.context = "Pedal   /   " + itemState(board.get(Task::Pedal));
        p.detail = "Conector   /   " + itemState(board.get(Task::Connector));
        break;
    case Page::Pedal:
    case Page::Connector:
        equipment(p, v, *focus, board);
        break;
    case Page::Pool:
        table(p, v);
        break;
    case Page::Offers:
        papers(p, v);
        break;
    case Page::Simulation:
        return setePreviewPanel(controller.simulation());
    case Page::Offer:
    case Page::Confirm:
        p.title = page == Page::Confirm ? "ASSINAR A DATA?" : city(*focus->route);
        say(p, dialogue::offer(v, *focus->route));
        terms(p, *focus);
        break;
    case Page::Refusals:
    case Page::RefuseDario:
    case Page::RefusedDario:
    case Page::RefuseAll:
        refusals(p, v, page, referred);
        break;
    case Page::Closed:
        p.title = board.selected == Route::Decline ? "DE VOLTA À GARAGEM" : "DATA ASSINADA";
        say(p, dialogue::line(v, Moment::Signed));
        if (board.selected == Route::Decline) {
            p.context = "Sem viagem, comissão ou cachê.";
            p.detail =
                v.owesJo() ? "O favor a Jô continua pendente." : "A banda vai gravar a fita para Sabará.";
        } else {
            terms(p, *focus);
            p.amp = "ASSINATURA   /   SEM ADIANTAMENTO";
        }
        break;
    case Page::Exit:
        return {};
    }
    for (int i = 0; i < controller.count(); ++i) {
        const auto key = controller.command(i);
        route::choice(p, i, rowText(key, focus));
        if (key == Key::Back)
            p.buttons[i].action = Command::Back;
    }
    return p;
}
} // namespace betimui
