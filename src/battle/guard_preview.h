#pragma once
#include "cut_attempt.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>

namespace battle {
struct GuardPreview {
    Side defender = Side::None;
    std::array<rhythm::Note, 3> notes{};
    bool canReverse = false; // Only the final pick can earn the return.
};

// Build once from the validated Session chart. No pointers into a Session
// survive a reset, and a frame never scans the track for defence slots.
class GuardPlans {
    struct Entry {
        GuardPreview preview;
        std::size_t first;
    };
    std::array<std::optional<Entry>, Duel::maxRounds> rounds{};
    int level = 0, duration = 0;
    std::size_t count = 0;

  public:
    GuardPlans(std::span<const rhythm::Note> chart, int difficulty, Arrangement version)
        : level(difficulty), count(chart.size()) {
        if (level < 0 || level >= rhythm::levels || chart.empty() ||
            (version != Arrangement::Rehearsal && version != Arrangement::Stage) ||
            (chart.back().t >= Duel::duration(Arrangement::Rehearsal)) != (version == Arrangement::Stage) ||
            !std::is_sorted(chart.begin(), chart.end()))
            return;
        duration = Duel::duration(version);
        for (int r = 0; r < Duel::rounds(version); ++r) {
            // The two earlier pickups belong to Cut only. Reuse its exact
            // boundary for Easy, including the preceding bar's fourth beat.
            const auto cut = planCut(chart, level, r, version, true);
            if (!cut)
                continue;
            const auto it = std::lower_bound(chart.begin(), chart.end(), cut->defenseAt,
                                             [](const auto &n, int ms) { return n.t < ms; });
            const int base = cut->armAt - Duel::armAt;
            if (chart.end() - it < 3 || (chart.end() - it > 3 && it[3].t < base + Duel::previewAt))
                continue;
            const std::array stamps{cut->defenseAt, base + 12500, base + 13500};
            GuardPreview preview{cut->defender, {it[0], it[1], it[2]}, false};
            bool valid = true;
            for (std::size_t i = 0; i < stamps.size(); ++i) {
                const auto &n = preview.notes[i];
                if (n.t != stamps[i] || n.d || n.technique != rhythm::Technique::Pick || n.l < 0 ||
                    n.l >= rhythm::rules[level].lanes)
                    valid = false;
            }
            if (valid)
                rounds[r] = Entry{preview, std::size_t(it - chart.begin())};
        }
    }

  private:
    // An early press is buffered until the nominal attack. A stray press can
    // also void an awarded finger. Only Duel knows how many groups succeeded.
    std::optional<int> settled(const Duel &duel, const View &v, bool assist,
                               std::span<const int> state) const {
        if (duel.end() != duration || v.paused || v.phase != Phase::Guard || !v.warning ||
            v.power == Power::None || v.power == Power::Improv || v.cut == CutResult::Interrupted ||
            v.round < 1 || v.round > Duel::maxRounds)
            return std::nullopt;
        const auto &entry = rounds[v.round - 1];
        const bool player = v.target == Side::Player;
        if (!entry || entry->preview.defender != v.target || (player && !state.empty() && state.size() != count))
            return std::nullopt;
        const int now = duel.time(), window = rhythm::hitWindow(level, player && assist);
        int resolved = 0;
        for (std::size_t i = 0; i < entry->preview.notes.size(); ++i) {
            const int stamp = entry->preview.notes[i].t;
            const bool touched = player && !state.empty() && state[entry->first + i] != 0;
            if (now > stamp + window || (touched && now >= stamp))
                ++resolved;
        }
        return resolved;
    }

    static bool lost(const View &v, int resolved) { return v.guardHits + 3 - resolved < 2; }

    friend bool guardImpossible(const Duel &, const GuardPlans &, bool, std::span<const int>);
    friend std::optional<GuardPreview> guardPreview(const Duel &, const GuardPlans &, const CutAttempt *,
                                                    bool, std::span<const int>);
};

// A hidden marker is not proof of failure. It may mean the block is secure,
// or a cut interrupted the attack. This message concerns the player only.
[[nodiscard]] inline bool guardImpossible(const Duel &duel, const GuardPlans &plans,
                                          bool assist = true, std::span<const int> state = {}) {
    const auto v = duel.view(Side::Player);
    if (v.target != Side::Player)
        return false;
    const auto settled = plans.settled(duel, v, assist, state);
    return settled && GuardPlans::lost(v, *settled);
}

// State is the player's public Session::state in the same order as the
// planned chart. Never read the other musician's pending input or tape.
[[nodiscard]] inline std::optional<GuardPreview>
guardPreview(const Duel &duel, const GuardPlans &plans, const CutAttempt *cut = nullptr,
             bool assist = true, std::span<const int> state = {}) {
    const auto v = duel.view(Side::Player);
    const auto settled = plans.settled(duel, v, assist, state);
    if (!settled || *settled == 3 || GuardPlans::lost(v, *settled))
        return std::nullopt;
    const auto &entry = plans.rounds[v.round - 1];
    if (cut && (cut->paused() || cut->state() == CutState::Reserved || cut->state() == CutState::Interrupted ||
                cut->plan().defender != v.target || cut->plan().defenseAt != entry->preview.notes[0].t))
        return std::nullopt;
    auto result = entry->preview;
    // An early final pick leaves no input to prompt, even before Groups
    // resolves it. Do not infer a failure before that judgement.
    if (v.target == Side::Player && !state.empty() && state[entry->first + result.notes.size() - 1] != 0)
        return std::nullopt;
    result.canReverse = v.guardHits >= *settled && v.guardHits < 3 &&
                        duel.time() <= result.notes.back().t + rhythm::rules[plans.level].perfect &&
                        v.cut == CutResult::None && (!cut || !cut->blockOnly()) &&
                        duel.canReverse(v.target) && duel.view(v.target).charges > 0;
    if (v.guardHits >= 2 && !result.canReverse)
        return std::nullopt;
    return result;
}

// One-off queries for inspections. Use the cached overload when drawing.
[[nodiscard]] inline std::optional<GuardPreview>
guardPreview(const Duel &duel, std::span<const rhythm::Note> chart, int level,
             const CutAttempt *cut = nullptr, bool assist = true, std::span<const int> state = {}) {
    const auto version = duel.end() == Duel::duration(Arrangement::Stage) ? Arrangement::Stage
                                                                        : Arrangement::Rehearsal;
    return guardPreview(duel, GuardPlans(chart, level, version), cut, assist, state);
}
} // namespace battle
