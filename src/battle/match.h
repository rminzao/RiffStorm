#pragma once
#include "groups.h"
#include "opponent.h"
#include <deque>

namespace battle {
enum class Command { Previous, Next, Arm };
enum class Outcome { Playing, Win, Loss, Tie };

// A rehearsal uses the two complete rounds in the 82-second version of Betim.
// All inputs and scheduled actions share calibrated song milliseconds.
template <class Player> class Match {
  public:
    Duel duel;
    Power selected = Power::Shake;

    explicit Match(Player &game, int shakePercent = 100, std::uint32_t seed = 2006, bool reverse = true)
        : duel({game.level, shakePercent, reverse}, {game.level, shakePercent, true}, 2), player(game),
          rival(game.notes, game.level, seed), groups(duel, game.notes, rival.music().notes) {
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
    static constexpr std::array cuts{24000, 30000, 42000, 56000, 62000, 74000, 80000};

    bool stopped() const { return status != Outcome::Playing || duel.view(Side::Player).paused; }

    void advanceTo(int t, const rhythm::Keys &keys) {
        while (next < int(cuts.size()) && cuts[next] < t && !stopped())
            judge(cuts[next], player.held);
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
        if (next >= int(cuts.size()) || cuts[next] != t)
            return;
        ++next;
        if (t == 24000)
            duel.attack(Side::Rival, Power::Invert);
        if (t == 30000 || t == 62000) {
            for (auto side : {Side::Player, Side::Rival}) {
                const auto layout = duel.mapping(side, t + 4000);
                if (layout.inverted) {
                    rhythm::Session &target =
                        side == Side::Player ? static_cast<rhythm::Session &>(player) : rival.judge();
                    target.mirror(t + 4000, t + 8000, layout.penalty);
                }
            }
        }
        if (t == 42000 || t == 74000) {
            for (auto side : {Side::Player, Side::Rival}) {
                const int current = duel.view(side).bonus;
                int &hp = side == Side::Player ? player.hp : rival.judge().hp;
                hp = std::min(100, hp + current - bonus[int(side)]);
                bonus[int(side)] = current;
            }
        }
        if (t == duel.end()) {
            const std::array a{player.hp, complete[0], perfect[0]};
            const std::array b{rival.music().hp, complete[1], perfect[1]};
            status = a == b ? Outcome::Tie : a > b ? Outcome::Win : Outcome::Loss;
        }
    }
};
} // namespace battle
