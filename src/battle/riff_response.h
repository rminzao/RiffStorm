#pragma once
#include "duel.h"
#include <algorithm>
#include <array>
#include <optional>

namespace battle {
// Met describes the musical target, not a payment. Match still settles HP
// only after the reply closes, subject to survival and the normal ceiling.
enum class RiffGoal { Open, Pending, Met, OutOfReach };

struct RiffResponse {
    RiffGoal goal;
    bool restOnThree; // Chart rest, shortened when an early tap becomes legal.
    bool operator==(const RiffResponse &) const = default;
};

// Read after Groups::advance, with the player's validated Session. No replay,
// future judgements or local tally. Defer to the normal HUD on edited shapes.
[[nodiscard]] inline std::optional<RiffResponse> riffResponse(const Duel &duel,
                                                               const rhythm::Session &player) {
    const auto v = duel.view(Side::Player);
    if (v.paused || !v.active || v.phase != Phase::Response || v.power != Power::Riff ||
        v.target != Side::Player || player.failed || player.level < 0 || player.level >= rhythm::levels ||
        player.state.size() != player.notes.size())
        return std::nullopt;

    constexpr int bar = (Duel::replyEnd - Duel::impactEnd) / 2;
    constexpr int beat = bar / 4;
    const int start = v.endsAt - 2 * bar;
    const auto first = std::lower_bound(player.notes.begin(), player.notes.end(), start,
                                        [](const auto &n, int t) { return n.t < t; });
    const auto count = player.notes.end() - first;
    if (count < 4 || (count > 4 && first[4].t < v.endsAt))
        return std::nullopt;

    const int now = duel.time(), window = player.window();
    const auto index = static_cast<std::size_t>(first - player.notes.begin());
    const std::array offsets{0, player.level ? beat : 3 * beat, bar, bar + 3 * beat};
    const int remaining = int(offsets.size()) - v.replySettled;
    bool buffered = false, rest = (now - start) % bar / beat == 2;
    for (std::size_t i = 0; i < offsets.size(); ++i) {
        const auto &note = first[i];
        if (note.t != start + offsets[i] || note.d || note.technique != rhythm::Technique::Pick ||
            note.l < 0 || note.l >= rhythm::rules[player.level].lanes)
            return std::nullopt;

        // A touched finger is not proof of a scored group. A wrong button
        // can void it, and early results wait until the nominal attack.
        const bool touched = player.state[index + i] != 0;
        if (now < note.t) {
            buffered |= touched;
            if (now >= note.t - window)
                rest = false;
        }
    }
    const auto goal = v.replyHits >= 3             ? RiffGoal::Met
                      : v.replyHits + remaining < 3 ? RiffGoal::OutOfReach
                      : buffered                   ? RiffGoal::Pending
                                                   : RiffGoal::Open;
    return RiffResponse{goal, rest};
}
} // namespace battle
