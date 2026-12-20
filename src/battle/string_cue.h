#pragma once
#include "side.h"
#include <array>

// Sound and display consume the same timing without importing the judges.
namespace rhythm {
enum class Judgement;
}

namespace battle {
enum class StringState { Hidden, Preview, Broken, Repaired, Expired };

struct StringCue {
    StringState state = StringState::Hidden;
    int lane = -1, startsAt = -1, endsAt = -1, restoredAt = -1, hits = 0;
    std::array<int, 2> picks{};
    std::array<rhythm::Judgement, 2> results{};

    bool warning() const { return state == StringState::Preview; }
    bool altered() const { return state == StringState::Broken; }
    bool operator==(const StringCue &) const = default;
};
} // namespace battle
