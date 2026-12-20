#pragma once
#include "contract_set.h"
#include <optional>
#include <string_view>

// The amp borrowed for Betim, the obligation to Jo and the requirements of
// the signed opening are separate facts. None proves what is on a later stage.
namespace tour::gear {
enum class Favor { None, Pending, Paid };

struct View {
    std::optional<career::betim::Amp> betim;
    setlist::Amplifier contract;
    Favor favor;
    bool pedal, connector;
    std::string_view label;
    bool operator==(const View &) const = default;
};

[[nodiscard]] inline View project(const career::betim::Visit &visit) {
    using career::betim::Amp;
    using career::booking::Route;
    using setlist::Amplifier;
    const auto date = visit.date();
    const auto route = date ? date->route() : std::nullopt;
    View gear{visit.amp(), Amplifier::Unknown, Favor::None, visit.hasPedal(), visit.hasConnector(), {}};
    if (gear.betim == Amp::Jo)
        gear.favor = visit.owesJo() ? Favor::Pending : Favor::Paid;
    if (route == Route::BeloHorizonte)
        gear.contract = Amplifier::House;
    else if (route == Route::Divinopolis || route == Route::SeteLagoas)
        gear.contract = Amplifier::Band;

    // At soundcheck and on the opening receipt the question is whose amp
    // was used. From the workshop on, surface consequences of the choices.
    if (!visit.exitChoice() && gear.betim == Amp::Jo)
        gear.label = "AMPLIFICADOR DE JÔ";
    else if (gear.favor == Favor::Pending)
        gear.label = "FAVOR A JÔ PENDENTE";
    else if (gear.pedal)
        gear.label = gear.connector ? "PEDAL DE VOLUME   /   CABO REFORMADO" : "PEDAL DE VOLUME";
    else if (gear.connector)
        gear.label = "CABO COM FITA VERMELHA";
    else if (gear.favor == Favor::Paid)
        gear.label = "FAVOR A JÔ PAGO";
    else if (!date && gear.betim == Amp::Own)
        gear.label = "AMPLIFICADOR DA BANDA";
    else if (date && !date->receipt()) {
        if (gear.contract == Amplifier::House)
            gear.label = "AMPLIFICADOR DA CASA";
        else if (gear.contract == Amplifier::Band)
            gear.label = "AMPLIFICADOR DA BANDA";
    }
    // After payment the contract still describes the previous show, but
    // using its amp for Sabará (or for an unselected tape) would be a guess.
    return gear;
}
} // namespace tour::gear
