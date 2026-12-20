#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using rhythm::Keys;
using rhythm::Session;
using Game = Match<Session>;
constexpr int level = 4;
constexpr Note extra{67500, 1, 0};

// Real attacks and an uninterrupted rest before the extra pick. No injected
// health, artificial failed flag or fake opponent input.
void prepare(Game &game, const Session &human, Side target) {
    for (int i = 0; i < 3; ++i)
        game.enqueue(56500, Command::Next);
    game.enqueue(56500, Command::Arm);
    auto it = human.notes.begin();
    while (it != human.notes.end() && it->t < 62000) {
        const int t = it->t;
        if (t - 20 >= game.duel.time())
            game.step(t - 20, {});
        Keys keys{};
        do {
            keys[human.button(it->l, t)] = true;
            ++it;
        } while (it != human.notes.end() && it->t == t);
        game.step(t, keys);
    }
    game.step(61999, human.held);
    check(human.hp == 100 && !human.mistakes && game.selected == Power::Difficulty, "Prelude");
    game.step(62000, {});
    const auto view = game.duel.view(Player);
    check(view.target == target && (view.defense == Defense::Reverse) == (target == Player) &&
              game.extraNote(target) == extra,
          "Wrong extra pick or target");
    game.step(67000, {});
    check(human.mistakes == 14 && human.hp == 2 && !human.failed && game.result() == Outcome::Playing,
          "The skipped attacks must leave two HP");
}

bool playerCase(const Chart &chart, Arrangement version, bool early, bool stray) {
    Session human;
    human.reset(chart, level, 0, false, true);
    Game game(human, 100, 2019, false, version, false, true, true, true);
    prepare(game, human, Player);
    const int attacks = game.attacks(Player), perfect = game.perfectAttacks(Player);
    const int flash = human.flash[1], attack = human.attack[1];
    Keys keys{};
    keys[1] = true; // L1, the extra pick
    if (early) {
        game.step(67450, keys);
        check(!game.lastExtra(Player) && human.hp == 2, "Early pick settled before its beat");
    }
    keys[0] = stray; // L2 is a stray in the base chart
    game.step(extra.t, keys);
    const auto receipt = game.lastExtra(Player);
    check(receipt && receipt->at == (early ? 67450 : extra.t) && receipt->resolvedAt() == extra.t &&
              receipt->result == (early ? rhythm::Judgement::Good : rhythm::Judgement::Perfect) &&
              !game.lastExtra(Rival),
          "Lost the timing or gave the pick to the other side");
    if (stray) {
        check(game.result() == Outcome::Loss && human.failed && human.mistakes == 15, "No knockout");
        const bool ok = human.hp == 0 && human.combo == 0 && game.attacks(Player) == attacks &&
                        game.perfectAttacks(Player) == perfect && human.flash[1] == flash &&
                        human.attack[1] == attack;
        if (!ok)
            std::cerr << (early ? "Buffered" : "Simultaneous") << " knockout: hp=" << human.hp
                      << " combo=" << human.combo << " attacks=" << game.attacks(Player) - attacks
                      << " perfect=" << game.perfectAttacks(Player) - perfect << '\n';
        return ok;
    }
    check(!human.failed && human.hp == 4 && human.combo == 1 && game.result() == Outcome::Playing &&
              game.attacks(Player) == attacks + 1 && game.perfectAttacks(Player) == perfect + !early &&
              human.flash[1] == extra.t && human.attack[1] == extra.t,
          "Valid pick lost its reward");
    // A later input packet, even with the same stamp, is a distinct action.
    // The stray may end the match but cannot undo or repeat an earlier award.
    keys[0] = true;
    game.step(extra.t, keys);
    check(game.result() == Outcome::Loss && human.failed && !human.hp && !human.combo &&
              game.attacks(Player) == attacks + 1 && game.lastExtra(Player) == receipt,
          "Replayed a previously settled pick");
    return true;
}

void opponentCase(const Chart &chart, Arrangement version) {
    // Unreturned Insano call. Jo's replay inserts a clean pick in a silent gap.
    Session human;
    human.reset(chart, level, 0, false, true);
    Game game(human, 100, 30, false, version, false, true, true, true);
    prepare(game, human, Rival);
    const auto &jo = game.opponent();
    const int hp = jo.hp, combo = jo.combo, attacks = game.attacks(Rival);
    game.step(extra.t + 150, {});
    const auto hit = game.lastExtra(Rival);
    check(hit && !hit->penalty && !game.lastExtra(Player) && game.result() == Outcome::Playing &&
              jo.hp == std::min(100, hp + 2) && jo.combo == combo + 1 && game.attacks(Rival) == attacks + 1 &&
              human.hp == 2 && !human.combo,
          "Extra reward paid to the wrong musician");
}
} // namespace

int main(int argc, char **argv) {
    try {
        const auto version =
            argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        Song song;
        song.dir = fs::current_path();
        const auto score = song.load(level, true);
        checkRehearsalChart(score, level, version);
        const auto chart = roundChart(score, version);
        int failures = 0;
        for (bool early : {true, false})
            for (bool stray : {true, false})
                failures += !playerCase(chart, version, early, stray);
        opponentCase(chart, version);
        check(!failures, "A knocked-out target received a bonus");
        cout << "Extra pick OK: 2 knockouts, 2 valid picks, 2 later strays, Jo's replay\n";
    } catch (const exception &error) {
        cerr << error.what() << '\n';
        return 1;
    }
}
