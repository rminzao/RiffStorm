#pragma once
#include "legato.h"
#include <algorithm>

namespace rhythm {
// Begin inside a marked phrase by playing its pickup first. The caller keeps
// the requested end point, and navigation still uses the original interval.
inline Chart segment(const Chart &sorted, int begin, int end) {
    if (begin >= end)
        return {};
    auto first =
        std::lower_bound(sorted.begin(), sorted.end(), begin, [](const Note &n, int t) { return n.t < t; });
    if (first == sorted.end() || first->t >= end)
        return {};
    while (first != sorted.begin() && first->technique != Technique::Pick)
        --first;
    Chart block;
    for (; first != sorted.end() && first->t < end; ++first) {
        auto n = *first;
        n.d = std::min(n.d, end - n.t);
        block.push_back(n);
    }
    return block;
}
} // namespace rhythm
