#pragma once
#include "groups.h"
#include <algorithm>
#include <array>
#include <optional>

namespace battle {
enum class StringState { Hidden, Preview, Broken, Repaired, Expired };

// Observe only the resolved target's real groups. The broken string is
// deliberately different from both repair buttons. Following the two
// ordinary picks restores it automatically, including with rhythm assist.
class StringRepair {
  public:
    const std::array<rhythm::Note, 2> &picks() const { return notes; }
    Side target() const { return musician; }
    int lane() const { return broken; }
    int start() const { return notes[0].t; }
    int previewMs() const { return start() - (Duel::impactAt - Duel::previewAt); }
    int endMs() const { return start() + Duel::impactEnd - Duel::impactAt; }
    int hits() const { return successes; }
    int restoredAt() const { return repaired >= 0 ? repaired : now >= endMs() ? endMs() : -1; }

    StringState state(Side side) const {
        if (side != musician || now < previewMs())
            return StringState::Hidden;
        if (now < start())
            return StringState::Preview;
        if (repaired >= 0)
            return StringState::Repaired;
        return now >= endMs() ? StringState::Expired : StringState::Broken;
    }

    void pause() { paused = true; }
    void resume() { paused = false; }

    // Feed Groups::resolved() in order before advancing to the frame time.
    // GroupResult::accepted concerns the main Duel only. A real pick can
    // repair the string without granting a charge or another attack.
    bool record(const GroupResult &event) {
        using enum rhythm::Judgement;
        if (paused || event.side != musician || event.at < now || event.at < event.stamp ||
            event.result <= Idle || event.result > Passed)
            return false;
        const int i = event.stamp == notes[0].t ? 0 : event.stamp == notes[1].t ? 1 : -1;
        const bool hit = event.result == Perfect || event.result == Good || event.result == Assisted;
        if (i < 0 || seen[i] || event.at > event.stamp + window + int(!hit))
            return false;
        seen[i] = true;
        now = event.at;
        if (hit && ++successes == 2)
            repaired = now;
        return true;
    }

    bool advance(int ms) {
        if (paused || ms < now)
            return false;
        now = ms;
        return true;
    }

  private:
    friend std::optional<StringRepair> planStringRepair(const rhythm::Chart &, int, int, Arrangement, Side);
    StringRepair(Side side, int lane, int tolerance, rhythm::Note first, rhythm::Note second)
        : notes{first, second}, musician(side), broken(lane), window(tolerance) {}

    std::array<rhythm::Note, 2> notes;
    Side musician;
    int broken, window, now = 0, successes = 0, repaired = -1;
    std::array<bool, 2> seen{};
    bool paused = false;
};

// Validate against the already checked, sorted Betim chart. A blocked
// attack has no target. On a reversal use the new target at preview time.
inline std::optional<StringRepair> planStringRepair(const rhythm::Chart &chart, int level, int round,
                                                    Arrangement version, Side target) {
    if (level < 0 || level >= rhythm::levels || round < 0 ||
        (target != Side::Player && target != Side::Rival) ||
        (version != Arrangement::Stage && version != Arrangement::Rehearsal) ||
        round >= Duel::rounds(version) || chart.empty() ||
        (chart.back().t >= Duel::duration(Arrangement::Rehearsal)) != (version == Arrangement::Stage))
        return std::nullopt;
    const int start = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    const auto it = std::lower_bound(chart.begin(), chart.end(), rhythm::Note{start, 0, 0});
    if (chart.end() - it < 3 ||
        std::any_of(chart.begin(), it, [start](const auto &n) { return n.t + n.d > start; }))
        return std::nullopt;

    const int width = rhythm::rules[level].lanes;
    const int window = rhythm::hitWindow(level, true);
    const auto single = [width](const rhythm::Note &n) {
        return n.l >= 0 && n.l < width && !n.d && n.technique == rhythm::Technique::Pick;
    };
    if (!single(it[0]) || !single(it[1]) || it[0].t != start ||
        it[1].t != start + (level == 0 ? 1500 : 500) || it[2].t != start + 2000 ||
        it[2].technique != rhythm::Technique::Pick || it[1].t + window + 1 >= it[2].t - window)
        return std::nullopt;

    // Prefer the next downbeat so the repaired string is heard straight away.
    const auto spare = [&](int lane) {
        return lane >= 0 && lane < width && lane != it[0].l && lane != it[1].l;
    };
    int lane = it[2].l;
    if (!spare(lane)) {
        lane = 0;
        while (lane < width && !spare(lane))
            ++lane;
    }
    if (lane == width)
        return std::nullopt;
    return StringRepair(target, lane, window, it[0], it[1]);
}
} // namespace battle
