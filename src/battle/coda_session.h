#pragma once
#include "coda.h"
#include "opponent.h"
#include "rehearsal_chart.h"
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace battle {
// Prepare before the earliest eligible coda press. The main match retains
// only its four rounds. Every timestamp here is absolute calibrated song time.
class CodaSession {
    using Keys = rhythm::Keys;
    using Session = rhythm::Session;
    using Transition = Opponent::Transition;

  public:
    static constexpr int beginMs = Duel::duration(Arrangement::Stage);
    static constexpr int endMs = beginMs + Duel::codaMs;

    explicit CodaSession(const rhythm::Chart &full, int level, bool assist = false) {
        checkRehearsalChart(full, level, Arrangement::Stage);
        const auto split = std::lower_bound(full.begin(), full.end(), rhythm::Note{beginMs, 0, 0});
        prepare(human, {split, full.end()}, level, assist);
        prepare(jo, human.notes, level, false);

        // Keep the original random draws on every preceding attack. A new
        // Opponent over just the coda would restart Jo's performance.
        const Opponent original(full, level, 2019);
        // Opponent bounds jitter by a third of the distance to the next
        // onset. The midpoint therefore separates the two sets of presses,
        // including an early attack of the first coda chord.
        const int midpoint = (split[-1].t + split->t) / 2;
        for (const auto &edge : original.replay()) {
            if (edge.ms < midpoint)
                rivalLead.held = edge.keys;
            else if (edge.ms < beginMs)
                rivalLead.capture(jo, edge.ms, edge.keys, {});
            else if (edge.ms < endMs)
                tape.push_back(edge);
        }
    }

    // Feed the physical baseline before the early window, then all edges.
    // 'claimed' marks presses already belonging to a fourth-round note.
    // Forward stageKeys() to the main judge to avoid penalizing an early
    // coda attack as a stray there. Held buttons never create a new press.
    bool remember(int ms, const Keys &keys, const Keys &claimed = {}) {
        if (closed || finalDuel || paused || ms < lastInput || ms >= beginMs)
            return false;
        lastInput = ms;
        humanLead.capture(human, ms, keys, claimed);
        return true;
    }

    // Call before Match::step if a manual edit may have moved a late note
    // into the first coda window. Let an isolated copy of the real judge
    // settle competing presses, including assistance and chord extensions.
    // The released stage chart has no such overlap and never needs a copy.
    bool rememberStage(const Session &stage, int ms, const Keys &keys) {
        if (stage.notes.empty() || stage.notes.back().t >= beginMs)
            throw std::invalid_argument("Use a sessão das quatro rodadas antes da coda.");
        Keys claimed{};
        const int latest = stage.notes.back().t + stage.window() + rhythm::chordGraceMs;
        if (ms >= beginMs - human.window() && ms < beginMs && ms <= latest && keys != humanLead.held) {
            Session probe = stage;
            probe.observe(true);
            probe.step(ms, keys);
            for (const auto &hit : probe.events) {
                using enum rhythm::Judgement;
                if (hit.result == Perfect || hit.result == Good || hit.result == Assisted)
                    claimed[probe.button(probe.notes[hit.note].l, hit.stamp)] = true;
            }
        }
        return remember(ms, keys, claimed);
    }

    Keys stageKeys() const {
        Keys keys = humanLead.held;
        for (int lane = 0; lane < rhythm::laneCount; ++lane)
            if (humanLead.reserved[lane])
                keys[lane] = false;
        return keys;
    }

    // Call at the 144 s cut after the two main judges have settled. No
    // pressure from the warm-up or the first four rounds is carried over.
    bool start(const Duel &duel, int playerHp, int rivalHp) {
        if (closed || finalDuel || paused)
            return false;
        if (!needsCoda(duel, playerHp, rivalHp)) {
            closed = duel.time() == duel.end() || duel.view(Side::Player).phase == Phase::Failed;
            return false;
        }
        finalDuel = duel;
        tiedHp = playerHp;
        humanLead.replay(human);
        rivalLead.replay(jo);
        now = beginMs;
        tick(human, now, human.held);
        advanceRival(now);
        return true;
    }

    bool step(int ms, const Keys &keys) {
        if (closed || !finalDuel || paused || ms < now)
            return false;
        now = std::min(ms, endMs);
        // Flush the last hold and outstanding misses, without starting
        // any new attack exactly on or beyond the end of the recording.
        tick(human, now, now == endMs ? human.held : keys);
        advanceRival(now);
        if (now == endMs) {
            outcome = compareCoda(*finalDuel, tiedHp, tiedHp, human.notes, human.level, human.events,
                                  jo.events, now);
            closed = true;
        }
        return true;
    }

    void pause() {
        if (!closed)
            paused = true;
    }
    void resume() { paused = false; }
    int time() const { return now; }
    const Session &player() const { return human; }
    const Session &opponent() const { return jo; }
    const std::optional<CodaResult> &result() const { return outcome; }

  private:
    static void prepare(Session &session, rhythm::Chart notes, int level, bool assist) {
        session.reset(std::move(notes), level, 0, true, assist);
        session.observe(true);
        // Only compareCoda owns HP. A Session normally awards it per finger.
        session.safeIntro = endMs;
        session.hp = 30;
    }

    static void tick(Session &session, int ms, const Keys &keys) {
        session.step(ms, keys);
        session.power = 0;
    }

    struct Lead {
        Keys held{}, reserved{};
        std::vector<Transition> pending;

        void capture(const Session &judge, int ms, const Keys &keys, const Keys &claimed) {
            Keys next = reserved;
            for (int lane = 0; lane < rhythm::laneCount; ++lane)
                if (!keys[lane])
                    next[lane] = false;
            for (const auto &note : judge.notes) {
                if (note.t > ms + judge.window())
                    break;
                if (keys[note.l] && !held[note.l] && !claimed[note.l])
                    next[note.l] = true;
            }
            if (next != reserved)
                pending.push_back({ms, next});
            held = keys;
            reserved = next;
        }

        void replay(Session &judge) {
            for (const auto &edge : pending)
                tick(judge, edge.ms, edge.keys);
            // Restore the physical grip without manufacturing a down edge
            // for a key still held from the fourth round.
            judge.held = held;
            pending.clear();
        }
    };

    Session human, jo;
    Lead humanLead, rivalLead;
    std::vector<Transition> tape;
    std::size_t cursor = 0;
    std::optional<Duel> finalDuel;
    std::optional<CodaResult> outcome;
    int tiedHp = 0, now = 0, lastInput = 0;
    bool paused = false, closed = false;

    void advanceRival(int ms) {
        while (cursor < tape.size() && tape[cursor].ms <= ms) {
            const auto &edge = tape[cursor++];
            tick(jo, edge.ms, edge.keys);
        }
        tick(jo, ms, jo.held);
    }
};
} // namespace battle
