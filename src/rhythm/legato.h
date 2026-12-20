#pragma once
#include "chart.h"
#include <array>

namespace rhythm {
using Keys = std::array<bool, laneCount>;
inline constexpr int legatoGapMs = 600;

// Marker validation shared by the editor, the highway and the judge. The chart
// is sorted by time. A chord or a sustain on either side requires a fresh pick.
inline Technique effectiveTechnique(const Chart &notes, int index) {
    if (index <= 0 || index >= int(notes.size()))
        return Technique::Pick;
    const Note &from = notes[index - 1];
    const Note &to = notes[index];
    if (to.technique == Technique::Pick || from.d || to.d || from.t < 0 || from.t >= to.t ||
        to.t - from.t > legatoGapMs || from.l < 0 || from.l >= laneCount || to.l < 0 || to.l >= laneCount ||
        (index > 1 && notes[index - 2].t == from.t) ||
        (index + 1 < int(notes.size()) && notes[index + 1].t == to.t))
        return Technique::Pick;
    if (to.technique == Technique::Hammer && from.l < to.l)
        return Technique::Hammer;
    if (to.technique == Technique::Pull && from.l > to.l && from.technique != Technique::Pick)
        return Technique::Pull;
    return Technique::Pick;
}

// Release the top fret only if doing so actually exposes the destination.
inline bool moveFinger(Keys &grip, const Note &from, const Note &to) {
    if (!grip[from.l])
        return false;
    if (to.technique == Technique::Hammer) {
        if (grip[to.l])
            return false;
        grip[to.l] = true;
        return true;
    }
    if (to.technique != Technique::Pull || !grip[to.l])
        return false;
    for (int l = to.l + 1; l < from.l; ++l)
        if (grip[l])
            return false;
    grip[from.l] = false;
    return true;
}

// Run once after sorting or editing, never per frame. An impossible marker
// becomes a conventional pick and can start a new phrase without changing time.
inline int normalizeTechniques(Chart &notes) {
    Keys grip{};
    int corrected = 0;
    for (int i = 0; i < int(notes.size()); ++i) {
        Note &note = notes[i];
        if (effectiveTechnique(notes, i) != Technique::Pick && moveFinger(grip, notes[i - 1], note))
            continue;
        corrected += note.technique != Technique::Pick;
        note.technique = Technique::Pick;
        grip = {};
        if (note.l >= 0 && note.l < laneCount)
            grip[note.l] = true;
    }
    return corrected;
}

// A phrase remembers exactly one legal next movement. Each held finger had to
// land a real note in the phrase. Extra keys or a changed grip invalidate it.
class Legato {
    int nextGroup = -1, playedAt = 0;
    Keys grip{}, expected{};

  public:
    void cancel() { nextGroup = -1; }

    int transition(int t, const Keys &before, const Keys &after) const {
        return nextGroup >= 0 && t > playedAt && before == grip && after == expected ? nextGroup : -1;
    }

    void arm(const Chart &notes, int index, int group, bool continued, int t, const Keys &keys) {
        const Technique next = effectiveTechnique(notes, index + 1);
        if (next == Technique::Pick)
            return;
        const auto &current = notes[index];
        if (!continued) {
            Keys root{};
            root[current.l] = true;
            if (current.technique != Technique::Pick || keys != root)
                return;
        }
        expected = keys;
        if (!moveFinger(expected, current, notes[index + 1]))
            return;
        grip = keys;
        playedAt = t;
        nextGroup = group + 1;
    }
};
} // namespace rhythm
