#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>

namespace input {
struct DuelPause {
    int audioMs, judgeMs;
    bool seek;
};

// Freeze playback before sampling audioNow. Use judgeMs for the last
// input batch, and seek to audioMs only when the callback ran past it.
// The duel runs at 100% speed. The video offset is purely presentational.
[[nodiscard]] constexpr DuelPause duelPause(int audioNow, int eventAge, int offset, int judged) noexcept {
    using Time = std::int64_t;
    constexpr Time low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
    const Time raw = audioNow;
    const Time event = std::max(low, raw - std::max(0, eventAge));
    // Never replay a judged phrase. Before the count-in Match starts at
    // zero while the audio can be negative. Keep the lead-in intact, even
    // when the calibrated judge is already ahead of that audio position.
    const Time audio = std::min(raw, std::max(event, Time{judged} + offset));
    const Time judge = std::max(Time{judged}, audio - offset);
    return {int(audio), int(std::min(judge, high)), audio < raw};
}
} // namespace input
