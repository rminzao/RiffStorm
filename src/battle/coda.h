#pragma once
#include "duel.h"
#include <algorithm>
#include <array>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace battle {
enum class CodaDecision { NotPlayed, Player, Rival, ExactTie };

struct CodaScore {
    int hp = 0;
    int complete = 0, mistakes = 0;
    // Mean absolute error in ms is absoluteMs / fingers. With zero valid
    // attacks it is undefined, never a perfect zero-ms performance.
    std::int64_t absoluteMs = 0;
    int fingers = 0;
    std::array<int, 4> afterBar{};
    bool operator==(const CodaScore &) const = default;
};

struct CodaResult {
    CodaScore player, rival;
    CodaDecision decision = CodaDecision::NotPlayed;
    bool operator==(const CodaResult &) const = default;
};

inline bool needsCoda(const Duel &duel, int playerHp, int rivalHp) {
    return duel.end() == Duel::duration(Arrangement::Stage) && duel.time() == duel.end() &&
           duel.view(Side::Player).phase == Phase::Finished && playerHp == rivalHp;
}

namespace coda_detail {
constexpr int start = Duel::duration(Arrangement::Stage);
constexpr int end = start + Duel::codaMs;
constexpr int barMs = Duel::codaMs / 4;

struct Finger {
    int award = end, failure = end;
};

struct Change {
    int at, stamp, points;
    auto operator<=>(const Change &) const = default;
};

inline CodaScore score(const rhythm::Chart &notes, int level, const std::vector<rhythm::HitEvent> &events) {
    using J = rhythm::Judgement;
    const int cost = rhythm::rules[level].penalty;
    const int window = rhythm::hitWindow(level, true);
    std::vector<Finger> fingers(notes.size());
    std::vector<Change> changes;
    // The observer records at most one standalone wrong press per snapshot.
    std::vector<bool> stray(Duel::codaMs);
    for (const auto &e : events) {
        if (e.at < 0 || e.at >= end || e.result <= J::Idle || e.result > J::Passed)
            throw std::invalid_argument("Evento fora da coda.");
        if (e.note == -1 && e.result == J::Wrong && e.at >= start) {
            if (!stray[e.at - start])
                changes.push_back({e.at, -1, -cost});
            stray[e.at - start] = true;
            continue;
        }
        if (e.note < 0 || e.note >= int(notes.size()) || e.stamp != notes[e.note].t)
            throw std::invalid_argument("Evento sem nota correspondente na coda.");
        auto &finger = fingers[e.note];
        if (e.result == J::Perfect || e.result == J::Good || e.result == J::Assisted) {
            if (e.at < e.stamp - window || e.at > e.stamp + window + rhythm::chordGraceMs)
                throw std::invalid_argument("Acerto fora da janela da coda.");
            finger.award = std::min(finger.award, e.at);
        } else {
            // A penalty may name the head of a chord, even if that finger hit.
            finger.failure = std::min(finger.failure, e.at);
        }
    }

    CodaScore result;
    for (std::size_t first = 0; first < notes.size();) {
        const int t = notes[first].t;
        int at = t, firstAward = end, failure = end, error = 0;
        bool missing = false;
        std::size_t past = first;
        while (past < notes.size() && notes[past].t == t) {
            const auto &finger = fingers[past];
            failure = std::min(failure, finger.failure);
            if (finger.award == end) {
                missing = true;
            } else {
                firstAward = std::min(firstAward, finger.award);
                at = std::max({at, finger.award, t + notes[past].d});
                error += std::abs(finger.award - t);
            }
            ++past;
        }
        if (missing || failure != end) {
            // No event at all is still a missed group. Prefer the observer's
            // actual deadline, including any partial chord extension.
            if (failure == end) {
                int deadline = t + window;
                if (firstAward != end)
                    deadline = std::max(deadline, firstAward + rhythm::chordGraceMs);
                failure = deadline + 1;
            }
            changes.push_back({std::max(t, failure), t, -cost});
        } else {
            ++result.complete;
            result.fingers += int(past - first);
            result.absoluteMs += error;
            changes.push_back({at, t, 2});
        }
        first = past;
    }

    // Resolve mixed chords, holds and stray taps on the same audio clock.
    // A bar ends before an event stamped on the next downbeat.
    std::sort(changes.begin(), changes.end());
    result.hp = 30;
    auto change = changes.begin();
    for (int bar = 1; bar <= 4; ++bar) {
        while (change != changes.end() && change->at < start + bar * barMs) {
            result.hp = std::clamp(result.hp + change->points, 0, 100);
            result.mistakes += change->points < 0;
            ++change;
        }
        result.hp = std::max(0, result.hp - bar);
        result.afterBar[bar - 1] = result.hp;
    }
    return result;
}

inline CodaDecision decide(const CodaScore &a, const CodaScore &b) {
    if (a.hp != b.hp)
        return a.hp > b.hp ? CodaDecision::Player : CodaDecision::Rival;
    if (a.complete != b.complete)
        return a.complete > b.complete ? CodaDecision::Player : CodaDecision::Rival;
    if (!a.complete)
        return CodaDecision::ExactTie;
    const auto left = a.absoluteMs * b.fingers, right = b.absoluteMs * a.fingers;
    if (left == right)
        return CodaDecision::ExactTie;
    return left < right ? CodaDecision::Player : CodaDecision::Rival;
}
} // namespace coda_detail

// Run once with the validated coda slice and two full Session observation
// streams. Indices are local to the slice, timestamps absolute. Session does
// not emit a successful release, so both judges must reach observedUntil.
inline CodaResult compareCoda(const Duel &duel, int playerHp, int rivalHp, const rhythm::Chart &notes,
                              int level, const std::vector<rhythm::HitEvent> &playerEvents,
                              const std::vector<rhythm::HitEvent> &rivalEvents, int observedUntil) {
    if (!needsCoda(duel, playerHp, rivalHp))
        return {};
    if (observedUntil < coda_detail::end)
        throw std::invalid_argument("Aguarde o fim da coda em 152000 ms.");
    if (level < 0 || level >= rhythm::levels || notes.empty())
        throw std::invalid_argument("Mapa da coda inválido.");
    for (std::size_t i = 0; i < notes.size(); ++i) {
        const auto &n = notes[i];
        if (n.t < coda_detail::start || n.t >= coda_detail::end || n.d < 0 || n.d >= coda_detail::end - n.t ||
            n.l < 0 || n.l >= rhythm::rules[level].lanes ||
            (i && (n.t < notes[i - 1].t || (n.t == notes[i - 1].t && n.l <= notes[i - 1].l))))
            throw std::invalid_argument("Use apenas as notas ordenadas da coda.");
    }
    const auto a = coda_detail::score(notes, level, playerEvents);
    const auto b = coda_detail::score(notes, level, rivalEvents);
    return {a, b, coda_detail::decide(a, b)};
}
} // namespace battle
