#pragma once
#include "../career/betim_workshop.h"
#include <algorithm>
#include <optional>

namespace tour::workshop {
using career::betim::workshop::Action;
using career::betim::workshop::Board;
using career::betim::workshop::Option;
using career::booking::Cents;
using career::booking::Route;

struct Road {
    Route route;
    Cents travel, balance;
    bool operator==(const Road &) const = default;
};

struct Budget {
    Cents afterPurchase;
    std::optional<Road> referral{}, bh{};
    bool operator==(const Budget &) const = default;
};

// Quote from the current equipment page. Only the part and the possible
// ride leave the cash box. A free ride is distinct from an unavailable city.
[[nodiscard]] inline std::optional<Budget> budget(const Board &board, Action item) {
    if (board.selected || (item != Action::Pedal && item != Action::Connector))
        return {};
    const auto part = std::ranges::find(board.options, item, &Option::action);
    if (part == board.options.end() || !part->available() || part->route || part->cost < 0 ||
        part->cost > board.balance)
        return {};

    Budget result{board.balance - part->cost};
    for (const auto &offer : board.options) {
        const auto fare = offer.terms.travel;
        if (!offer.available() || !offer.route || fare < 0 || fare > result.afterPurchase)
            continue;
        const Road road{*offer.route, fare, result.afterPurchase - fare};
        if (offer.action == Action::BeloHorizonte && road.route == Route::BeloHorizonte)
            result.bh = road;
        else if ((offer.action == Action::Divinopolis && road.route == Route::Divinopolis) ||
                 (offer.action == Action::SeteLagoas && road.route == Route::SeteLagoas)) {
            if (result.referral)
                return {}; // A real board has at most one local referral.
            result.referral = road;
        }
    }
    return result;
}
} // namespace tour::workshop
