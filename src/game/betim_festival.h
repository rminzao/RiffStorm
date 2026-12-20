#pragma once
#include "../career/betim_events.h"
#include <stdexcept>

namespace tour::festival {
using career::betim::Visit;
using career::betim::events::History;

enum class Page { Setup, Confirm, Helped, Free, Exit };
enum class Command { None, Review, Back, HelpJo, Done };

// Divinópolis only, between arrival and settlement. Reunion after a paid
// date is a later meeting, even if the band played this same festival.
class Controller {
    using Id = career::betim::events::Id;
    History log;
    Page current = Page::Exit;

  public:
    explicit Controller(const History &saved) : log(saved) {
        const auto band = log.visit();
        const auto date = band ? band->date() : std::nullopt;
        const auto rows = log.events();
        const auto last = rows.empty() ? Id{} : rows.back().command.id;
        if ((last != Id::Depart && last != Id::Reunion) || !date ||
            date->route() != career::booking::Route::Divinopolis || !date->departed() || date->receipt())
            throw std::invalid_argument("A montagem exige chegada a Divinópolis antes do acerto.");
        if (last == Id::Reunion)
            current = Page::Helped;
        else
            current = band->owesJo() ? Page::Setup : Page::Free;
    }

    Page page() const { return current; }
    const History &history() const { return log; }
    Visit visit() const { return log.visit().value(); }
    career::booking::Cents balance() const { return log.balance(); }

    // There is no event for selecting Lia's extra soundcheck. The only fact
    // available here is whether Jo's setup has already used that time.
    bool extraSoundcheckPossible() const {
        const auto rows = log.events();
        return !rows.empty() && rows.back().command.id == Id::Depart;
    }

    Command command(int row) const {
        using enum Command;
        if (row == 1 && current == Page::Confirm)
            return HelpJo;
        if (row != 0)
            return None;
        switch (current) {
        case Page::Setup:
            return Review;
        case Page::Confirm:
            return Back;
        case Page::Helped:
        case Page::Free:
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
        current = current == Page::Confirm ? Page::Setup : Page::Exit;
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
        case Command::HelpJo:
            log = log.record({Id::Reunion});
            current = Page::Helped;
            return true;
        case Command::None:
            return false;
        }
        return false;
    }
};
} // namespace tour::festival
