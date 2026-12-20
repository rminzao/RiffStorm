#pragma once
#include "../game/contract_set.h"
#include "betim_contract.h"

// Rehearsal dialogue only. Reusing an arrangement does not sign either
// venue's contract. No line submits a tape, buys travel or credits a show.
namespace riffstorm::stage::betim::tape {
using contract::Line;
using tour::setlist::Cut;
using History = career::betim::events::History;

struct Scene {
    std::string_view title, terms;
    Line prompt{}, refusal{}, manager{}, promise{}, loan{}, selection{}, repeat{};
    bool visible() const { return !title.empty(); }
    bool operator==(const Scene &) const = default;

    [[nodiscard]] Line take(Cut cut) const {
        if (!visible())
            return {};
        constexpr auto nina = "NINA   /   BATERIA";
        switch (cut) {
        case Cut::ShortNoLongSolo:
            return {nina, "“Na curta, a gente corta onde pediram", "em BH. O solo fica de fora.”"};
        case Cut::LongFullSolo:
            return {nina, "“Quer o solo inteiro? Então deixa a fita",
                    "rodar até a última pancada no bumbo.”"};
        default:
            return {};
        }
    }
};

[[nodiscard]] inline Scene prepare(const History &history) {
    using namespace career::betim;
    using career::booking::Referral;
    const auto band = history.visit();
    const auto date = band ? band->date() : std::nullopt;
    if (!date || date->route() != career::booking::Route::Decline)
        return {};

    constexpr auto nina = "NINA   /   BATERIA";
    Scene scene;
    scene.title = "Asfalto";
    scene.terms = "Ensaio sem cachê. Não conta como show para a revanche.";
    scene.prompt = {"NINA   /   GARAGEM EM CONTAGEM", "“Caneta na mão, fita no gravador.",
                    "Qual versão de Asfalto eu anoto?”"};
    scene.repeat = {nina, "“Quer repetir? Rebobina com a caneta.", "Quero ouvir esse riff de novo, porra!”"};
    scene.selection = {nina, "“Se a fita passar na seleção de Sabará,", "a gente abre cedo, sem bis.”"};

    // A separate refusal of Dário leaves referrals open. Only returning
    // the whole book brings the musicians here. Never infer their motive.
    for (const auto &event : history.events())
        if (event.command.id == events::Id::DeclineDario)
            scene.manager = {nina, "“Primeiro o Dário rasgou a via dele.",
                             "Depois a gente devolveu o talão.”"};

    switch (band->referral()) {
    case Referral::Jo:
        scene.refusal = {nina, "“A Jô indicou a gente pra Divinópolis.", "A data ficou pra outra banda.”"};
        break;
    case Referral::Beto:
        scene.refusal = {nina, "“O Beto arrumou a data em Sete Lagoas.", "A gente abriu mão da bilheteria.”"};
        break;
    case Referral::None:
        scene.refusal =
            band->initialResult() == career::betim::Result::Lost
                ? Line{nina, "“A Jô ganhou o sábado e a Lia tocou.", "A única oferta era do Dário.”"}
                : Line{nina, "“A indicação caiu naquele sábado.", "A gente recusou a única data, em BH.”"};
        break;
    }
    if (band->liaWantsWrittenDeal())
        scene.promise = {nina, "“Cê quebrou a promessa. A Lia quer", "o próximo acordo por escrito.”"};
    else if (band->ninaTrustDelta() > 0)
        scene.promise = {nina, "“Cê deu sua palavra e cumpriu.", "A Lia estreou no sábado.”"};
    else if (band->answer() == career::betim::Reply::PromiseSaturday &&
             band->initialResult() == career::betim::Result::Lost)
        scene.promise = {nina, "“Foi a Jô que escolheu o horário.", "A promessa acabou no duelo.”"};

    if (band->owesJo())
        scene.loan = {nina, "“Cê foi pra rádio. E o favor da caixa?",
                      "Ainda falta ajudar a Jô na montagem.”"};
    else if (band->exitChoice() == Exit::LoadGear)
        scene.loan = {nina, "“A caixa era da Jô. Cê ficou pra", "carregar e acertou o favor em Betim.”"};
    return scene;
}
} // namespace riffstorm::stage::betim::tape
