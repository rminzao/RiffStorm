#pragma once
#include "garage_take.h"
#include <optional>

namespace tour::garage::label {
enum class Page { Hidden, Results, Review, Separated, Exit };

// Local to this garage visit. The room owns the validated attempt. A caller
// cannot supply the label, substitute another take or submit a selection.
class Menu {
    Controller recording;
    Page view = Page::Hidden;
    std::optional<Cut> kept;
    bool keptCurrent = false;

    // A retry, including another take of the same cut, needs its own review.
    // Leave the previous tape aside until an explicit replacement or exit.
    void resetView() {
        keptCurrent = false;
        view = recording.phase() == Phase::Exited ? Page::Exit : Page::Hidden;
        if (view == Page::Exit)
            kept.reset();
    }

  public:
    explicit Menu(const History &declined) : recording(declined) {}

    const Controller &room() const { return recording; }
    const History &history() const { return recording.history(); }
    Page page() const { return view; }
    bool finished() const { return view == Page::Exit; }
    std::optional<Cut> separated() const { return kept; }
    std::optional<Cut> candidate() const {
        return recording.phase() == Phase::Finished ? recording.selected() : std::nullopt;
    }

    bool canReview() const { return view == Page::Results && !keptCurrent && candidate().has_value(); }
    bool review() {
        if (!canReview())
            return false;
        view = Page::Review;
        return true;
    }

    // These rows belong only to the optional overlay. The results screen
    // keeps its existing retry, change-version and leave commands.
    int count() const { return view == Page::Review ? 2 : view == Page::Separated ? 1 : 0; }
    bool choose(int row) {
        if (row < 0 || row >= count())
            return false;
        if (row == 0)
            return back();
        kept = candidate();
        keptCurrent = true;
        view = Page::Separated;
        return true;
    }

    [[nodiscard]] Attempt start(Cut cut, setlist::Catalog catalog) {
        auto take = recording.start(cut, catalog);
        resetView();
        return take;
    }
    [[nodiscard]] Attempt repeat(setlist::Catalog catalog) {
        auto take = recording.repeat(catalog);
        resetView();
        return take;
    }
    void bind(const Attempt &take, const rhythm::Session &game) { recording.bind(take, game); }
    bool report(const Attempt &take, std::string_view playedId, const rhythm::Session &game, int now,
                int duration, bool playing) {
        if (!recording.report(take, playedId, game, now, duration, playing))
            return false;
        view = Page::Results;
        return true;
    }
    void cancel(const Attempt &take) {
        recording.cancel(take);
        resetView();
    }
    bool back() {
        if (count()) {
            view = Page::Results;
            return true;
        }
        const bool changed = recording.back();
        resetView();
        return changed;
    }
    bool exit() {
        const bool changed = recording.exit();
        resetView();
        return changed;
    }
};
} // namespace tour::garage::label