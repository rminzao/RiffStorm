#pragma once
#include "cut_attempt.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>

namespace battle {
struct ImprovWindow {
    Side owner, defender;
    std::array<rhythm::Note, 4> notes;
    int armAt, previewAt, endMs, window, cutExpiresAt;
};

// The caller supplies a validated Betim chart. Bar 12 uses the existing
// second pick of this level, never another level's alternate timing.
[[nodiscard]] inline std::optional<ImprovWindow> planImprov(std::span<const rhythm::Note> chart, int level,
                                                            int round, Arrangement version,
                                                            bool assist = true) {
    if (level < 0 || level >= rhythm::levels || round < 0 ||
        (version != Arrangement::Rehearsal && version != Arrangement::Stage) ||
        round >= Duel::rounds(version) || chart.empty() ||
        (chart.back().t >= Duel::duration(Arrangement::Rehearsal)) != (version == Arrangement::Stage))
        return std::nullopt;

    // Require the other musician's existing counterplay. Their own judge
    // can use a different assist setting, so allow the widest legal receipt.
    const auto cut = planCut(chart, level, round, version, true);
    if (!cut)
        return std::nullopt;

    const int base = Duel::introMs + round * Duel::roundMs;
    const int start = base + Duel::impactEnd, end = base + Duel::replyEnd;
    const int width = rhythm::rules[level].lanes, window = rhythm::hitWindow(level, assist);
    const auto it = std::lower_bound(chart.begin(), chart.end(), start,
                                     [](const auto &note, int t) { return note.t < t; });
    if (chart.end() - it < 5 || it[4].t < end || it[4].technique != rhythm::Technique::Pick)
        return std::nullopt;
    for (auto before = chart.begin(); before != it; ++before) {
        const int grace = before[1].t == before->t ? rhythm::chordGraceMs : 0;
        if (before->t + before->d >= start - window || before->t + window + grace + 1 >= start - window)
            return std::nullopt;
    }
    const std::array times{start, start + (level ? 500 : 1500), start + 2000, start + 3500};
    std::array<rhythm::Note, 4> notes;
    for (int i = 0; i < 4; ++i) {
        const auto &n = it[i];
        if (n.t != times[i] || n.d || n.l < 0 || n.l >= width || n.technique != rhythm::Technique::Pick ||
            n.t + window + 1 >= it[i + 1].t - window)
            return std::nullopt;
        notes[i] = n;
    }
    const auto owner = cut->defender == Side::Player ? Side::Rival : Side::Player;
    return ImprovWindow{owner, cut->defender, notes,         cut->armAt, base + Duel::previewAt,
                        end,   window,        cut->expiresAt};
}

enum class ImprovState { Active, Interrupted, Cancelled, Closed };

struct ImprovRecovery {
    Side owner;
    int at, hits, bonus, gain; // nominal recovery, then the amount that fits below 100
    bool operator==(const ImprovRecovery &) const = default;
};

// One observer per confirmed arm. No wallet, second judge or stored HP.
// Pass the defender's cut before the preview, then feed both sides' real
// Groups::resolved() after each advance. Only the owner can earn recovery.
class ImprovAttempt {
    using J = rhythm::Judgement;

  public:
    explicit ImprovAttempt(ImprovWindow plan) : phrase(plan), now(plan.armAt) {}
    ImprovAttempt(const ImprovAttempt &) = delete;
    ImprovAttempt &operator=(const ImprovAttempt &) = delete;

    const ImprovWindow &plan() const { return phrase; }
    ImprovState state() const { return status; }
    int time() const { return now; }
    const std::array<J, 4> &results() const { return grades; }
    int hits() const { return complete; }
    int misses() const { return judged - complete; }
    bool paused() const { return frozen; }
    void pause() { frozen = true; }
    void resume() { frozen = false; }

    bool cancel() {
        if (status != ImprovState::Active)
            return false;
        status = ImprovState::Cancelled;
        return true;
    }

    bool cut(const CutResolution &receipt) {
        const int second = phrase.armAt - Duel::armAt + Duel::guardAt + 500;
        if (status != ImprovState::Active || frozen || decided || now >= phrase.previewAt ||
            receipt.defender != phrase.defender || receipt.at < second || receipt.at > phrase.cutExpiresAt ||
            (receipt.cost != CutCost::Release && receipt.cost != CutCost::Spend) ||
            (receipt.interrupted() && receipt.at == phrase.cutExpiresAt))
            return false;
        now = std::max(now, receipt.at);
        decided = true;
        if (receipt.interrupted())
            status = ImprovState::Interrupted;
        return true;
    }

    // On a frame crossing replyEnd the host must sample HP at that boundary
    // after the normal judge, before later damage. Return at most one receipt.
    [[nodiscard]] std::optional<ImprovRecovery> advance(int ms, int ownerHp,
                                                        std::span<const GroupResult> batch = {}) {
        if (frozen || status != ImprovState::Active || ms < now)
            return std::nullopt;
        const int previous = now;
        now = ms;
        if (ownerHp <= 0) {
            cancel();
            return std::nullopt;
        }
        for (int i = 0; i < 4; ++i) {
            const int stamp = phrase.notes[i].t;
            const int expiry = stamp + phrase.window + 1;
            for (const auto &g : batch) {
                if (g.stamp != stamp || g.at < stamp || g.at < previous || g.at > now)
                    continue;
                // A slot already claimed by Riff must never pay a second bonus.
                if (g.accepted) {
                    cancel();
                    return std::nullopt;
                }
                if (grades[i] != J::Idle || g.side != phrase.owner || g.at > expiry)
                    continue;
                const bool hit = g.result == J::Perfect || g.result == J::Good || g.result == J::Assisted;
                if ((hit && g.at == expiry) ||
                    (!hit && g.result != J::Wrong && g.result != J::Passed && g.result != J::Dropped))
                    continue;
                grades[i] = g.result;
                ++judged;
                complete += hit;
            }
            if (grades[i] == J::Idle && now >= expiry) {
                grades[i] = J::Passed;
                ++judged;
            }
        }
        if (now < phrase.endMs)
            return std::nullopt;
        status = ImprovState::Closed;
        if (complete < 3)
            return std::nullopt;
        const int bonus = complete == 4 ? 10 : 6;
        return ImprovRecovery{phrase.owner, phrase.endMs, complete, bonus,
                              std::clamp(100 - ownerHp, 0, bonus)};
    }

  private:
    ImprovWindow phrase;
    int now, judged = 0, complete = 0;
    std::array<J, 4> grades{};
    ImprovState status = ImprovState::Active;
    bool frozen = false, decided = false;
};
} // namespace battle
