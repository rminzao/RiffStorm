#pragma once
#include "opponent.h"
#include "variation.h"
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <random>
#include <vector>

namespace battle {
enum class VariationPlay { Blocked, Omitted, Played };

struct VariationReplay {
    VariationPlay state;
    std::vector<Opponent::Transition> tape;
    int press = -1, release = -1;
    bool operator==(const VariationReplay &) const = default;
};

namespace variation_replay_detail {
// The plan may predate a manual edit. An existing command in this slot,
// a different fingering or a sustain is never replaced by the supplement.
inline bool matches(const Variation &plan, const rhythm::Session &music) {
    if (plan.decisionMs() != plan.start() + 1500 + rhythm::hitWindow(music.level, true) + 1)
        return false;
    const auto &chart = music.notes;
    auto it = std::lower_bound(chart.begin(), chart.end(), rhythm::Note{plan.start(), 0, 0});
    if (std::any_of(chart.begin(), it, [&](const auto &n) { return n.t + n.d > plan.start(); }))
        return false;
    for (const auto &note : plan.call()) {
        if (note.d || note.technique != rhythm::Technique::Pick)
            return false;
        if (note.t == plan.extra().t)
            continue;
        if (it == chart.end() || *it++ != note)
            return false;
    }
    return it == chart.end() || it->t >= plan.endMs();
}

// Separate random stream for power 3, keyed by level and absolute call time.
// A single-note Opponent shares the exact level profile and tap duration
// with Jo, without consuming a draw or changing a cursor on the base tape.
inline std::uint32_t pickSeed(std::uint32_t seed, int start, int level) {
    std::seed_seq sequence{seed, std::uint32_t(start), std::uint32_t(level), std::uint32_t{3}};
    std::uint32_t value{};
    sequence.generate(&value, &value + 1);
    return value;
}
} // namespace variation_replay_detail

// nullopt means this call cannot support the variation. A deliberate miss
// is different: the variation remains armed and its judge observes no press.
// Feed the returned physical snapshots through VariationInput in time order.
inline std::optional<VariationReplay> planVariationReplay(const Variation &plan, const Opponent &original,
                                                          std::uint32_t seed = 2019) {
    const auto &tape = original.replay();
    if (plan.call().empty())
        return VariationReplay{VariationPlay::Blocked, tape};
    if (!variation_replay_detail::matches(plan, original.music()))
        return std::nullopt;

    const auto &note = plan.extra();
    const Opponent single({note}, original.music().level,
                          variation_replay_detail::pickSeed(seed, plan.start(), original.music().level));
    const auto &edges = single.replay();
    if (edges.empty())
        return VariationReplay{VariationPlay::Omitted, tape};

    // Beat four follows absolute silence. Reflect anticipation here instead
    // of snapping early presses to perfect time or entering beat three.
    const bool fourth = note.t == plan.start() + 1500;
    const int press = fourth ? note.t + std::abs(edges.front().ms - note.t) : edges.front().ms;
    const int release = press + (edges.back().ms - edges.front().ms);
    const int limit = plan.start() + (fourth ? 2000 : 1000);
    if (press < plan.start() || release >= limit)
        return std::nullopt;

    // Insert only in a quiet gap. No existing physical snapshot is rewritten,
    // including held keys on other strings or releases at the same time.
    const auto next = std::lower_bound(tape.begin(), tape.end(), press,
                                       [](const auto &edge, int t) { return edge.ms < t; });
    if (next != tape.begin() && (next[-1].keys != rhythm::Keys{} || press - next[-1].ms < 85))
        return std::nullopt;
    if (next != tape.end() && next->ms - release < 85)
        return std::nullopt;

    VariationReplay result{VariationPlay::Played, tape, press, release};
    result.tape.insert(result.tape.begin() + (next - tape.begin()),
                       {{press, edges.front().keys}, {release, {}}});
    return result;
}
} // namespace battle
