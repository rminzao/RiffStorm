#pragma once
#include <compare>
#include <vector>

namespace rhythm {
inline constexpr int levels = 5;
inline constexpr int laneCount = 5;
inline constexpr int assistMs = 45;
inline constexpr int chordGraceMs = 70;

struct Difficulty {
    int lanes, window, perfect, scroll, penalty;
};

inline constexpr Difficulty rules[levels] = {{3, 155, 75, 85, 3},
                                             {4, 130, 55, 100, 4},
                                             {5, 105, 45, 115, 5},
                                             {5, 85, 35, 135, 6},
                                             {5, 65, 26, 160, 7}};

constexpr int hitWindow(int difficulty, bool assist) {
    return rules[difficulty].window + (assist ? assistMs : 0);
}

// The optional fourth field is omitted by legacy triples and the C bridge.
enum class Technique { Pick = 0, Hammer = 1, Pull = 2 };
struct Note {
    int t, l, d; // onset in ms, zero-based lane, duration in ms
    Technique technique = Technique::Pick;
    auto operator<=>(const Note &) const = default;
};
using Chart = std::vector<Note>;
} // namespace rhythm
