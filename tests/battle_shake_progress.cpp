#include "../src/battle/duel.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using J = rhythm::Judgement;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void inspect(const Duel &duel, int required = 0, int hits = 0, int misses = 0) {
    const auto time = duel.time();
    const auto v = duel.view(Player), jo = duel.view(Rival);
    check(v.shakeRequired == required && v.shakeHits == hits && v.shakeMisses == misses,
          "Wrong shake progress");
    check(!jo.shakeRequired && !jo.shakeHits && !jo.shakeMisses, "Leaked a rival judgement");
    check(duel.view(Player) == v && duel.view(Rival) == jo && duel.time() == time, "Read changed the duel");
}

// Synthetic second round. The player arms the power, Jo may return it.
Duel arm(int level, Power power = Power::Shake) {
    Duel d({level, 0}, {level, 100, true}, 2);
    const std::array charge = level ? std::array{48000, 48250, 48500, level >= 3 ? 48750 : 49500}
                                    : std::array{48000, 48500, 49500, 50000};
    for (int t : charge)
        for (auto side : {Player, Rival})
            check(d.judge(side, t, J::Good), "Missing charge");
    check(d.advance(56500) && d.attack(Player, power), "Missing second-round power");
    inspect(d);
    return d;
}

Duel returned(int level, Power power = Power::Shake) {
    auto d = arm(level, power);
    for (int t : {level == 0 ? 59500 : 60000, 60500, 61500})
        check(d.judge(Rival, t, J::Perfect), "Guard");
    d.advance(61999);
    inspect(d);
    d.advance(62000);
    check(d.view(Player).defense == Defense::Reverse && d.view(Player).target == Player, "Reversal");
    return d;
}

void progress(int level, bool assist, int played) {
    const int count = level ? 2 : 1;
    auto d = returned(level);
    inspect(d, count);
    d.pause();
    inspect(d);
    d.resume();
    d.advance(66000);
    check(d.view(Player).staticEdges, "Lost accessibility setting");
    inspect(d, count);

    int hits = 0, misses = 0;
    for (int i = 0; i < count; ++i) {
        const int stamp = 66000 + 500 * i;
        const int deadline = stamp + rhythm::hitWindow(level, assist);
        d.advance(deadline);
        inspect(d, count, hits, misses);
        const bool hit = (played & (1 << i)) != 0;
        if (!hit)
            d.advance(deadline + 1);
        const J grade = hit ? (assist ? J::Assisted : J::Good) : J::Passed;
        check(d.judge(Player, stamp, grade), "Settlement rejected");
        check(!d.judge(Player, stamp, J::Perfect), "Replayed one attack");
        hits += hit;
        misses += !hit;
        if (hits == count) {
            check(!d.view(Player).active, "Shake survived all required attacks");
            inspect(d);
            return;
        }
        inspect(d, count, hits, misses);
        d.pause();
        inspect(d);
        d.resume();
        inspect(d, count, hits, misses);
    }
    d.advance(66999);
    inspect(d, count, hits, misses);
    check(d.view(Player).active && misses > 0, "Miss ended the effect");
    d.advance(67000);
    inspect(d);
}

void privacy() {
    auto jo = arm(4);
    check(jo.judge(Rival, 66000, J::Wrong) && jo.view(Player).target == Rival, "Wrong target");
    inspect(jo);
    auto block = arm(4);
    for (int stamp : {60000, 60500})
        check(block.judge(Rival, stamp, J::Good), "Missed guard");
    block.advance(66000);
    check(block.view(Player).defense == Defense::Block, "Shield lost");
    inspect(block);
    auto riff = returned(4, Power::Riff);
    riff.advance(66000);
    inspect(riff);
    auto wrong = returned(4);
    check(wrong.judge(Player, 66000, J::Wrong) && !wrong.judge(Player, 66000, J::Passed),
          "Wrong pick counted twice");
    inspect(wrong, 2, 0, 1);
    check(wrong.fail(Player), "Knockout");
    inspect(wrong);
}
} // namespace

int main() {
    try {
        int cases = 0;
        for (int level = 0; level < rhythm::levels; ++level)
            for (bool assist : {false, true})
                for (int mask = 0; mask < (level ? 4 : 2); ++mask) {
                    progress(level, assist, mask);
                    ++cases;
                }
        privacy();
        std::cout << "Shake OK: " << cases << " returns, privacy, block, pause, duplicates and expiry\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}