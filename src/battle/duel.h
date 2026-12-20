#pragma once
#include "../rhythm/session.h"
#include "charge_rules.h"
#include <optional>
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <stdexcept>

namespace battle {
enum class Arrangement { Rehearsal, Stage };
enum class Power { None, Invert, Shake, Riff, Difficulty, String, Steal, Improv };
enum class CutResult { None, Interrupted, Failed };
enum class Phase { Intro, Charge, Arm, Guard, Preview, Impact, Response, Result, Finished, Failed };

struct Options {
    int level = 1;
    int shakePercent = 100;
    bool reverse = false;
};

struct Layout {
    std::array<int, rhythm::laneCount> button{-1, -1, -1, -1, -1};
    int penalty = 0;
    bool inverted = false;
    bool operator==(const Layout &) const = default;
};

struct View {
    Phase phase = Phase::Intro;
    Side attacker = Side::None, target = Side::None, failed = Side::None;
    Power power = Power::None;
    Defense defense = Defense::None;
    int round = 0, charges = 0, bonus = 0;
    int startsAt = 0, endsAt = 0;
    int guardHits = 0, replyHits = 0, replySettled = 0;
    bool paused = false, warning = false, active = false, staticEdges = false;
    float edgePixels = 0;
    CutResult cut = CutResult::None;
    int shakeRequired = 0, shakeHits = 0, shakeMisses = 0;
    bool operator==(const View &) const = default;
};

// Betim, 120 BPM. All stamps are absolute song milliseconds supplied by the host.
// The two-track prototype can use two rounds. The complete arrangement has four.
class Duel {
  public:
    static constexpr int introMs = 16000, roundMs = 32000, maxCharges = ChargeBalances::limit, maxRounds = 4;

    static constexpr int armAt = 8000, guardAt = 10000, previewAt = 14000, impactAt = 18000;
    static constexpr int shakeEnd = 19000, impactEnd = 22000, replyEnd = 26000, resultAt = 30000;
    static constexpr int codaMs = 8000;
    static constexpr int rounds(Arrangement score) {
        switch (score) {
        case Arrangement::Rehearsal:
            return 2;
        case Arrangement::Stage:
            return maxRounds;
        }
        throw std::invalid_argument("Invalid battle arrangement");
    }
    static constexpr int duration(Arrangement score) { return introMs + rounds(score) * roundMs; }

    explicit Duel(Options player = {}, Options rival = {}, int rounds = maxRounds)
        : settings{player, rival}, count(rounds) {
        if (count < 1 || count > maxRounds)
            throw std::invalid_argument("Invalid battle length");
        for (auto options : settings)
            if (options.level < 0 || options.level >= rhythm::levels || options.shakePercent < 0 ||
                options.shakePercent > 100)
                throw std::invalid_argument("Invalid battle setup");
    }

    int time() const { return now; }
    int end() const { return introMs + count * roundMs; }

    bool canReverse(Side side) const { return settings[checked(side)].reverse; }
    std::optional<TransferReceipt> lastSteal() const { return transfer; }

    void setShake(int percent) { settings[0].shakePercent = std::clamp(percent, 0, 100); }
    void setReturn(bool enabled) { settings[0].reverse = enabled; }

    void pause() {
        if (!finished())
            paused = true;
    }

    // The caller resumes the audio at the frozen song position.
    void resume() { paused = false; }

    bool fail(Side side) {
        if (!running() || !valid(side))
            return false;
        failed = side;
        return true;
    }

