#pragma once
#include "../stage/betim_sequence.h"

namespace betimui {
struct CountPresentation {
    bool showDuelHud = true;
    bool drumRest = false;
    int lastChordMs = -1;
};

// The host supplies Count::None outside the career duel. On a static stage
// the count card still marks the rest, but no sticks need the banner space.
[[nodiscard]] constexpr CountPresentation countPresentation(riffstorm::stage::betim::Count count,
                                                            bool animated) {
    using riffstorm::stage::betim::Count;
    if (!animated || count == Count::None)
        return {};
    return {false, count == Count::Rest};
}

// The career sequence already omits the tail for a tie or early elimination.
// Keep the held chord on its audio clock, independent of the highway's visual lead.
[[nodiscard]] inline CountPresentation stagePresentation(const riffstorm::stage::betim::Sequence *take,
                                                          bool animated) {
    using namespace riffstorm::stage::betim;
    if (!animated || !take || take->route().mode != Mode::Career || !take->playing())
        return {};
    const auto frame = take->frame();
    if (frame.shot == "BET-07")
        return {true, false, take->songMs() - Sequence::duelEnd};
    return countPresentation(frame.count, animated);
}
} // namespace betimui
