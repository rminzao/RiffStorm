#pragma once
#include "chart.h"
#include <algorithm>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace rhythm {
// For a time-sorted chart. Return additional PCM frames, not interleaved
// samples. A positive offset means the judge trails the playback clock.
[[nodiscard]] constexpr std::int64_t endingSilenceFrames(std::span<const Note> notes, std::int64_t mixFrames,
                                                         int level, bool assist, int offsetMs,
                                                         int sampleRate = 44'100) {
    if (level < 0 || level >= levels || sampleRate <= 0 || mixFrames < 0)
        throw std::invalid_argument("Invalid ending parameters");
    if (notes.empty())
        return 0;

    const int window = hitWindow(level, assist);
    std::int64_t requiredMs = 0;
    int previous = -1;
    for (const auto &note : notes) {
        if (note.t < 0 || note.d < 0 || note.t < previous)
            throw std::invalid_argument("Invalid chart timing");

        // Deadlines are inclusive. The first finger may arrive on the
        // last legal tick and extend this chord, even before a later pick.
        const int expiry = window + (note.t == previous ? chordGraceMs : 0) + 1;
        // Early release tolerance forgives a player letting go. It should
        // never shorten the time available to hold the full authored tail.
        const auto due = std::int64_t{note.t} + std::max(note.d, expiry);
        requiredMs = std::max(requiredMs, due);
        previous = note.t;
    }

    const auto ms = requiredMs + offsetMs;
    if (ms <= 0)
        return 0;
    // Round up in PCM time, even when the display rounds to a whole ms.
    // Split seconds first to avoid overflow of the intermediate product.
    const auto frames = ms / 1000 * sampleRate + (ms % 1000 * sampleRate + 999) / 1000;
    return std::max<std::int64_t>(0, frames - mixFrames);
}
} // namespace rhythm