    // Crossing multiple phase boundaries in one call must settle each exactly once.
    bool advance(int ms) {
        if (!running() || ms < now)
            return false;
        const int until = ms < end() ? ms : end();
        while (now < until) {
            if (now < introMs) {
                now = until < introMs ? until : introMs;
                continue;
            }
            int index = current();
            auto &round = history[index];
            const int base = start(index);
            const int next = until < base + roundMs ? until : base + roundMs;
            auto crosses = [&](int offset) { return now < base + offset && next >= base + offset; };
            if (crosses(armAt)) {
                for (int i = 0; i < 2; i++) {
                    int reward = round.charge[i].reward(groupCount(settings[i].level) * 4);
                    charges[i] = std::min(maxCharges, charges[i] + reward);
                }
            }
            if (crosses(previewAt) && round.power != Power::None && round.power != Power::Improv &&
                round.cut != CutResult::Interrupted)
                resolveDefense(round);
            // A late frame may cross defence, impact and the next charge
            // phrase. Commit on the original downbeat, once, in this order.
            if (crosses(impactAt) && round.power == Power::Steal) {
                transfer = charge_detail::resolve(base + impactAt, turn(index), round.defense, {charges},
                                                  round.cut == CutResult::Interrupted);
                charges = transfer->after.total;
            }
            if (crosses(replyEnd) && round.power == Power::Riff && round.defense != Defense::Block &&
                round.cut != CutResult::Interrupted && round.reply.hits() >= 3)
                bonus[id(round.target)] += 4;
            now = next;
        }
        return true;
    }

    // Only the attacking musician can spend a stored charge. The chart author
    // supplies safe phrase boundaries around every invertible section.
    bool attack(Side side, Power power) {
        if (phase() != Phase::Arm || paused || side != turn(current()) ||
            (power != Power::Invert && power != Power::Shake && power != Power::Riff &&
             power != Power::Difficulty && power != Power::String && power != Power::Steal &&
             power != Power::Improv))
            return false;
        auto &round = history[current()];
        if (round.power != Power::None || charges[id(side)] == 0)
            return false;
        --charges[id(side)];
        round.power = power;
        // A personal recovery has no hostile target, shield or reversal.
        round.target = power == Power::Improv ? Side::None : other(side);
        round.endsAt = start(current()) + (power == Power::Shake                            ? shakeEnd
                                           : power == Power::Riff || power == Power::Improv ? replyEnd
                                           : power == Power::Steal                          ? impactAt
                                                                                            : impactEnd);
        return true;
    }

    // Match holds the reservation until both picks settle. The defender
    // cannot spend in the meantime. Only this receipt debits a failed cut.
    bool settleCut(Side defender, int at, CutResult result) {
        if (phase() != Phase::Guard || paused || !valid(defender) || at > now ||
            (result != CutResult::Interrupted && result != CutResult::Failed))
            return false;
        auto &round = history[current()];
        const int i = id(defender), base = start(current());
        const int lastPick = base + guardAt + 500;
        const int firstGuard = base + (settings[i].level ? 12000 : 11500);
        const int deadline =
            lastPick + rhythm::hitWindow(settings[i].level, true) + int(result == CutResult::Failed);
        if (round.power == Power::None || defender != other(turn(current())) ||
            round.cut != CutResult::None || !charges[i] || at < lastPick || at > deadline ||
            now >= firstGuard)
            return false;
        round.cut = result;
        if (result == CutResult::Failed) {
            --charges[i];
        } else {
            // Keep the original power for the steal receipt at impact, but
            // remove its target before guard, mapping or reply can use it.
            round.target = Side::None;
            round.endsAt = at;
        }
        return true;
    }

    // The Match observer already consolidated both real picks. End only
    // this effect, without another award or an additional judgement.
    bool restoreString(Side side, int at) {
        if (!running() || !valid(side) || now < introMs || at > now)
            return false;
        auto &round = history[current()];
        const int second = start(current()) + impactAt + (settings[id(side)].level ? 500 : 1500);
        if (round.power != Power::String || round.target != side || round.defense == Defense::Block ||
            at < second || at >= round.endsAt)
            return false;
        round.endsAt = at;
        return true;
    }

