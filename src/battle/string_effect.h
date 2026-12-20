#pragma once
#include "string_repair.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>

namespace battle {
struct StringCue {
    StringState state = StringState::Hidden;
    int lane = -1, startsAt = -1, endsAt = -1, restoredAt = -1, hits = 0;
    std::array<int, 2> picks{};
    std::array<rhythm::Judgement, 2> results{};

    bool warning() const { return state == StringState::Preview; }
    bool altered() const { return state == StringState::Broken; }
    bool operator==(const StringCue &) const = default;
};

// An observer, not another judge. Both prospective targets are checked
// before play, so a reversal uses the same two timestamps as the attack.
class StringEffect {
  public:
    StringEffect(const rhythm::Chart &chart, int level, Arrangement version = Arrangement::Rehearsal)
        : count(Duel::rounds(version)) {
        for (int r = 0; r < count; ++r)
            for (auto side : {Side::Player, Side::Rival})
                plans[r][int(side)] = planStringRepair(chart, level, r, version, side);
    }

    bool available(int round) const {
        return round >= 0 && round < count && plans[round][0] && plans[round][1];
    }

    // At the preview cut, advance both observers first. Supply only the
    // final target after defence. A block seals this round without a cue.
    bool preview(Side target) {
        if (paused || now < Duel::introMs || (now - Duel::introMs) % Duel::roundMs != Duel::previewAt ||
            (target != Side::Player && target != Side::Rival && target != Side::None))
            return false;
        const int round = (now - Duel::introMs) / Duel::roundMs;
        if (round == sealed || !available(round))
            return false;
        sealed = round;
        results = {};
        active.reset();
        if (target != Side::None) {
            active = plans[round][int(target)];
            active->advance(now);
        }
        return true;
    }

    void pause() { paused = true; }
    void resume() { paused = false; }

    // Use the ordered, already consolidated batch before expiring the
    // effect. A late frame can contain both repairs and the start of bar 12.
    bool advance(int ms, std::span<const GroupResult> groups = {}) {
        if (paused || ms < now ||
            std::any_of(groups.begin(), groups.end(), [ms](const auto &e) { return e.at > ms; }))
            return false;
        if (active) {
            for (const auto &event : groups)
                if (active->record(event))
                    results[int(event.stamp == active->picks()[1].t)] = event.result;
            active->advance(ms);
            if (ms >= Duel::introMs + (sealed + 1) * Duel::roundMs)
                active.reset();
        }
        now = ms;
        return true;
    }

    StringCue view(Side side) const {
        if (!active || active->target() != side)
            return {};
        const auto &picks = active->picks();
        return {active->state(side),  active->lane(), active->start(),          active->endMs(),
                active->restoredAt(), active->hits(), {picks[0].t, picks[1].t}, results};
    }

  private:
    std::array<std::array<std::optional<StringRepair>, 2>, Duel::maxRounds> plans;
    std::optional<StringRepair> active;
    std::array<rhythm::Judgement, 2> results{};
    int count, now = 0, sealed = -1;
    bool paused = false;
};
} // namespace battle
