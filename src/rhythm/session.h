#pragma once
#include "legato.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <stdexcept>
#include <utility>

namespace rhythm {
enum class Judgement { Idle, Perfect, Good, Assisted, Wrong, Dropped, Passed };

// Optional per-attack details for the battle coordinator. The frame summary
// alone can hide a missed chord when another attack arrives in the same frame.
struct HitEvent {
    int stamp, at;
    Judgement result;
    int note;
    bool operator==(const HitEvent &) const = default;
};

// The host can present the latest result without playing an error for every
// missing colour. Keep a combo milestone even if two buttons landed together.
struct Feedback {
    Judgement last = Judgement::Idle;
    bool warning = false;
    int milestone = 0;
};

class Session {
  public:
    // A replay can reuse the same Round and the same chart. This identity
    // changes only on reset and is never part of the score or saved progress.
    std::uint64_t generation() const noexcept { return runGeneration; }

    int level = 1, scroll = 100, lanes = 4;
    bool practice = false, assist = false, failed = false;
    Chart notes;
    std::vector<int> state; // 0 waiting, 1 hit, 2 passed
    int score = 0, combo = 0, best = 0, hits = 0, perfect = 0, assisted = 0, mistakes = 0;
    int power = 0, boost = -9999, hp = 55, broken = 0;
    int flash[laneCount]{}, end[laneCount]{}, attack[laneCount]{}, last = inactive;
    Keys held{};

    std::vector<HitEvent> events;
    int safeIntro = 0;
    void observe(bool enabled) {
        tracing = enabled;
        events.clear();
    }

    // Bind each attack to the physical button for its whole lifetime, including
    // the grace period of a chord and the final frames of a sustain.
    void mirror(int beginMs, int endMs, int penalty) {
        if (beginMs >= endMs || penalty < 1 || penalty > rules[level].penalty)
            throw std::invalid_argument("Invalid mirror window");
        for (auto &g : groups)
            if (g.time >= beginMs && g.time < endMs && !g.started && !g.penalized)
                g.mirrorPenalty = penalty;
        mirrorBegin = beginMs;
        mirrorEnd = endMs;
    }

    int button(int lane, int stamp) const {
        return lane >= 0 && lane < lanes && stamp >= mirrorBegin && stamp < mirrorEnd ? lanes - 1 - lane
                                                                                      : lane;
    }

    // The first inverted note is playable before the visual crossing. Use the
    // closest live group inside the judgement window, with held tails first.
    int receptorButton(int lane, int now) const {
        if (mirrorEnd == 0 || lane < 0 || lane >= lanes)
            return lane;
        if (end[lane] != inactive)
            return physical(groups[sustainGroup[lane]], lane);
        const Group *closest = nullptr;
        for (int i = firstActive; i < int(groups.size()) && groups[i].time <= now + window(); ++i) {
            const auto &g = groups[i];
            if (now <= g.deadline && (!closest || std::abs(g.time - now) < std::abs(closest->time - now)))
                closest = &g;
        }
        return closest ? physical(*closest, lane) : button(lane, now);
    }

    Session() {
        for (int l = 0; l < laneCount; ++l)
            flash[l] = end[l] = attack[l] = inactive;
    }

    int horizon() const { return 175000 / scroll; }
    int window() const { return hitWindow(level, assist); }
    struct PartialChord {
        int stamp, deadline, hit, total;
        bool operator==(const PartialChord &) const = default;
    };

    // For a positive finger label only, after the Session has stepped. Use
    // judge time, never the display offset. Report heads, not held tails.
    [[nodiscard]] std::optional<PartialChord> partialChord(int now) const {
        const int span = window();
        if (failed || now < last || std::int64_t(now) - last > 2 * span + chordGraceMs)
            return std::nullopt;

        // A later tap can reuse an earlier chord's colour. Inspect the small
        // range live at the last award, including notes expired since then.
        // Leave the normal label intact if two groups could own that tap.
        int first = firstActive;
        while (first && groups[first - 1].time >= last - span - chordGraceMs)
            --first;
        std::optional<PartialChord> result;
        for (int i = first; i < int(groups.size()) && groups[i].time <= last + span; ++i) {
            const auto &g = groups[i];
            if (!g.started || last > g.deadline)
                continue;
            int hit = 0;
            bool recent = false;
            for (int j = g.first; j < g.past; ++j) {
                if (state[j] == 1) {
                    ++hit;
                    recent |= attack[notes[j].l] == last;
                }
            }
            if (!recent)
                continue;
            if (result || g.penalized || now > g.deadline || hit == g.past - g.first)
                return std::nullopt;
            result = PartialChord{g.time, g.deadline, hit, g.past - g.first};
        }
        return result;
    }