    // Identify the group by chart onset, even if the last finger arrived later.
    // Send Idle while a chord is incomplete, then one consolidated judgement.
    // Only the rhythm engine decides accuracy. Each phrase seals at its deadline.
    bool judge(Side side, int stamp, rhythm::Judgement result) {
        using J = rhythm::Judgement;
        if (!running() || !valid(side) || result == J::Idle || stamp < introMs || stamp >= end())
            return false;
        if (stamp > now)
            advance(stamp);
        const int base = start(current());
        if (stamp < base)
            return false;
        const int i = id(side), level = settings[i].level, t = stamp - base;
        auto &round = history[current()];
        const bool hit = result == J::Perfect || result == J::Good || result == J::Assisted;
        if (t < armAt)
            return now < base + armAt && round.charge[i].record(chargeGroup(level, t), hit);
        if (side != round.target || round.defense == Defense::Block)
            return false;
        if (now < base + previewAt) {
            int index = t == (level == 0 ? 11500 : 12000) ? 0 : t == 12500 ? 1 : t == 13500 ? 2 : -1;
            if (!round.guard.record(index, hit))
                return false;
            if (index == 2)
                round.lastPerfect = result == J::Perfect;
            return true;
        }
        if (now >= round.endsAt)
            return false;
        if (round.power == Power::Shake) {
            // Easy's second onset is 1500 ms after impact. Only the downbeat fits
            // the 1000 ms shake, so a single complete attack is enough there.
            const int index = t == impactAt ? 0 : level != 0 && t == 18500 ? 1 : -1;
            if (!round.shake.record(index, hit))
                return false;
            if (round.shake.hits() == (level == 0 ? 1 : 2))
                round.endsAt = now;
            return true;
        }
        if (round.power == Power::Riff) {
            const int index = t == impactEnd                      ? 0
                              : t == (level == 0 ? 23500 : 22500) ? 1
                              : t == 24000                        ? 2
                              : t == 25500                        ? 3
                                                                  : -1;
            return round.reply.record(index, hit);
        }
        return false;
    }

    // Query the same mapping for the approaching gem, input and late penalty.
    // Retaining the originating round avoids charging full damage after expiry.
    Layout mapping(Side side, int noteMs) const {
        const int i = checked(side);
        const auto rule = rhythm::rules[settings[i].level];
        Layout layout;
        if (noteMs >= introMs && noteMs < end() && failed == Side::None) {
            const int index = (noteMs - introMs) / roundMs;
            const auto &round = history[index];
            layout.inverted = round.power == Power::Invert && round.target == side &&
                              round.defense != Defense::Block && now >= start(index) + previewAt &&
                              noteMs >= start(index) + impactAt && noteMs < round.endsAt;
        }
        for (int lane = 0; lane < rule.lanes; ++lane)
            layout.button[lane] = layout.inverted ? rule.lanes - 1 - lane : lane;
        layout.penalty = layout.inverted ? (rule.penalty + 1) / 2 : rule.penalty;
        return layout;
    }

    View view(Side side) const {
        const int i = checked(side);
        View v;
        v.phase = phase();
        v.paused = paused;
        v.failed = failed;
        v.charges = charges[i];
        v.bonus = bonus[i];
        if (now < introMs || finished())
            return v;

        const int index = current();
        const auto &round = history[index];
        v.round = index + 1;
        v.attacker = turn(index);
        v.defense = round.defense;
        v.cut = round.cut;
        v.guardHits = round.guard.hits();
        v.replyHits = round.reply.hits();
        if (round.defense == Defense::Block || now >= round.endsAt)
            return v;
        v.target = round.target;
        v.power = round.power;
        v.startsAt = start(index) + (round.power == Power::Improv ? impactEnd : impactAt);
        v.endsAt = round.endsAt;
        v.warning = now < v.startsAt;
        v.active = !v.warning;
        // A stray key can settle an attack before the correct finger arrives.
        // Expose only completed decisions for the responding human.
        if (side == Side::Player && side == v.target && v.active &&
            v.power == Power::Riff && v.phase == Phase::Response)
            v.replySettled = std::popcount(round.reply.seen);
        // Once the defence has resolved, show the goal to the human
        // target. The opponent's inputs and unsettled notes stay private.
        if (!v.paused && v.power == Power::Shake && side == Side::Player && v.target == side &&
            (v.phase == Phase::Preview || v.active)) {
            v.shakeRequired = settings[i].level == 0 ? 1 : 2;
            if (v.active) {
                v.shakeHits = round.shake.hits();
                v.shakeMisses = std::popcount(round.shake.seen) - v.shakeHits;
            }
        }
        if (v.active && v.power == Power::Shake && v.target == side) {
            v.staticEdges = settings[i].shakePercent == 0;
            v.edgePixels = 4.f * settings[i].shakePercent / 100.f;
        }
        return v;
    }

