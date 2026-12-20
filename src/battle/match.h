#pragma once
#include "cut_attempt.h"
#include "groups.h"
#include "guard_preview.h"
#include "improv_choice.h"
#include "riff_preview.h"
#include "riff_response.h"
#include "steal_preview.h"
#include "string_effect.h"
#include "variation_input.h"
#include "variation_replay.h"
#include <deque>
#include <optional>
#include <span>

namespace battle {
enum class Command { Previous, Next, Arm };
enum class Outcome { Playing, Win, Loss, Tie };

// Keep the coda out of both Sessions, even on early taps and in Jô's replay.
// The host validates the full arrangement before resetting the player.
inline rhythm::Chart roundChart(const rhythm::Chart &score, Arrangement version) {
    const int end = Duel::duration(version);
    auto out = std::find_if(score.begin(), score.end(), [end](auto &note) { return note.t >= end; });
    return {score.begin(), out};
}

// All inputs and scheduled actions share calibrated song milliseconds.
template <class Player> class Match {
  public:
    Duel duel;
    Power selected = Power::Shake;

    explicit Match(Player &game, int shakePercent = 100, std::uint32_t seed = 2006, bool reverse = true,
                   Arrangement version = Arrangement::Rehearsal, bool enableString = false,
                   bool enableSteal = false, bool enableCut = false, bool enableImprov = false)
        : duel({game.level, shakePercent, reverse}, {game.level, shakePercent, true}, Duel::rounds(version)),
          player(game), rival(game.notes, game.level, seed), groups(duel, game.notes, rival.music().notes),
          strings(game.notes, game.level, version), stringEnabled(enableString), stealEnabled(enableSteal),
          cutEnabled(enableCut), arrangement(version), guards(game.notes, game.level, version),
          riffs(game.notes, game.level, version) {
        if (version == Arrangement::Stage && !game.notes.empty() && game.notes.back().t >= duel.end())
            throw std::invalid_argument("Use roundChart before starting the four-round match");
        // Only the human attacks in the even-numbered rounds. Validate both
        // possible recipients before offering a power or spending a charge.
        for (int r = 1; r < Duel::rounds(version); r += 2) {
            if (enableImprov) {
                const auto melody = planImprov(game.notes, game.level, r, version, game.assist);
                const auto counter =
                    planCut(rival.music().notes, game.level, r, version, rival.music().assist);
                if (melody && counter)
                    recoveries[r / 2] = RecoveryCall{*melody, *counter};
            }
            auto plan = planVariation(game.notes, game.level, r, version);
            if (!plan)
                continue;
            auto replay = planVariationReplay(*plan, rival, seed);
            if (!replay || replay->state == VariationPlay::Blocked)
                continue;
            auto &call = calls[r / 2].emplace(*plan);
            if (replay->state == VariationPlay::Played) {
                const auto edge = std::lower_bound(replay->tape.begin(), replay->tape.end(), replay->press,
                                                   [](const auto &e, int t) { return e.ms < t; });
                call.edges.assign(edge, edge + 2);
            }
        }
        physical = game.held;
        player.observe(true);
        rival.judge().observe(true);
        player.safeIntro = rival.judge().safeIntro = Duel::introMs;
    }
    Match(const Match &) = delete;
    Match &operator=(const Match &) = delete;

    const rhythm::Session &opponent() const { return rival.music(); }
    int attacks(Side side) const { return complete.at(int(side)); }
    int perfectAttacks(Side side) const { return perfect.at(int(side)); }
    Outcome result() const { return status; }

    // The selector previews the next player call, including the count-in.
    bool extraAvailable() const {
        if (status != Outcome::Playing || duel.time() >= duel.end())
            return false;
        return calls[playerRound() / 2].has_value();
    }

    bool stringAvailable() const {
        return stringEnabled && status == Outcome::Playing && duel.time() < duel.end() &&
               strings.available(playerRound());
    }
    const StringEffect &stringEffect() const { return strings; }

    bool stealAvailable() const {
        return stealEnabled && status == Outcome::Playing && duel.time() < duel.end();
    }
    StealPreview stealPreview() const {
        if (!stealAvailable())
            return {};
        return previewSteal(duel, Side::Player, duel.canReverse(Side::Rival));
    }
    std::optional<TransferReceipt> lastSteal() const { return duel.lastSteal(); }

    // Read the current round only. A valid phrase with zero charges is
    // still visible, but it cannot accept the arm command.
    const CutAttempt *cutAttempt() const {
        if (status != Outcome::Playing || !cut)
            return nullptr;
        // Jô's private decision becomes public only when the two picks resolve.
        if (cut->plan().defender == Side::Rival && cut->resolvedAt() < 0)
            return nullptr;
        return &*cut;
    }
    bool guardLost() const {
        return status == Outcome::Playing && guardImpossible(duel, guards, player.assist, player.state);
    }
    std::optional<RiffPreview> riffCall() const {
        return status == Outcome::Playing ? riffPreview(duel, riffs) : std::nullopt;
    }
    std::optional<RiffResponse> riffResponse() const {
        return status == Outcome::Playing ? battle::riffResponse(duel, player) : std::nullopt;
    }
    std::optional<GuardPreview> guardMarks() const {
        if (status != Outcome::Playing)
            return std::nullopt;
        return guardPreview(duel, guards, cutAttempt(), player.assist, player.state);
    }
    bool cutAvailable() const { return cut && cut->plan().defender == Side::Player && cut->available(duel); }
    // An early finger has already been received. Only Groups can settle
    // the pick at its nominal time, including a possible stray button.
    bool cutPending() const {
        if (status != Outcome::Playing || !cut || cut->paused() || cut->state() != CutState::Reserved ||
            cut->plan().defender != Side::Player || player.failed || player.notes.size() != player.state.size())
            return false;
        const auto v = duel.view(Side::Player);
        if (v.paused || !v.warning || v.target != Side::Player)
            return false;
        const int now = duel.time();
        for (const auto &pick : cut->plan().notes) {
            if (now < pick.t - player.window() || now >= pick.t)
                continue;
            const auto it = std::lower_bound(player.notes.begin(), player.notes.end(), pick);
            return it != player.notes.end() && *it == pick &&
                   player.state[static_cast<std::size_t>(it - player.notes.begin())] == 1;
        }
        return false;
    }

    bool improvAvailable() const {
        return status == Outcome::Playing && duel.time() < duel.end() &&
               recoveries[playerRound() / 2].has_value();
    }
    const ImprovAttempt *improvAttempt() const {
        return status == Outcome::Playing && improv ? &*improv : nullptr;
    }
    std::optional<ImprovRecovery> lastImprov() const { return recovery; }

    std::optional<rhythm::Note> extraNote(Side side) const {
        if (status == Outcome::Playing)
            for (const auto &call : calls)
                if (call && call->target == side && call->input && !call->input->result())
                    return call->plan.extra();
        return std::nullopt;
    }

    std::optional<VariationHit> lastExtra(Side side) const {
        std::optional<VariationHit> last;
        for (const auto &call : calls)
            if (call && call->target == side && call->input)
                if (auto hit = call->input->result())
                    last = hit;
        return last;
    }

    void pause() {
        commands.clear();
        duel.pause();
        strings.pause();
        if (cut)
            cut->pause();
        if (improv)
            improv->pause();
    }
    void resume() {
        duel.resume();
        strings.resume();
        if (cut)
            cut->resume();
        if (improv)
            improv->resume();
    }

    // A fresh device snapshot is the baseline, not a press. In particular
    // an Arm in the first batch may advance an internal boundary before
    // LaneEvents delivers the next actual transition.
    void resume(const rhythm::Keys &held) {
        if (!duel.view(Side::Player).paused)
            return;
        physical = held;
        player.held = held;
        resume();
    }

    void enqueue(int stamp, Command command) {
        if (stamp < 0 || stamp >= duel.end() || stopped())
            return;
        auto it = std::upper_bound(commands.begin(), commands.end(), stamp,
                                   [](int t, const Timed &e) { return t < e.at; });
        commands.insert(it, {stamp, command});
    }

    // LaneEvents passes every transition, followed by the current snapshot.
    // Split long frames before phase boundaries so that a late defense still
    // precedes the preview and a confirmed effect precedes its first note.
    void step(int ms, const rhythm::Keys &keys) {
        if (stopped() || ms < duel.time())
            return;
        const int t = std::min(ms, duel.end());
        while (!commands.empty() && commands.front().at <= t) {
            const Timed action = commands.front();
            commands.pop_front();
            if (action.at < duel.time())
                continue;
            advanceTo(action.at, physical);
            if (stopped())
                return;
            if (action.command == Command::Arm) {
                // Only an incoming call offers a cut. On the player's
                // own turn the same command always arms the selected power.
                if (cut && cut->plan().defender == Side::Player) {
                    cut->reserve(duel);
                } else if (selectable(selected) && duel.attack(Side::Player, selected)) {
                    stringArmed = selected == Power::String;
                    if (selected == Power::Improv)
                        beginImprov(*recoveries[playerRound() / 2]);
                }
            } else {
                // UI order is independent of the stable Power values.
                constexpr std::array powers{Power::Invert,     Power::Shake,  Power::Riff,  Power::Steal,
                                            Power::Difficulty, Power::Improv, Power::String};
                const int direction = action.command == Command::Previous ? -1 : 1;
                const int count = int(powers.size());
                int index = int(std::find(powers.begin(), powers.end(), selected) - powers.begin());
                do {
                    index = (index + direction + count) % count;
                    selected = powers[index];
                } while (!selectable(selected));
            }
        }
        advanceTo(t, keys);
    }

  private:
    struct Timed {
        int at;
        Command command;
    };
    struct Call {
        explicit Call(Variation shape) : plan(shape) {}
        Variation plan;
        std::vector<Opponent::Transition> edges;
        Side target = Side::None;
        std::optional<VariationInput> input;
    };
    struct RecoveryCall {
        ImprovWindow melody;
        CutWindow counter;
    };
    Player &player;
    Opponent rival;
    Groups groups;
    StringEffect strings;
    const bool stringEnabled, stealEnabled, cutEnabled;
    const Arrangement arrangement;
    const GuardPlans guards;
    const RiffPlans riffs;
    std::optional<CutAttempt> cut;
    std::array<std::optional<RecoveryCall>, Duel::maxRounds / 2> recoveries;
    std::optional<ImprovAttempt> improv;
    std::optional<ImprovRecovery> recovery;
    bool stringArmed = false;
    std::array<std::optional<Call>, Duel::maxRounds / 2> calls;
    rhythm::Keys physical{};
    std::deque<Timed> commands;
    Outcome status = Outcome::Playing;
    int next = 0;
    std::array<int, 2> complete{}, perfect{}, bonus{};
    static constexpr std::array offsets{Duel::armAt, Duel::previewAt, Duel::replyEnd};

    void beginImprov(const RecoveryCall &call) {
        recovery.reset();
        improv.emplace(call.melody);
        const auto rivalCharges = duel.view(Side::Rival).charges;
        const auto choice = chooseImprovCut(call.melody, call.counter, duel.time(), rivalCharges, player.hp,
                                            rival.music().hp);
        if (choice == ImprovChoice::Reserve) {
            cut.emplace(call.counter);
            if (!cut->reserve(duel))
                throw std::logic_error("Unavailable counter to confirmed recovery");
        }
    }

    int playerRound() const {
        const int round = std::max(0, duel.time() - Duel::introMs) / Duel::roundMs;
        return round % 2 ? round : round + 1;
    }

    bool selectable(Power power) const {
        if (power == Power::Difficulty)
            return extraAvailable();
        if (power == Power::String)
            return stringAvailable();
        if (power == Power::Steal)
            return stealAvailable();
        if (power == Power::Improv)
            return improvAvailable();
        return true;
    }

    int nextCut() const {
        const int round = next / int(offsets.size());
        const int boundary = Duel::introMs + round * Duel::roundMs + offsets[next % offsets.size()];
        return std::min(boundary, duel.end());
    }

    bool stopped() const { return status != Outcome::Playing || duel.view(Side::Player).paused; }

    rhythm::Session &session(Side side) {
        return side == Side::Player ? static_cast<rhythm::Session &>(player) : rival.judge();
    }

    // Settle a held early hit at its nominal time, a late press when it
    // lands and a missing note at expiry, even across a very long frame.
    int nextStep() {
        int until = nextCut();
        auto split = [&](int t) {
            if (t > duel.time())
                until = std::min(until, t);
        };
        if (cut) {
            const auto &plan = cut->plan();
            if (cut->state() == CutState::Ready)
                split(plan.reserveUntil);
            if (cut->state() == CutState::Reserved) {
                const int window = plan.notes.front().t - plan.reserveUntil;
                for (const auto &pick : plan.notes) {
                    split(pick.t);
                    split(pick.t + window + 1);
                }
            }
        }
        for (auto &call : calls) {
            if (!call || !call->input || call->input->result())
                continue;
            const int stamp = call->plan.extra().t;
            const int extraExpiry = stamp + session(call->target).window() + 1;
            split(stamp);
            split(extraExpiry);
            if (call->target == Side::Rival && !call->edges.empty())
                split(call->edges.front().ms);
        }
        return until;
    }

    void advanceTo(int t, const rhythm::Keys &keys) {
        while (!stopped()) {
            const int boundary = nextStep();
            if (boundary >= t) {
                // Close recovery before the next bar's first new press at
                // that very millisecond, without moving either input.
                if (improv && improv->state() == ImprovState::Active && t == improv->plan().endMs &&
                    physical != keys) {
                    judge(t, physical);
                    if (stopped())
                        return;
                }
                judge(t, keys);
                return;
            }
            judge(boundary, physical);
        }
    }

    rhythm::Keys route(Side side, int t, rhythm::Keys keys) {
        // A pick held into the response must stay masked until its real
        // release, even if another call is armed several bars later.
        for (auto &call : calls)
            if (call && call->target == side && call->input) {
                call->input->step(t, keys);
                keys = call->input->baseKeys();
            }
        return keys;
    }

    void settleExtra() {
        for (auto &call : calls) {
            if (!call || !call->input)
                continue;
            if (auto hit = call->input->take()) {
                auto &music = session(hit->target);
                if (hit->penalty) {
                    ++music.mistakes;
                    music.combo = 0;
                    music.hp = std::max(0, music.hp - hit->penalty);
                    if (!music.practice && !music.hp)
                        music.failed = true;
                } else if (!music.failed) {
                    // The duel shares a streak and the lane effects with
                    // the track. No chart hit, points or power are minted.
                    const int lane = call->plan.extra().l;
                    music.attack[lane] = music.flash[lane] = hit->resolvedAt();
                    ++music.combo;
                    music.best = std::max(music.best, music.combo);
                    music.hp = std::min(100, music.hp + 2);
                    ++complete[int(hit->target)];
                    perfect[int(hit->target)] += hit->result == rhythm::Judgement::Perfect;
                }
            }
        }
    }

    void judge(int t, const rhythm::Keys &keys) {
        physical = keys;
        player.step(t, route(Side::Player, t, physical));
        std::span<const Opponent::Transition> extra;
        for (const auto &call : calls)
            if (call && call->target == Side::Rival)
                extra = call->edges;
        rival.advance(t, extra, [this](int at, const rhythm::Keys &snapshot) {
            return route(Side::Rival, at, snapshot);
        });
        settleExtra();
        groups.consume(Side::Player, player.events);
        groups.consume(Side::Rival, rival.judge().events);
        const int previous = duel.time();
        groups.advance(t);
        if (cut) {
            if (auto receipt = cut->advance(t, groups.resolved())) {
                const auto result = receipt->interrupted() ? CutResult::Interrupted : CutResult::Failed;
                if (!duel.settleCut(receipt->defender, receipt->at, result) ||
                    (improv && !improv->cut(*receipt)))
                    throw std::logic_error("Cut receipt outside its defence window");
            }
            if (t >= cut->plan().armAt - Duel::armAt + Duel::roundMs)
                cut.reset();
        }
        if (improv) {
            if (player.failed || rival.music().failed)
                improv->cancel();
            else if (auto earned = improv->advance(t, player.hp, groups.resolved())) {
                // The base judge already awarded each finger. Apply only
                // the actual room left below 100, outside the Riff ledger.
                recovery = *earned;
                player.hp += earned->gain;
            }
            if (t >= improv->plan().armAt - Duel::armAt + Duel::roundMs)
                improv.reset();
        }
        if (stringEnabled) {
            strings.advance(t, groups.resolved());
            const auto effect = duel.view(Side::Player);
            if (effect.power == Power::String && effect.active) {
                const auto cue = strings.view(effect.target);
                if (cue.state == StringState::Repaired)
                    duel.restoreString(effect.target, cue.restoredAt);
            }
        }
        constexpr int secondPair = Duel::introMs + 2 * Duel::roundMs;
        if (previous < secondPair && t >= secondPair && t < duel.end() && !selectable(selected))
            selected = Power::Shake;
        for (const auto &event : groups.resolved()) {
            if (event.stamp < Duel::introMs)
                continue;
            using enum rhythm::Judgement;
            const int i = int(event.side);
            if (event.result == Perfect || event.result == Good || event.result == Assisted)
                ++complete[i];
            if (event.result == Perfect)
                ++perfect[i];
        }
        if (player.failed || rival.music().failed) {
            status = player.failed == rival.music().failed ? Outcome::Tie
                     : player.failed                       ? Outcome::Loss
                                                           : Outcome::Win;
            duel.fail(player.failed ? Side::Player : Side::Rival);
            return;
        }
        if (nextCut() != t)
            return;
        ++next;
        const int round = (t - Duel::introMs) / Duel::roundMs;
        const int at = (t - Duel::introMs) % Duel::roundMs;
        if (at == Duel::armAt && round % 2 == 0) {
            const bool armed = duel.attack(Side::Rival, round == 0 ? Power::Invert : Power::Riff);
            if (armed && cutEnabled)
                if (auto plan = planCut(player.notes, player.level, round, arrangement, player.assist))
                    cut.emplace(*plan);
        }
        if (at == Duel::previewAt) {
            const int base = t - at;
            const auto preview = duel.view(Side::Player);
            if (stringArmed) {
                // The guard has just closed. A block passes None and seals
                // this call, while a reversal passes the final recipient.
                strings.preview(preview.target);
                stringArmed = false;
            }
            auto &call = calls[round / 2];
            if (preview.power == Power::Difficulty && preview.target != Side::None && call) {
                call->target = preview.target;
                call->input.emplace(call->plan, call->target, session(call->target));
            }
            for (auto side : {Side::Player, Side::Rival}) {
                const auto layout = duel.mapping(side, base + Duel::impactAt);
                if (layout.inverted) {
                    session(side).mirror(base + Duel::impactAt, base + Duel::impactEnd, layout.penalty);
                }
            }
        }
        if (at == Duel::replyEnd) {
            for (auto side : {Side::Player, Side::Rival}) {
                const int current = duel.view(side).bonus;
                int &hp = side == Side::Player ? player.hp : rival.judge().hp;
                hp = std::min(100, hp + current - bonus[int(side)]);
                bonus[int(side)] = current;
            }
        }
        if (t == duel.end()) {
            // Stage ties start a fresh four-bar phrase. Only the rehearsal
            // decides a tied performance from the main-round attacks.
            if (t == Duel::duration(Arrangement::Stage) && player.hp == rival.music().hp) {
                status = Outcome::Tie;
                return;
            }
            const std::array a{player.hp, complete[0], perfect[0]};
            const std::array b{rival.music().hp, complete[1], perfect[1]};
            status = a == b ? Outcome::Tie : a > b ? Outcome::Win : Outcome::Loss;
        }
    }
};
} // namespace battle
