#pragma once
#include "groups.h"
#include "opponent.h"
#include <deque>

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
                   Arrangement version = Arrangement::Rehearsal)
        : duel({game.level, shakePercent, reverse}, {game.level, shakePercent, true}, Duel::rounds(version)),
          player(game),
          rival(game.notes, game.level, seed), groups(duel, game.notes, rival.music().notes) {
        if (version == Arrangement::Stage && !game.notes.empty() && game.notes.back().t >= duel.end())
            throw std::invalid_argument("Use roundChart before starting the four-round match");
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

    void pause() {
        commands.clear();
        duel.pause();
    }
    void resume() { duel.resume(); }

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
            advanceTo(action.at, player.held);
            if (stopped())
                return;
            if (action.command == Command::Arm) {
                duel.attack(Side::Player, selected);
            } else {
                constexpr Power powers[]{Power::Invert, Power::Shake, Power::Riff};
                const int direction = action.command == Command::Previous ? -1 : 1;
                selected = powers[(int(selected) - 1 + direction + 3) % 3];
            }
        }
        advanceTo(t, keys);
    }

  private:
    struct Timed {
        int at;
        Command command;
    };
    Player &player;
    Opponent rival;
    Groups groups;
    std::deque<Timed> commands;
    Outcome status = Outcome::Playing;
    int next = 0;
    std::array<int, 2> complete{}, perfect{}, bonus{};
    static constexpr std::array offsets{Duel::armAt, Duel::previewAt, Duel::replyEnd};

    int nextCut() const {
        const int round = next / int(offsets.size());
        const int cut = Duel::introMs + round * Duel::roundMs + offsets[next % offsets.size()];
        return std::min(cut, duel.end());
    }

    bool stopped() const { return status != Outcome::Playing || duel.view(Side::Player).paused; }

    void advanceTo(int t, const rhythm::Keys &keys) {
        while (nextCut() < t && !stopped())
            judge(nextCut(), player.held);
        if (!stopped())
            judge(t, keys);
    }

    void judge(int t, const rhythm::Keys &keys) {
        player.step(t, keys);
        rival.advance(t);
        groups.consume(Side::Player, player.events);
        groups.consume(Side::Rival, rival.judge().events);
        groups.advance(t);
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
        if (at == Duel::armAt && round % 2 == 0)
            duel.attack(Side::Rival, round == 0 ? Power::Invert : Power::Riff);
        if (at == Duel::previewAt) {
            const int base = t - at;
            for (auto side : {Side::Player, Side::Rival}) {
                const auto layout = duel.mapping(side, base + Duel::impactAt);
                if (layout.inverted) {
                    rhythm::Session &target =
                        side == Side::Player ? static_cast<rhythm::Session &>(player) : rival.judge();
                    target.mirror(base + Duel::impactAt, base + Duel::impactEnd, layout.penalty);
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