  private:
    // One bit per musical attack, independent of finger count or callback order.
    // The longest charging phrase has 24 groups.
    struct Phrase {
        std::uint32_t seen = 0, complete = 0;
        bool record(int index, bool hit) {
            if (index < 0 || index >= 32)
                return false;
            const auto bit = std::uint32_t{1} << index;
            if (seen & bit)
                return false;
            seen |= bit;
            if (hit)
                complete |= bit;
            return true;
        }
        int hits() const { return std::popcount(complete); }
        int reward(int total) const {
            const auto pairs = complete & (complete >> 1);
            const bool four = (pairs & (pairs >> 2)) != 0;
            return int(hits() * 4 >= total * 3) + int(four);
        }
    };

    struct Round {
        std::array<Phrase, 2> charge{};
        Phrase guard, shake, reply;
        Power power = Power::None;
        Side target = Side::None;
        Defense defense = Defense::None;
        CutResult cut = CutResult::None;
        int endsAt = 0;
        bool lastPerfect = false;
    };

    std::array<Options, 2> settings;
    int count;
    int now = 0;
    bool paused = false;
    Side failed = Side::None;
    std::array<int, 2> charges{}, bonus{};
    std::optional<TransferReceipt> transfer;
    std::array<Round, maxRounds> history{};

    static int start(int index) { return introMs + index * roundMs; }
    int current() const { return (now - introMs) / roundMs; }
    static bool valid(Side side) { return side == Side::Player || side == Side::Rival; }
    static int id(Side side) { return static_cast<int>(side); }
    static int checked(Side side) {
        if (!valid(side))
            throw std::invalid_argument("Invalid battle side");
        return id(side);
    }
    static Side other(Side side) { return side == Side::Player ? Side::Rival : Side::Player; }
    static Side turn(int index) { return index % 2 ? Side::Player : Side::Rival; }
    bool finished() const { return failed != Side::None || now == end(); }
    bool running() const { return !paused && !finished(); }

    Phase phase() const {
        if (failed != Side::None)
            return Phase::Failed;
        if (now < introMs)
            return Phase::Intro;
        if (finished())
            return Phase::Finished;
        const int t = now - start(current());
        if (t < armAt)
            return Phase::Charge;
        if (t < guardAt)
            return Phase::Arm;
        if (t < previewAt)
            return Phase::Guard;
        if (t < impactAt)
            return Phase::Preview;
        if (t < impactEnd)
            return Phase::Impact;
        return t < resultAt ? Phase::Response : Phase::Result;
    }

    static int groupCount(int level) {
        constexpr int counts[] = {3, 4, 4, 5, 6};
        return counts[level];
    }
    static int chargeGroup(int level, int t) {
        constexpr int positions[] = {0, 250, 500, 750, 1500, 1750};
        constexpr int minimum[] = {0, 1, 0, 3, 0, 4};
        int index = t / 2000 * groupCount(level);
        for (int i = 0; i < 6; ++i) {
            if (level < minimum[i])
                continue;
            if (t % 2000 == positions[i])
                return index;
            ++index;
        }
        return -1;
    }

    void resolveDefense(Round &round) {
        if (round.guard.hits() < 2)
            return;
        const int i = id(round.target);
        if (round.cut == CutResult::None && round.guard.hits() == 3 && round.lastPerfect &&
            settings[i].reverse && charges[i] > 0) {
            --charges[i];
            round.defense = Defense::Reverse;
            round.target = other(round.target);
        } else {
            round.defense = Defense::Block;
        }
    }
};
} // namespace battle
