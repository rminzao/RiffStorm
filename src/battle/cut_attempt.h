#pragma once
#include "groups.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>

namespace battle {
struct CutWindow {
    Side defender;
    std::array<rhythm::Note, 2> notes;
    int armAt;
    int reserveUntil; // exclusive, before the earliest legal first press
    int expiresAt;    // inclusive first millisecond of the second miss
    int defenseAt;    // first regular defence onset, not its early window
};

// Only use existing picked attacks on the validated, time-sorted chart.
// The 380 ms pickup may overlap an early tap on a DIFFERENT button.
[[nodiscard]] inline std::optional<CutWindow> planCut(std::span<const rhythm::Note> chart, int level,
                                                      int round, Arrangement version, bool assist = true) {
    if (level < 0 || level >= rhythm::levels || round < 0 || round >= Duel::rounds(version))
        return std::nullopt;
    const int start = Duel::introMs + round * Duel::roundMs;
    const int first = start + Duel::guardAt;
    const int defense = start + (level ? 12000 : 11500);
    const int window = rhythm::hitWindow(level, assist);
    const int early = first - window;
    const int expiry = first + 500 + window + 1;
    if (early <= start + Duel::armAt || expiry >= defense - window)
        return std::nullopt;

    const auto pick = std::lower_bound(chart.begin(), chart.end(), first,
                                       [](const auto &note, int t) { return note.t < t; });
    if (chart.end() - pick < 3 || pick[0].t != first || pick[1].t != first + 500 || pick[2].t != defense ||
        pick[2].technique != rhythm::Technique::Pick)
        return std::nullopt;
    for (int i : {0, 1}) {
        const auto &note = pick[i];
        if (note.l < 0 || note.l >= rhythm::rules[level].lanes || note.d ||
            note.technique != rhythm::Technique::Pick)
            return std::nullopt;
    }
    for (auto it = chart.begin(); it != pick; ++it) {
        if (it->t + window >= early || it->t + it->d > first ||
            (it->l == pick[0].l && it->t + it->d >= early))
            return std::nullopt;
    }
    return CutWindow{round % 2 ? Side::Rival : Side::Player,
                     {pick[0], pick[1]},
                     start + Duel::armAt,
                     early,
                     expiry,
                     defense};
}

enum class CutState { Ready, Reserved, Interrupted, Failed, Expired };
enum class CutCost { Release, Spend };

struct CutResolution {
    Side defender;
    int at;
    CutCost cost;
    bool interrupted() const { return cost == CutCost::Release; }
    bool operator==(const CutResolution &) const = default;
};

// A single round's observer. No second wallet and no changes to notes, HP
// or score. The owning duel must reserve one charge on a successful reserve()
// and apply the one-shot instruction returned by advance(). A failed attempt
// still allows the ordinary block, but cannot also buy a reversal.
class CutAttempt {
    CutWindow phrase;
    CutState status = CutState::Ready;
    int clock = 0, resolved = -1;
    bool stopped = false;
    std::array<int, 2> judged{-1, -1};
    int won = 0;

  public:
    explicit CutAttempt(CutWindow plan) : phrase(plan) {}
    CutAttempt(const CutAttempt &) = delete;
    CutAttempt &operator=(const CutAttempt &) = delete;

    const CutWindow &plan() const { return phrase; }
    CutState state() const { return status; }
    int hits() const { return won; }
    int misses() const { return int(judged[0] >= 0) + int(judged[1] >= 0) - won; }
    int resolvedAt() const { return resolved; }
    bool paused() const { return stopped; }
    bool blockOnly() const { return status == CutState::Failed; }
    void pause() { stopped = true; }
    void resume() { stopped = false; }

    bool available(const Duel &duel, int alreadyReserved = 0) const {
        const int t = duel.time();
        if (status != CutState::Ready || stopped || alreadyReserved < 0 || t < clock || t < phrase.armAt ||
            t >= phrase.reserveUntil)
            return false;
        const auto view = duel.view(phrase.defender);
        // A self-recovery is interruptible by the other musician even
        // though it has no hostile target and no ordinary shield.
        return !view.paused && view.phase == Phase::Arm && view.attacker != phrase.defender &&
               view.power != Power::None && view.warning && view.charges > alreadyReserved;
    }

    bool reserve(const Duel &duel, int alreadyReserved = 0) {
        if (!available(duel, alreadyReserved))
            return false;
        clock = duel.time();
        status = CutState::Reserved;
        return true;
    }

    // Deliver both musicians' Groups::resolved() for the entire frame,
    // before sealing any deadlines it crosses. The cut groups are distinct
    // from the three existing Duel::judge guard slots (accepted is false).
    std::optional<CutResolution> advance(int now, std::span<const GroupResult> events = {}) {
        using J = rhythm::Judgement;
        if (stopped || now < clock || resolved >= 0)
            return std::nullopt;
        const int previous = clock;
        clock = now;
        if (status == CutState::Ready) {
            if (now >= phrase.reserveUntil) {
                status = CutState::Expired;
                resolved = phrase.reserveUntil;
            }
            return std::nullopt;
        }
        const int window = phrase.notes[0].t - phrase.reserveUntil;
        for (int i : {0, 1}) {
            if (judged[i] >= 0)
                continue;
            const int stamp = phrase.notes[i].t;
            const int miss = stamp + window + 1;
            for (const auto &event : events) {
                if (event.side != phrase.defender || event.stamp != stamp || event.at < stamp ||
                    event.at < previous || event.at > now || event.at > miss)
                    continue;
                const bool hit =
                    event.result == J::Perfect || event.result == J::Good || event.result == J::Assisted;
                const bool failed =
                    event.result == J::Wrong || event.result == J::Dropped || event.result == J::Passed;
                if ((!hit && !failed) || (hit && event.at == miss))
                    continue;
                judged[i] = event.at;
                won += hit;
                break;
            }
            if (judged[i] < 0 && now >= miss)
                judged[i] = miss;
        }
        if (judged[0] < 0 || judged[1] < 0)
            return std::nullopt;
        resolved = std::max(judged[0], judged[1]);
        status = won == 2 ? CutState::Interrupted : CutState::Failed;
        return CutResolution{phrase.defender, resolved, won == 2 ? CutCost::Release : CutCost::Spend};
    }
};
} // namespace battle
