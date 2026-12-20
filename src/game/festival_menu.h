#pragma once
#include "../career/festival_session.h"
#include <optional>
#include <utility>

namespace tour::festival {
class Menu {
    using Session = career::betim::festival::Session;
    using Choice = career::betim::festival::Choice;
    Session current;
    std::optional<Choice> pending;
    bool closed;

  public:
    explicit Menu(Session value)
        : current(std::move(value)), closed(current.visit().date()->receipt().has_value()) {}

    const Session &session() const { return current; }
    std::optional<Choice> review() const { return pending; }
    bool finished() const { return closed; }

    int count() const {
        if (closed)
            return 0;
        if (pending)
            return 2;
        if (current.choice())
            return 1;
        return int(current.canChoose(Choice::HelpJo)) + int(current.canChoose(Choice::ExtraLia));
    }

    bool back() {
        if (closed)
            return false;
        if (pending)
            pending.reset();
        else
            closed = true;
        return true;
    }

    bool choose(int row) {
        if (row < 0 || row >= count())
            return false;
        if (current.choice())
            return back();
        if (!pending) {
            pending = row == 0 && current.canChoose(Choice::HelpJo) ? Choice::HelpJo : Choice::ExtraLia;
            return true;
        }
        if (row == 0)
            return back();

        // Only row 1 of a review can commit an afternoon. The result has
        // just one row, so a repeated confirmation cannot close it.
        current = current.choose(*pending);
        pending.reset();
        return true;
    }
};
} // namespace tour::festival