    int multiplier(int t) const { return std::min(4, 1 + combo / 10) * (boost > t ? 2 : 1); }
    int pct() const { return notes.empty() ? 0 : 100 * (hits - broken) / int(notes.size()); }

    void reset(Chart chart, int difficulty, int speed = 0, bool training = false,
               bool assistEnabled = false) {
        if (difficulty < 0 || difficulty >= levels)
            throw std::invalid_argument("Invalid difficulty");
        *this = Session{};
        static std::atomic<std::uint64_t> nextGeneration{1};
        runGeneration = nextGeneration.fetch_add(1, std::memory_order_relaxed);
        level = difficulty;
        practice = training;
        assist = assistEnabled;
        scroll = speed ? std::clamp(speed, 50, 300) : rules[level].scroll;
        lanes = rules[level].lanes;

        if (!std::is_sorted(chart.begin(), chart.end()))
            std::sort(chart.begin(), chart.end());
        normalizeTechniques(chart);
        notes = std::move(chart);
        state.resize(notes.size());
        for (int i = 0; i < int(notes.size()); ++i) {
            const auto &n = notes[i];
            if (n.l < 0 || n.l >= laneCount || n.t < 0 || n.d < 0 || n.t > 900000 || n.d > 900000)
                throw std::invalid_argument("Invalid rhythm note");
            lanes = std::max(lanes, n.l + 1);
            if (i == 0 || n.t != notes[i - 1].t)
                groups.push_back({n.t, n.t + window(), n.t + rules[level].window, i, i});
            groups.back().past = i + 1;
        }
    }

    bool activate(int t) {
        if (power < 50 || t < boost)
            return false;
        boost = t + power * 80;
        power = 0;
        return true;
    }

    // Send every transition in song time, then an unchanged snapshot to advance
    // misses/holds. A frame may include several independent press/release pairs.
    Feedback step(int t, const Keys &keys) {
        Feedback feedback;
        expire(t, feedback);
        if (failed)
            return feedback;
        finishHolds(t);
        for (int l = 0; l < laneCount; ++l) {
            if (end[l] != inactive && !keys[physical(groups[sustainGroup[l]], l)]) {
                ++broken;
                end[l] = inactive;
                penalize(&groups[sustainGroup[l]], t, Judgement::Dropped, feedback);
            }
            if (end[l] != inactive)
                flash[l] = t;
        }
        if (failed || held == keys)
            return feedback;

        // A release can only claim the next marked note. A fresh press still
        // chooses the nearest available note of its colour, marked or not.
        const int linked = phrase.transition(t, held, keys);
        phrase.cancel();
        int landed = -1;
        if (linked >= 0) {
            const Group &g = groups[linked];
            if (notes[g.first].technique == Technique::Pull && !g.penalized && !state[g.first] &&
                std::abs(g.time - t) <= window()) {
                award(g.first, linked, t, feedback);
                landed = linked;
            }
        }
        bool stray = false;
        for (int l = 0; l < laneCount; ++l) {
            if (keys[l] && !held[l]) {
                landed = press(l, t, feedback);
                if (landed < 0)
                    stray = true;
            }
        }
        if (!stray && landed >= 0 && !groups[landed].penalized)
            phrase.arm(notes, groups[landed].first, landed, landed == linked, t, keys);
        held = keys;
        // Resolve stray buttons after the whole snapshot. The lane numbering
        // must not decide whether an incorrect chord keeps its multiplier.
        if (stray && !groups.empty() && t >= groups.front().time - std::max(175, window()))
            penalize(nearbyGroup(t), t, Judgement::Wrong, feedback);
        return feedback;
    }

  private:
    std::uint64_t runGeneration = 0;
    static constexpr int inactive = -5000;
    static constexpr int releaseToleranceMs = 75;
    struct Group {
        int time, deadline, strictDeadline, first, past;
        bool started = false, penalized = false;
        int mirrorPenalty = 0;
    };
    std::vector<Group> groups;
    bool tracing = false;
    int mirrorBegin = 0, mirrorEnd = 0;

    int physical(const Group &group, int lane) const { return group.mirrorPenalty ? lanes - 1 - lane : lane; }
    Legato phrase;
    int firstActive = 0;
    int sustainGroup[laneCount]{};

