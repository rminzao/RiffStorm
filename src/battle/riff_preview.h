#pragma once
#include "duel.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>

namespace battle {
struct RiffPreview {
    Side target = Side::None;
    std::array<rhythm::Note, 4> notes{};
    int startsAt = 0, endsAt = 0; // Response, in absolute song milliseconds.
    bool restOnThree = false;    // Chart rest in both bars, not an audio analysis.
    bool operator==(const RiffPreview &) const = default;
};

// Prepare the four possible calls once per match. A manual edit can move
// fingers, but cannot make an unrelated response look like a repeated riff.
class RiffPlans {
    std::array<std::optional<RiffPreview>, Duel::maxRounds> phrases{};
    int duration = 0;

    static std::optional<RiffPreview> plan(std::span<const rhythm::Note> chart, int level, int base) {
        const int call = base + Duel::impactAt;
        const int start = base + Duel::impactEnd, end = base + Duel::replyEnd;
        constexpr int bar = (Duel::replyEnd - Duel::impactEnd) / 2;
        constexpr int beat = bar / 4;
        const auto earlier = [](const auto &n, int t) { return n.t < t; };
        const auto first = std::lower_bound(chart.begin(), chart.end(), call, earlier);
        const auto past = std::lower_bound(first, chart.end(), end, earlier);
        if (past - first != 8)
            return std::nullopt;

        const std::array offsets{0, level == 0 ? 3 * beat : beat, bar, bar + 3 * beat};
        RiffPreview reply;
        reply.startsAt = start;
        reply.endsAt = end;
        for (std::size_t i = 0; i < offsets.size(); ++i) {
            const auto &pick = first[i];
            const auto &echo = first[i + offsets.size()];
            if (pick.t != call + offsets[i] || echo.t != start + offsets[i] || pick.l != echo.l ||
                pick.l < 0 || pick.l >= rhythm::rules[level].lanes || pick.d || echo.d ||
                pick.technique != rhythm::Technique::Pick || echo.technique != rhythm::Technique::Pick)
                return std::nullopt;
            reply.notes[i] = echo;
        }
        // The exact eight picked onsets above leave both third beats empty.
        // Do not promise silence if an earlier held note reaches the response.
        reply.restOnThree = std::none_of(chart.begin(), first, [start](const auto &n) {
            return std::int64_t(n.t) + n.d > start + 2 * beat;
        });
        return reply;
    }

  public:
    RiffPlans(std::span<const rhythm::Note> chart, int level, Arrangement version) {
        if (level < 0 || level >= rhythm::levels || chart.empty() ||
            (version != Arrangement::Rehearsal && version != Arrangement::Stage) ||
            (chart.back().t >= Duel::duration(Arrangement::Rehearsal)) != (version == Arrangement::Stage) ||
            !std::is_sorted(chart.begin(), chart.end()))
            return;
        duration = Duel::duration(version);
        for (int i = 0; i < Duel::rounds(version); ++i)
            phrases[i] = plan(chart, level, Duel::introMs + i * Duel::roundMs);
    }

    friend std::optional<RiffPreview> riffPreview(const Duel &, const RiffPlans &);
};

// The call is public only after defence. Use the final recipient, including
// reversals. The response HUD and the judge own the next bar and any bonus.
[[nodiscard]] inline std::optional<RiffPreview> riffPreview(const Duel &duel, const RiffPlans &plans) {
    const auto v = duel.view(Side::Player);
    if (duel.end() != plans.duration || v.paused || v.phase != Phase::Impact || !v.active ||
        v.power != Power::Riff || v.defense == Defense::Block || v.cut == CutResult::Interrupted ||
        v.target == Side::None || v.round < 1 || v.round > Duel::maxRounds)
        return std::nullopt;
    auto preview = plans.phrases[v.round - 1];
    if (preview)
        preview->target = v.target;
    return preview;
}
} // namespace battle
