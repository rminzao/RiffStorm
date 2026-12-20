#pragma once
#include "../rhythm/legato.h"
#include <algorithm>

namespace editor {
using rhythm::Chart;
using rhythm::Technique;

// Dragging can change time order. Work on a sorted copy and never invalidate
// the caller's selection or undo snapshots.
inline Technique suggested(const Chart &notes, int selected) {
    if (selected < 0 || selected >= int(notes.size()))
        return Technique::Pick;
    auto sorted = notes;
    std::sort(sorted.begin(), sorted.end());
    auto it = std::lower_bound(sorted.begin(), sorted.end(), notes[selected]);
    if (it == sorted.begin() || it == sorted.end())
        return Technique::Pick;
    it->technique = (it - 1)->l < it->l ? Technique::Hammer : Technique::Pull;
    rhythm::normalizeTechniques(sorted);
    return it->technique;
}

inline const char *buttonLabel(Technique technique) {
    switch (technique) {
    case Technique::Hammer:
        return "HAMMER-ON    [H]";
    case Technique::Pull:
        return "PULL-OFF    [H]";
    default:
        return "MARCAR LIGADO    [H]";
    }
}
} // namespace editor