    // One charge per musical attack. A missed head, a broken sustain and a
    // wrong button on the same chord share this record, even across updates.
    void penalize(Group *group, int t, Judgement reason, Feedback &feedback) {
        phrase.cancel();
        if (group && group->penalized)
            return;
        if (group)
            group->penalized = true;
        ++mistakes;
        combo = 0;
        last = t;
        feedback.last = reason;
        const int before = hp;
        const int damage = group && group->mirrorPenalty                 ? group->mirrorPenalty
                           : !group && t >= mirrorBegin && t < mirrorEnd ? (rules[level].penalty + 1) / 2
                                                                         : rules[level].penalty;
        if (!safeIntro || (group ? group->time : t) >= safeIntro)
            hp = std::max(0, hp - damage);
        if (tracing)
            events.push_back({group ? group->time : t, t, reason, group ? group->first : -1});
        if (!practice && before > 20 && hp <= 20)
            feedback.warning = true;
        if (!practice && hp == 0)
            failed = true;
    }

    // Include recently expired groups to avoid charging a just-late tap twice.
    // In long rests stray taps are still mistakes, independent of distant notes.
    Group *nearbyGroup(int t) {
        auto it = std::lower_bound(groups.begin(), groups.end(), t,
                                   [](const Group &g, int time) { return g.time < time; });
        if (it != groups.begin() && (it == groups.end() || t - (it - 1)->time <= it->time - t))
            --it;
        const int span = std::max(175, it->deadline - it->time + chordGraceMs);
        return std::abs(t - it->time) <= span ? &*it : nullptr;
    }

    void finishHolds(int t) {
        for (int l = 0; l < laneCount; ++l) {
            const int due = end[l] - releaseToleranceMs;
            if (end[l] != inactive && t >= due) {
                score += 50 * multiplier(due);
                end[l] = inactive;
            }
        }
    }

    void expire(int t, Feedback &feedback) {
        // Scan only the live edge. A chord extension belongs to that chord alone.
        for (int i = firstActive; !failed && i < int(groups.size()) && groups[i].time + window() < t; ++i) {
            Group &g = groups[i];
            if (t <= g.deadline)
                continue;
            bool missed = false;
            for (int j = g.first; j < g.past; ++j) {
                if (state[j] == 0) {
                    state[j] = 2;
                    missed = true;
                }
            }
            if (missed) {
                finishHolds(g.deadline);
                penalize(&g, g.deadline + 1, Judgement::Passed, feedback);
            }
            if (i == firstActive)
                ++firstActive;
        }
    }

    int press(int lane, int t, Feedback &feedback) {
        int selected = -1, groupIndex = -1, gap = window() + chordGraceMs + 1;
        for (int i = firstActive; i < int(groups.size()) && groups[i].time <= t + window(); ++i) {
            const Group &g = groups[i];
            const int distance = std::abs(g.time - t);
            if (t > g.deadline || distance >= gap)
                continue;
            for (int j = g.first; j < g.past; ++j) {
                if (state[j] == 0 && physical(g, notes[j].l) == lane) {
                    selected = j;
                    groupIndex = i;
                    gap = distance;
                    break;
                }
            }
        }
        if (selected >= 0)
            award(selected, groupIndex, t, feedback);
        return groupIndex;
    }

    void award(int selected, int groupIndex, int t, Feedback &feedback) {
        Group &g = groups[groupIndex];
        const int gap = std::abs(g.time - t);
        if (!g.started) {
            g.started = true;
            if (g.past - g.first > 1) {
                g.deadline = std::max(g.deadline, t + chordGraceMs);
                // A chord which was already Good without assist keeps its full score.
                if (gap <= rules[level].window)
                    g.strictDeadline = std::max(g.strictDeadline, t + chordGraceMs);
            }
        }
        const auto &n = notes[selected];
        state[selected] = 1;
        ++hits;
        if (!g.penalized)
            ++combo;
        if (combo > 0 && combo % 40 == 0)
            feedback.milestone = combo;
        best = std::max(combo, best);
        if (!safeIntro || g.time >= safeIntro)
            hp = std::min(100, hp + 2);

        const bool clean = gap <= rules[level].perfect;
        const bool helped = assist && (t < g.time - rules[level].window || t > g.strictDeadline);
        perfect += clean;
        assisted += helped;
        feedback.last = clean ? Judgement::Perfect : helped ? Judgement::Assisted : Judgement::Good;
        if (tracing)
            events.push_back({g.time, t, feedback.last, selected});
        score += (clean ? 100 : helped ? 40 : 70) * multiplier(t);
        if (boost <= t)
            power = std::min(100, power + 3);
        flash[n.l] = attack[n.l] = last = t;
        end[n.l] = n.d ? n.t + n.d : inactive;
        sustainGroup[n.l] = groupIndex;
    }
};
} // namespace rhythm
