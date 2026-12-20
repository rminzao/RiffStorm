#pragma once
#include "variation.h"
#include <algorithm>
#include <cstdlib>
#include <optional>
#include <stdexcept>

namespace battle {
struct VariationHit {
    Side target;
    int stamp, at; // Score slot and actual physical press (or original expiry).
    rhythm::Judgement result;
    int penalty; // Informational. Only the host may debit the shared HP.

    int resolvedAt() const { return std::max(stamp, at); }
    bool operator==(const VariationHit &) const = default;
};

// One router for the target, bound to its stable, already reset Session.
// Feed every calibrated edge before stepping the main judge with baseKeys().
// Keep routing until the intercepted key comes up, even after the response.
class VariationInput {
    using Keys = rhythm::Keys;
    using Session = rhythm::Session;
    using J = rhythm::Judgement;

  public:
    VariationInput(const Variation &plan, Side side, const Session &original)
        : base(original), target(side), note(plan.extra()), previous(original.held), filtered(original.held),
          lockAt(plan.start() - rhythm::hitWindow(original.level, true)), blocked(plan.call().empty()) {
        if ((target != Side::Player && target != Side::Rival) || note.l < 0 || note.l >= base.lanes)
            throw std::invalid_argument("Alvo ou botão da variação inválido.");
        if (std::any_of(plan.call().begin(), plan.call().end(), [](const auto &n) { return n.d != 0; }))
            throw std::invalid_argument("Esta entrada aceita apenas a palhetada adicional.");
        extra.reset({note}, base.level, 0, true, base.assist);
        extra.observe(true);
    }
    VariationInput(const Variation &, Side, Session &&) = delete;

    bool block(int ms) {
        if (paused || blocked || ms < now || ms >= lockAt)
            return false;
        now = ms;
        blocked = true;
        return true;
    }

    void pause() { paused = true; }
    void resume() { paused = false; }
    int time() const { return now; }
    const Keys &baseKeys() const { return filtered; }
    bool awaitingRelease() const { return captured; }

    bool step(int ms, const Keys &physical) {
        if (paused || ms < now)
            return false;
        now = ms;
        filtered = physical;
        const int lane = note.l;
        const int gap = std::abs(ms - note.t);
        // A just-late press must not add a stray on the main track to the
        // extra note's miss. Outside this small neighbourhood route normally.
        const int nearby = std::max(175, extra.window() + rhythm::chordGraceMs);
        const bool down = physical[lane] && !previous[lane];
        previous = physical;
        if (!physical[lane])
            captured = false;
        if (blocked)
            return true;
        if (down && gap <= nearby)
            captured = !baseClaims(ms, physical);
        if (captured)
            filtered[lane] = false;

        // Only a fresh, in-window press can claim this pick. An early grip
        // held across the boundary cannot turn into a hit on the next frame.
        if (!judgement) {
            Keys attempt{};
            attempt[lane] = captured && down && gap <= extra.window();
            extra.step(ms, attempt);
            if (!extra.events.empty()) {
                const auto &event = extra.events.front();
                const int penalty = event.result == J::Passed ? rhythm::rules[extra.level].penalty : 0;
                judgement = VariationHit{target, event.stamp, event.at, event.result, penalty};
                extra.events.clear();
            }
        }
        return true;
    }

    std::optional<VariationHit> result() const {
        if (!judgement || now < judgement->resolvedAt())
            return std::nullopt;
        return judgement;
    }

    std::optional<VariationHit> take() {
        if (consumed)
            return std::nullopt;
        auto hit = result();
        consumed = hit.has_value();
        return hit;
    }

  private:
    const Session &base;
    Session extra;
    Side target;
    rhythm::Note note;
    Keys previous, filtered;
    int lockAt, now = 0;
    bool blocked, paused = false, captured = false, consumed = false;
    std::optional<VariationHit> judgement;

    bool baseClaims(int ms, const Keys &physical) const {
        // Normal Betim has no competing attack here. If an edit overlaps
        // the windows, let the real Session rules settle the priority in a
        // copy, including a chord whose first finger extended its deadline.
        const int earliest = ms - base.window() - rhythm::chordGraceMs;
        auto it = std::lower_bound(base.notes.begin(), base.notes.end(), rhythm::Note{earliest, 0, 0});
        for (; it != base.notes.end() && it->t <= ms + base.window(); ++it) {
            if (base.state[it - base.notes.begin()] || base.button(it->l, it->t) != note.l)
                continue;
            Session probe = base;
            probe.observe(true);
            probe.step(ms, physical);
            for (const auto &event : probe.events) {
                if (event.result == J::Perfect || event.result == J::Good || event.result == J::Assisted) {
                    const auto &hit = probe.notes[event.note];
                    if (probe.button(hit.l, hit.t) == note.l)
                        return true;
                }
            }
            break;
        }
        return false;
    }
};
} // namespace battle
