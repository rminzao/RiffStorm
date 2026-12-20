#pragma once
#include "sabara_favor.h"

namespace tour::sabara::cable {
enum class Choice { Lend, Keep };
enum class Page { Offer, Review, Lent, Kept, Returned, Exit };

// One conversation in the current visit. Keep the validated reunion intact:
// neither lending the cable nor recognizing it is a new career event.
class Menu {
    using History = career::betim::events::History;
    using Record = career::betim::festival::Record;
    using Line = riffstorm::stage::betim::contract::Line;
    tour::sabara::Menu reunion;
    Line request{};
    Page current = Page::Exit;
    std::optional<Choice> pending, accepted;
    bool received = false;

  public:
    explicit Menu(tour::sabara::Menu prior) : reunion(std::move(prior)) {
        if (!reunion.finished() || !reunion.scene().visible() || reunion.scene().help())
            return;
        const auto scene = riffstorm::stage::betim::sabara::prepare(history(), record());
        // A tape at home may mention the cable. It is not the other band's
        // request in Sabara. A later favor cannot buy a part in Betim either.
        if (!scene.previous || !scene.cable || !history().visit()->hasConnector())
            return;
        request = scene.cable;
        current = Page::Offer;
    }

    explicit Menu(const History &history, std::optional<Record> memory = std::nullopt)
        : Menu(tour::sabara::Menu(history, std::move(memory))) {}

    const History &history() const { return reunion.history(); }
    const std::optional<Record> &record() const { return reunion.record(); }
    const Line &prompt() const { return request; }
    Page page() const { return current; }
    bool finished() const { return current == Page::Exit; }
    std::optional<Choice> review() const { return pending; }
    std::optional<Choice> choice() const { return accepted; }
    bool returned() const { return received; }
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
            pending = row == 0 ? Choice::Lend : Choice::Keep;
            current = Page::Review;
            return true;
        }
        // Inspecting the tape has its own row. Repeating the confirmation
        // of the loan (row 1) cannot acknowledge a return. Back still exits.
        if (current == Page::Lent)
            return confirmReturn(true);
        if (row == 0)
            return back();
        accepted = pending;
        pending.reset();
        current = accepted == Choice::Lend ? Page::Lent : Page::Kept;
        return true;
    }

    // Recognition is explicit. Closing the conversation or a failed check
    // never implies that the borrowed cable came back.
    bool confirmReturn(bool ninaTape) {
        if (current != Page::Lent || !ninaTape)
            return false;
        received = true;
        current = Page::Returned;
        return true;
    }
};
} // namespace tour::sabara::cable
