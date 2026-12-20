#pragma once
#include "betim_events.h"
#include <array>
#include <optional>

namespace career::betim::workshop {
// Stable UI keys are independent of row ordering and of the event log's IDs.
enum class Action : int {
    Pedal = 1,
    Connector = 2,
    Divinopolis = 3,
    SeteLagoas = 4,
    BeloHorizonte = 5,
    DeclineDario = 6,
    DeclineAll = 7
};
enum class Block { None, Owned, Favor, Blueprint, Cash, NoReferral, BrokenPromise, Declined, Closed };

struct Option {
    Action action{};
    Block block = Block::Closed;
    booking::Cents cost{}; // debit on confirmation only, always zero when signing
    std::optional<booking::Route> route{};
    booking::Terms terms{};
    booking::Cents minNet{}, maxNet{}; // after the future trip and commission
    int breakEven{};                   // paid admissions to cover travel, zero for a fixed fee
    bool available() const { return block == Block::None; }
};

struct Board {
    booking::Cents balance{};
    std::optional<booking::Route> selected{};
    std::array<Option, 7> options{};

    Option get(Action action) const {
        for (const auto &option : options)
            if (option.action == action)
                return option;
        throw std::invalid_argument("Ação desconhecida na bancada.");
    }
};

namespace detail {
inline Visit atTable(const events::History &history) {
    const auto visit = history.visit();
    if (!visit || !visit->exitChoice())
        throw std::invalid_argument("Conclua a abertura e a saída de Betim.");
    return *visit;
}

inline events::Command command(Action action) {
    using booking::Route;
    using events::Id;
    switch (action) {
    case Action::Pedal:
        return {Id::Pedal};
    case Action::Connector:
        return {Id::Connector};
    case Action::Divinopolis:
        return {Id::Contract, int(Route::Divinopolis)};
    case Action::SeteLagoas:
        return {Id::Contract, int(Route::SeteLagoas)};
    case Action::BeloHorizonte:
        return {Id::Contract, int(Route::BeloHorizonte)};
    case Action::DeclineDario:
        return {Id::DeclineDario};
    case Action::DeclineAll:
        return {Id::Contract, int(Route::Decline)};
    }
    throw std::invalid_argument("Ação desconhecida na bancada.");
}

// Never issue a contract or a settlement for the preview. The range comes
// from the existing quote, not an assumed number of people at the door.
inline void offer(Option &option, booking::Route route) {
    option.route = route;
    option.terms = booking::quote(route);
    const auto &terms = option.terms;
    option.minNet = terms.guarantee - terms.commission - terms.travel;
    option.maxNet = option.minNet + terms.perPayer * terms.capacity;
    if (terms.perPayer > 0 && option.minNet < 0)
        option.breakEven = int((-option.minNet + terms.perPayer - 1) / terms.perPayer);
}

inline Option project(const Visit &visit, Action action) {
    Option option{action, Block::None};
    const auto event = command(action);
    if (event.id == events::Id::Contract)
        offer(option, booking::Route(event.first.value()));

    if (visit.date()) {
        option.block = Block::Closed;
    } else if (option.route) {
        if (!visit.canChoose(*option.route)) {
            if (*option.route == booking::Route::BeloHorizonte)
                option.block = Block::Declined;
            else if (visit.liaWantsWrittenDeal())
                option.block = Block::BrokenPromise;
            else if (visit.balance() < option.terms.travel &&
                     booking::Date(option.terms.travel, visit.referral()).canChoose(*option.route))
                option.block = Block::Cash;
            else
                option.block = Block::NoReferral;
        }
    } else if (action == Action::DeclineDario) {
        if (!visit.canChoose(booking::Route::BeloHorizonte))
            option.block = Block::Declined;
    } else {
        const bool pedal = action == Action::Pedal;
        if (pedal ? visit.hasPedal() : visit.hasConnector())
            option.block = Block::Owned;
        else if (pedal && !visit.hasBlueprint())
            option.block = Block::Blueprint;
        else if (visit.owesJo())
            option.block = Block::Favor;
        else {
            // A valid item, project and open bench leave only the budget
            // check. Ask Visit for the price by applying it to a copy.
            try {
                const auto bought = visit.buy(pedal ? Item::VolumePedal : Item::Connector);
                option.cost = visit.balance() - bought.balance();
            } catch (const std::invalid_argument &) {
                option.block = Block::Cash;
            }
        }
    }
    return option;
}
} // namespace detail

[[nodiscard]] inline Board preview(const events::History &history) {
    const auto visit = detail::atTable(history);
    Board board;
    board.balance = visit.balance();
    if (const auto date = visit.date())
        board.selected = date->route();
    constexpr std::array order{Action::Pedal,      Action::Connector,     Action::Divinopolis,
                               Action::SeteLagoas, Action::BeloHorizonte, Action::DeclineDario,
                               Action::DeclineAll};
    for (std::size_t i = 0; i < order.size(); ++i)
        board.options[i] = detail::project(visit, order[i]);
    return board;
}

// A replay of a previously accepted action is valid even after the board
// closes. History already enforces conflicting choices and unique purchases.
[[nodiscard]] inline events::History confirm(const events::History &history, Action action) {
    (void)detail::atTable(history);
    return history.record(detail::command(action));
}
} // namespace career::betim::workshop
