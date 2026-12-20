#pragma once
#include "../career/betim_events.h"
#include <stdexcept>

namespace tour::departure {
using career::betim::Visit;
using career::betim::events::History;
using career::booking::Cents;
using career::booking::Route;
using career::booking::Terms;

enum class Page { Preview, Confirm, Arrived, Declined, Exit };
enum class Command { None, Review, Back, Depart, Done };

// A signed date can be reviewed indefinitely. Only the explicit Depart
// command appends a trip, including the zero-cost departure for BH.
class Controller {
    using Id = career::betim::events::Id;
    History log;
    Page current = Page::Preview;

  public:
    explicit Controller(const History &saved) : log(saved) {
        const auto rows = log.events();
        if (rows.empty() || (rows.back().command.id != Id::Contract && rows.back().command.id != Id::Depart))
            throw std::invalid_argument("A viagem exige uma proposta encerrada e um show ainda em aberto.");

        if (route() == Route::Decline)
            current = Page::Declined;
        else if (visit().date()->departed())
            current = Page::Arrived;
    }

    Page page() const { return current; }
    const History &history() const { return log; }
    Visit visit() const { return log.visit().value(); }
    Route route() const { return visit().date().value().route().value(); }
    Terms terms() const { return career::booking::quote(route()); }
    Cents balance() const { return log.balance(); }

    Cents afterTravel() const {
        if (route() == Route::Decline || visit().date()->departed())
            return balance();
        return balance() - terms().travel;
    }

    Command command(int row) const {
        using enum Command;
        if (row == 1 && current == Page::Confirm)
            return Depart;
        if (row != 0)
            return None;
        switch (current) {
        case Page::Preview:
            return Review;
        case Page::Confirm:
            return Back;
        case Page::Arrived:
        case Page::Declined:
            return Done;
        case Page::Exit:
            return None;
        }
        return None;
    }

    int count() const { return current == Page::Exit ? 0 : current == Page::Confirm ? 2 : 1; }

    bool back() {
        if (current == Page::Exit)
            return false;
        current = current == Page::Confirm ? Page::Preview : Page::Exit;
        return true;
    }

    bool choose(int row) {
        switch (command(row)) {
        case Command::Review:
            current = Page::Confirm;
            return true;
        case Command::Back:
        case Command::Done:
            return back();
        case Command::Depart:
            log = log.record({Id::Depart});
            current = Page::Arrived;
            return true;
        case Command::None:
            return false;
        }
        return false;
    }
};
} // namespace tour::departure
