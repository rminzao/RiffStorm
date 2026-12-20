#pragma once
#include "sabara.h"

namespace riffstorm::stage::betim::sabara {
// The garage tape has no submitted/accepted event. A rehearsal sheet in
// Contagem does not put the band backstage in Sabará.
enum class Favor { BeforeShow, TapePending, OwnGear, PaidBetim, PaidDivinopolis, Pending, PaidSabara };

struct Reunion {
    Favor status = Favor::BeforeShow;
    Afternoon afternoon = Afternoon::NotApplicable;
    bool rejectedMemory = false;
    Line context{}, jo{}, lia{};
    std::string_view consequence{};

    bool visible() const { return status != Favor::BeforeShow && status != Favor::TapePending; }

    // The host may present this action. Only an explicit confirmation on
    // the current history should record it. Deferring emits no event.
    [[nodiscard]] std::optional<career::betim::events::Command> help() const {
        if (status != Favor::Pending)
            return std::nullopt;
        return career::betim::events::Command{career::betim::events::Id::Reunion};
    }
    bool operator==(const Reunion &) const = default;
};

[[nodiscard]] inline Reunion reunion(const History &history,
                                     const std::optional<Record> &memory = std::nullopt) {
    using career::betim::Amp;
    using career::betim::Exit;
    // prepare distinguishes Reunion before/after Settlement and validates
    // Lia's optional festival record against this exact journey.
    const auto scene = prepare(history, memory);
    if (!scene.visible())
        return {};
    Reunion result;
    result.rejectedMemory = scene.rejectedMemory;
    if (scene.tapePending()) {
        result.status = Favor::TapePending;
        return result;
    }

    constexpr auto jo = "JÔ VIANA   /   PONTO DE SOLDA";
    constexpr auto nina = "NINA   /   BATERIA";
    constexpr auto lia = "LIA   /   BAIXO";
    const auto band = history.visit().value();
    result.afternoon = scene.afternoon;
    if (scene.origin == Route::BeloHorizonte)
        result.context = {nina, "“Guardei a via de BH no estojo.", "Dário já levou a parte dele.”"};
    else if (scene.origin == Route::SeteLagoas)
        result.context = {nina, "“Já conferi a porta em Sete.", "A perua saiu do nosso bolso.”"};
    else if (scene.afternoon == Afternoon::ExtraLia)
        result.context = {lia, "“O baixo que a gente tirou em", "Divinópolis tá na ponta dos dedos.”"};

    if (band.owesJo()) {
        result.status = Favor::Pending;
        result.jo = {jo, "“Lembra da caixa que te emprestei em Betim?", "Pega a outra alça aqui comigo?”"};
        result.consequence = "Ajudar libera a bancada. Adiar mantém o favor pendente.";
    } else if (band.amp() == Amp::Own) {
        result.status = Favor::OwnGear;
        result.jo = {jo, "“Cê levou sua própria caixa pra Betim.", "Pode chegar na bancada.”"};
    } else if (band.exitChoice() == Exit::LoadGear) {
        result.status = Favor::PaidBetim;
        result.jo = {jo, "“Cê ficou pra carregar lá em Betim.", "Pode botar a guitarra na bancada.”"};
    } else if (scene.afternoon == Afternoon::HelpedJo) {
        result.status = Favor::PaidDivinopolis;
        result.jo = {jo, "“Cê pegou no pesado em Divinópolis.", "Tá pago desde aquele dia!”"};
    } else {
        result.status = Favor::PaidSabara;
        result.jo = {jo, "“Essa era a última caixa de Sabará.", "Tá pago, porra! A bancada tá livre.”"};
    }
    if (band.liaWantsWrittenDeal())
        result.lia = {lia, "“Aquele sábado ainda tá entalado.", "A minha parte eu quero no papel.”"};
    return result;
}
} // namespace riffstorm::stage::betim::sabara
