#pragma once
#include "duel.h"
#include <algorithm>
#include <array>
#include <optional>
#include <span>

namespace battle {
// Five fixed preview slots, separate from both Sessions and the source chart.
// Selection is by the original onset. Never splice rows into a live judge.
class Variation {
    using J = rhythm::Judgement;
    using Notes = std::array<rhythm::Note, 5>;

  public:
    int start() const { return notes.front().t; }
    int previewMs() const { return start() - (Duel::impactAt - Duel::previewAt); }
    int endMs() const { return start() + Duel::impactEnd - Duel::impactAt; }
    int decisionMs() const { return notes[2].t + window + 1; }
    int marginMs() const { return notes[3].t - window - decisionMs(); }
    const rhythm::Note &extra() const { return notes[added]; }
    bool firstComplete() const { return hits == 7; }
    std::span<const rhythm::Note> call() const {
        return blocked ? std::span<const rhythm::Note>{} : std::span<const rhythm::Note>{notes};
    }

    // A successful defence or an existing inversion selects the untouched
    // base chart. Once the early window opens the first bar is committed.
    bool block(int ms) {
        if (blocked || ms < clock || ms >= start() - window)
            return false;
        blocked = true;
        return true;
    }

    // Consume whole attacks from the confirmed target in audio order.
    // The optional sustain is visible from preview. A clean first bar may
    // only shorten it, never create a late obligation or move a note.
    bool record(int stamp, int at, J result) {
        if (blocked || at < clock || at > decisionMs() || result <= J::Idle || result > J::Passed)
            return false;
        for (int i = 0; i < 3; ++i) {
            if (notes[i].t != stamp)
                continue;
            const int bit = 1 << i;
            const bool hit = result == J::Perfect || result == J::Good || result == J::Assisted;
            if ((seen & bit) || at < stamp - window || at > stamp + window + int(!hit))
                return false;
            clock = at;
            seen |= bit;
            if (hit)
                hits |= bit;
            if (firstComplete())
                notes[3].d = 0;
            return true;
        }
        return false;
    }

    // On a delayed frame, dispatch pending groups before advancing the
    // clock. A late replay must not relax a sustain already in progress.
    bool advance(int ms) {
        if (blocked || ms < clock)
            return false;
        clock = ms;
        return true;
    }

  private:
    friend std::optional<Variation> planVariation(const rhythm::Chart &, int, int, Arrangement, bool);
    Variation(Notes shape, int index, int tolerance) : notes(shape), added(index), window(tolerance) {}

    Notes notes;
    int added, window;
    int clock = 0, seen = 0, hits = 0;
    bool blocked = false;
};

// The selected arrangement is already validated for ordinary play. Only
// a compatible four-pick call admits this optional power. A local colour
// edit is fine: the repeated pitch must keep the editor's chosen button.
inline std::optional<Variation> planVariation(const rhythm::Chart &base, int level, int roundIndex,
                                              Arrangement arrangement, bool previewHold = false) {
    if (level < 0 || level >= rhythm::levels ||
        (arrangement != Arrangement::Stage && arrangement != Arrangement::Rehearsal) || roundIndex < 0 ||
        roundIndex >= Duel::rounds(arrangement) || (previewHold && arrangement != Arrangement::Rehearsal))
        return std::nullopt;

    if (base.empty() ||
        (base.back().t >= Duel::duration(Arrangement::Rehearsal)) != (arrangement == Arrangement::Stage))
        return std::nullopt;
    const int start = Duel::introMs + roundIndex * Duel::roundMs + Duel::impactAt;
    const int end = start + Duel::impactEnd - Duel::impactAt;
    auto it = std::lower_bound(base.begin(), base.end(), rhythm::Note{start, 0, 0});
    const int width = rhythm::rules[level].lanes;
    Variation::Notes notes{};
    const int extra = level == 0 ? 1 : 2;
    const int repeat = level == 0 ? 2 : 1;
    constexpr int offsets[]{0, 500, 1500, 2000, 3500};
    for (int i = 0; i < 5; ++i) {
        if (i == extra)
            continue;
        if (it == base.end() || it->t != start + offsets[i] || it->l < 0 || it->l >= width || it->d ||
            it->technique != rhythm::Technique::Pick)
            return std::nullopt;
        notes[i] = *it++;
    }
    if (it != base.end() && it->t < end)
        return std::nullopt;
    // Beats two and four of the first bar are two picks of one pitch.
    // The second bar has no additional onset, even on Insano.
    notes[extra] = {start + offsets[extra], notes[repeat].l, 0};
    if (previewHold)
        notes[3].d = 640;
    Variation plan(notes, extra, rhythm::hitWindow(level, true));
    if (previewHold && plan.marginMs() <= 0)
        return std::nullopt;
    return plan;
}
} // namespace battle
