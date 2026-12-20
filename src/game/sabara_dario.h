#pragma once
#include "../career/betim_events.h"
#include <optional>

namespace tour::sabara::dario {
enum class Choice { Listen, Dismiss };
enum class Page { Offer, Review, Heard, Dismissed, Exit };

// Nina has already shown the copy from BH. Hearing Dario out only reveals
// his pitch. No new representation, commission or date belongs in History.
class Menu {
    using History = career::betim::events::History;
    History log;
    Page current = Page::Exit;
    std::optional<Choice> pending, accepted;

  public:
    [[nodiscard]] static bool eligible(const History &history) {
        const auto band = history.visit();
        const auto date = band ? band->date() : std::nullopt;
        return date && date->route() == career::booking::Route::BeloHorizonte && date->receipt().has_value();
    }

    // The host confirms the summary action. Backing out of the visit must
    // never count as asking to meet Dario.
    explicit Menu(const History &history, bool summaryReviewed) : log(history) {
        if (summaryReviewed && eligible(log))
            current = Page::Offer;
    }

    const History &history() const { return log; }
    Page page() const { return current; }
    bool finished() const { return current == Page::Exit; }
    std::optional<Choice> review() const { return pending; }
    std::optional<Choice> choice() const { return accepted; }
    int count() const { return finished() ? 0 : accepted ? 1 : 2; }

    bool back() {
        if (finished())
            return false;
        pending.reset();
        current = current == Page::Review ? Page::Offer : Page::Exit;
        return true;
    }

    bool choose(int row) {
        if (row < 0 || row >= count())
            return false;
        if (current == Page::Offer) {
            pending = row == 0 ? Choice::Listen : Choice::Dismiss;
            current = Page::Review;
            return true;
        }
        if (row == 0)
            return back();
        accepted = pending;
        pending.reset();
        current = accepted == Choice::Listen ? Page::Heard : Page::Dismissed;
        return true;
    }
};
} // namespace tour::sabara::dario
