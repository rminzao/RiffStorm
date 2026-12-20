#pragma once
#include "../stage/betim_sequence.h"

namespace betimui {
struct CountPresentation {
    bool showDuelHud = true;
    bool drumRest = false;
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
} // namespace betimui
