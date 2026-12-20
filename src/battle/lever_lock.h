#pragma once
#include "groups.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <vector>

namespace battle {
enum class LeverExit { None, Notes, Gesture, Command, Timeout };
enum class LeverAction { Axis, Alternative };
struct LeverInput {
    Side side;
    int at; // calibrated song time
    LeverAction action;
    float amount = 0; // raw normalized bend, before sustain gating
};

// One resolved recipient and one two-bar phrase. This observer reads
// completed groups only. Never send its controls to the note judge.
class LeverLock {
  public:
    static constexpr float neutral = .15f, tilt = .60f;
    Side target() const { return musician; }
    int start() const { return begin; }
    int previewMs() const { return begin - (Duel::impactAt - Duel::previewAt); }
    int endMs() const { return begin + Duel::impactEnd - Duel::impactAt; }
    int hits() const { return count; }
    int restoredAt() const { return restored; }
    LeverExit reason() const { return exit; }

    bool warning(Side side) const { return side == musician && now >= previewMs() && now < begin; }
    bool locked(Side side) const { return side == musician && now >= begin && exit == LeverExit::None; }
    bool inRest(Side side) const { return locked(side) && silent(now); }
    // Apply to the expression parameter only, never to the guitar gain.
    float expression(Side side, float amount) const { return locked(side) ? 0.f : amount; }

    void pause() { paused = true; }
    void resume() {
        // Do not interpret motion during the pause as a fresh tilt.
        if (paused)
            released = -1;
        paused = false;
    }

    // Merge two time-ordered batches before checking expiry. On an exact
    // tie let the already earned automatic recovery take precedence.
    bool advance(int ms, std::span<const GroupResult> groups = {},
                 std::span<const LeverInput> controls = {}) {
        const auto ordered = [&](const auto &items) {
            int previous = now;
            for (const auto &item : items) {
                if (item.at < previous || item.at > ms)
                    return false;
                previous = item.at;
            }
            return true;
        };
        if (paused || ms < now || !ordered(groups) || !ordered(controls))
            return false;
        while (exit == LeverExit::None && (!groups.empty() || !controls.empty())) {
            if (controls.empty() || (!groups.empty() && groups.front().at <= controls.front().at)) {
                note(groups.front());
                groups = groups.subspan(1);
            } else {
                input(controls.front());
                controls = controls.subspan(1);
            }
        }
        now = ms;
        if (exit == LeverExit::None && ms >= endMs())
            finish(LeverExit::Timeout, endMs());
        return true;
    }

  private:
    friend std::optional<LeverLock> planLeverLock(const rhythm::Chart &, int, int, Arrangement, Side);
    struct Slot {
        int stamp, tail, deadline;
        bool seen = false;
    };
    std::vector<Slot> slots;
    Side musician;
    int begin, now = 0, released = -1, count = 0, restored = -1;
    LeverExit exit = LeverExit::None;
    bool paused = false;

    LeverLock(Side side, int start) : musician(side), begin(start) {}

    // Betim chokes all instruments on beat three, [1000, 1500) in each bar.
    bool silent(int ms) const {
        if (ms < begin || ms >= endMs())
            return false;
        const int offset = (ms - begin) % 2000;
        return offset >= 1000 && offset < 1500;
    }
    void finish(LeverExit why, int at) {
        exit = why;
        restored = at;
    }
    void input(const LeverInput &event) {
        if (event.side != musician || !silent(event.at))
            return;
        if (event.action == LeverAction::Alternative) {
            finish(LeverExit::Command, event.at);
            return;
        }
        const float value = std::abs(event.amount);
        if (event.action != LeverAction::Axis || !std::isfinite(value) || value > 1.f)
            return;
        if (value <= neutral)
            released = event.at;
        if (value >= tilt && released >= begin && released < event.at &&
            (released - begin) / 2000 == (event.at - begin) / 2000)
            finish(LeverExit::Gesture, event.at);
    }
    void note(const GroupResult &event) {
        using enum rhythm::Judgement;
        if (event.side != musician || event.at < event.stamp || event.at >= endMs() || event.result <= Idle ||
            event.result > Passed)
            return;
        auto it =
            std::find_if(slots.begin(), slots.end(), [&](const Slot &s) { return s.stamp == event.stamp; });
        const bool hit = event.result == Perfect || event.result == Good || event.result == Assisted;
        if (it == slots.end() || it->seen || (hit && event.at < it->tail) ||
            event.at > std::max(it->deadline + int(!hit), it->tail))
            return;
        it->seen = true;
        if (hit && ++count == 2)
            finish(LeverExit::Notes, event.at);
    }
};

// Use a validated Betim chart and the final target after defence. Edited
// attacks or tails inside either rest invalidate this power for the round.
inline std::optional<LeverLock> planLeverLock(const rhythm::Chart &chart, int level, int round,
                                              Arrangement version, Side target) {
    if (level < 0 || level >= rhythm::levels || round < 0 ||
        (target != Side::Player && target != Side::Rival) ||
        (version != Arrangement::Stage && version != Arrangement::Rehearsal) ||
        round >= Duel::rounds(version) || chart.empty() ||
        (chart.back().t >= Duel::duration(Arrangement::Rehearsal)) != (version == Arrangement::Stage))
        return std::nullopt;
    const int begin = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    LeverLock plan(target, begin);
    for (const auto &n : chart) {
        if (n.t >= plan.endMs())
            break;
        if (n.t < begin) {
            if (n.t + n.d > begin)
                return std::nullopt;
            continue;
        }
        if (plan.silent(n.t) || n.t + n.d > plan.endMs())
            return std::nullopt;
        for (int rest : {begin + 1000, begin + 3000})
            if (n.t < rest && n.t + n.d > rest)
                return std::nullopt;
        const int deadline = n.t + rhythm::hitWindow(level, true);
        if (plan.slots.empty() || n.t != plan.slots.back().stamp)
            plan.slots.push_back({n.t, n.t + n.d, deadline});
        else {
            auto &chord = plan.slots.back();
            chord.tail = std::max(chord.tail, n.t + n.d);
            chord.deadline = deadline + rhythm::chordGraceMs;
        }
    }
    if (plan.slots.size() < 2)
        return std::nullopt;
    return plan;
}
} // namespace battle
