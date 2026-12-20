#include "../src/battle/duel.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using J = rhythm::Judgement;
constexpr auto player = Side::Player, rival = Side::Rival;

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void charge(Duel &duel, int level = 1, int base = 16000) {
    for (int bar = 0; bar < 4; ++bar) {
        for (auto offset : {0, 250, 500, 750, 1500, 1750}) {
            if ((offset == 250 && level == 0) || (offset == 750 && level < 3) ||
                (offset == 1750 && level < 4))
                continue;
            const int t = base + bar * 2000 + offset;
            for (auto side : {player, rival})
                require(duel.judge(side, t, J::Perfect), "Charge note rejected");
        }
    }
    require(duel.advance(base + 8000), "Could not seal phrase");
}

Duel armed(Power power, Options options = {}) {
    Duel duel(options, options);
    charge(duel, options.level);
    require(duel.attack(rival, power), "Could not arm power");
    return duel;
}

void timingAndCharge() {
    Duel d;
    require(d.view(player).phase == Phase::Intro && !d.advance(-1), "Intro");
    require(!d.attack(rival, Power::Invert) && !d.judge(player, 15999, J::Good), "Intro input");
    d.advance(16000);
    require(d.view(rival).phase == Phase::Charge && d.view(rival).attacker == rival, "First turn");
    for (int bar = 0; bar < 4; ++bar) {
        for (int offset : {0, 250, 500, 1500}) {
            int t = 16000 + 2000 * bar + offset;
            // Exactly 75%, no four-hit streak. Rival has one streak but only 25%.
            auto grade = offset == 1500 ? J::Wrong : J::Assisted;
            require(d.judge(player, t, grade), "Assisted charge");
            require(!d.judge(player, t, J::Perfect), "Duplicate finger");
            if (!bar)
                require(d.judge(rival, t, J::Good), "Streak");
        }
    }
    d.advance(23999);
    require(!d.view(player).charges && !d.attack(rival, Power::Invert), "Early charge");
    d.advance(24000);
    d.advance(24000);
    require(d.view(player).charges == 1 && d.view(rival).charges == 1, "Phrase paid incorrectly");
    require(!d.attack(player, Power::Invert) && !d.attack(rival, Power::None), "Invalid cast");
    require(d.attack(rival, Power::Shake) && !d.attack(rival, Power::Riff), "Cast stacking");
    require(d.view(rival).charges == 0 && d.view(player).charges == 1, "Wrong payer");
    d.advance(26000);
    require(d.view(player).phase == Phase::Guard && !d.attack(rival, Power::Shake), "Arm window");
    charge(d, 1, 48000);
    require(d.view(player).charges == 2 && d.view(rival).charges == 2, "Storage overflow");
    require(d.attack(player, Power::Invert) && !d.attack(player, Power::Riff), "Repeated cast");
    d.advance(88000);
    require(d.view(player).charges == 1 && d.view(rival).charges == 2, "Stored charges lost");
    require(d.view(player).attacker == rival && d.view(player).round == 3, "Alternation");

    Duel empty;
    empty.advance(24000);
    require(!empty.attack(rival, Power::Riff), "Attack without charge");
    Duel gaps;
    for (int t : {16000, 16250, 16500, 18000, 18250, 18500, 20000, 20250, 20500, 22000, 22250})
        gaps.judge(player, t, J::Perfect);
    gaps.advance(24000);
    require(!gaps.view(player).charges, "Missing attacks credited");
}

void inversion() {
    for (int level = 0; level < rhythm::levels; ++level) {
        auto d = armed(Power::Invert, {level});
        auto v = d.view(player);
        require(v.power == Power::Invert && v.warning && !v.active && v.target == player &&
                    v.startsAt == 34000 && v.endsAt == 38000,
                "Attack notice");
        require(!d.mapping(player, 34000).inverted, "Unsettled attack projected too early");
        d.advance(30000);
        require(d.view(player).phase == Phase::Preview && d.mapping(player, 34000).inverted,
                "Missing four-second preview");
        require(!d.mapping(player, 33999).inverted && !d.mapping(rival, 34000).inverted, "Outside invert");
        d.advance(34000);
        auto layout = d.mapping(player, 34000);
        const auto rule = rhythm::rules[level];
        require(layout.penalty == (rule.penalty + 1) / 2 && d.view(player).active, "Reduced penalty");
        for (int lane = 0; lane < rhythm::laneCount; ++lane)
            require(layout.button[lane] == (lane < rule.lanes ? rule.lanes - 1 - lane : -1),
                    "Inactive lane or wrong mirror");
        d.advance(38000);
        require(!d.view(player).active && d.view(player).power == Power::None, "Expired inversion");
        require(!d.mapping(player, 38000).inverted && d.mapping(player, 38000).penalty == rule.penalty,
                "Commands not restored");
        d.advance(88000);
        require(d.mapping(player, 37999) == layout, "Late chord charged full damage");
    }
}

void defense() {
    for (int level = 0; level < rhythm::levels; ++level) {
        auto d = armed(Power::Invert, {level, 100, true});
        const int first = level ? 28000 : 27500;
        require(!d.judge(player, 26500, J::Good), "Cut note counted as guard");
        require(d.judge(player, first, J::Assisted) && d.judge(player, 28500, J::Good),
                "Guard notes rejected");
        auto block = d;
        block.judge(player, 29500, J::Good);
        block.advance(30000);
        require(block.view(player).defense == Defense::Block && block.view(player).charges == 2 &&
                    !block.mapping(player, 34000).inverted,
                "Non-perfect last guard reversed");
        d.judge(player, 29500, J::Perfect);
        d.advance(29999);
        require(d.view(player).warning && d.view(player).charges == 2, "Premature return");
        d.advance(30000);
        d.advance(30000);
        require(d.view(player).defense == Defense::Reverse && d.view(player).charges == 1 &&
                    d.view(rival).target == rival && d.mapping(rival, 34000).inverted &&
                    !d.mapping(player, 34000).inverted,
                "Return target or charge incorrect");
        require(!d.attack(rival, Power::Invert) && !d.judge(rival, 30500, J::Perfect), "Double return");
    }

    auto assisted = armed(Power::Riff);
    assisted.judge(player, 28000, J::Good);
    assisted.judge(player, 29500, J::Assisted);
    assisted.advance(34000);
    require(assisted.view(player).defense == Defense::Block && !assisted.view(player).active,
            "Two-hit shield");
    auto lost = armed(Power::Riff);
    lost.judge(player, 28000, J::Passed);
    lost.judge(player, 28500, J::Perfect);
    lost.judge(player, 29500, J::Dropped);
    lost.advance(34000);
    require(lost.view(player).active, "Failed defense blocked attack");
    Duel empty({1, 100, true});
    for (int t : {16000, 16250, 16500, 17500})
        empty.judge(rival, t, J::Good);
    empty.advance(24000);
    empty.attack(rival, Power::Invert);
    for (int t : {28000, 28500, 29500})
        empty.judge(player, t, J::Perfect);
    empty.advance(30000);
    require(empty.view(player).defense == Defense::Block && !empty.view(player).charges,
            "Reversed without charge");
}

void easyShake() {
    auto easy = armed(Power::Shake, {0});
    easy.advance(34060);
    require(easy.view(player).active && easy.view(player).endsAt == 35000, "Wrong easy shake window");
    auto miss = easy;
    require(easy.judge(player, 34000, J::Good) && !easy.view(player).active,
            "Easy recovery waited for the 35500 note");
    require(!easy.judge(player, 35500, J::Good), "Second easy onset rearmed the shake");
    require(miss.judge(player, 34000, J::Passed) && miss.view(player).active, "Miss ended easy shake");
    require(!miss.judge(player, 34500, J::Good), "Nonexistent easy onset accepted");
    miss.advance(34999);
    require(miss.view(player).active, "Easy shake ended before one second");
    miss.advance(35000);
    require(!miss.view(player).active && !miss.judge(player, 35500, J::Perfect),
            "Easy miss extended the penalty");
    for (int level = 1; level < rhythm::levels; ++level) {
        auto regular = armed(Power::Shake, {level});
        require(regular.judge(player, 34000, J::Perfect) && regular.view(player).active,
                "Single-hit recovery leaked to a higher level");
        require(regular.judge(player, 34500, J::Good) && !regular.view(player).active,
                "Missing two-hit recovery");
    }
}

void accessAndResponse() {
    for (int percent : {0, 50, 100}) {
        auto shake = armed(Power::Shake, {1, percent});
        shake.advance(34000);
        auto v = shake.view(player);
        require(v.active && v.edgePixels == percent / 25.f && v.staticEdges == (percent == 0) &&
                    !shake.view(rival).edgePixels && !shake.mapping(player, 34000).inverted,
                "Shake display settings");
        auto full = shake;
        full.advance(34999);
        require(full.view(player).active, "Shake cut early");
        full.advance(35000);
        require(!full.view(player).active && !full.view(player).staticEdges, "Shake stuck");
        shake.judge(player, 34000, J::Good);
        shake.judge(player, 34500, J::Good);
        require(!shake.view(player).active, "Shake recovery");
    }
    for (int level : {0, 1}) {
        auto riff = armed(Power::Riff, {level});
        require(!riff.judge(player, 34000, J::Good), "Call credited as response");
        for (int t : {38000, level ? 38500 : 39500, 40000})
            require(riff.judge(player, t, J::Good), "Reply onset");
        require(!riff.judge(player, 40000, J::Perfect), "Duplicate reply");
        riff.judge(player, 41500, J::Wrong);
        riff.advance(41999);
        require(!riff.view(player).bonus && riff.view(player).active, "Premature reply bonus");
        riff.advance(42000);
        riff.advance(42000);
        require(riff.view(player).bonus == 4 && !riff.view(rival).bonus && !riff.view(player).active,
                "Reply bonus missing or repeated");
    }
}

void delayedJudgement() {
    Duel late, exact;
    for (int t : {16000, 16250, 16500, 17500}) {
        exact.judge(rival, t, J::Good);
        late.advance(t + 60);
        require(!late.judge(rival, t, J::Idle), "Partial chord credited early");
        require(late.judge(rival, t, J::Good) && !late.judge(rival, t, J::Good),
                "Delayed chord must count exactly once");
    }
    for (auto duel : {&late, &exact}) {
        duel->advance(25999);
        require(duel->attack(rival, Power::Invert), "Last arm instant");
        auto notice = duel->view(player);
        require(notice.warning && notice.startsAt - duel->time() >= 8000, "Notice too short");
        require(!duel->judge(player, 23500, J::Perfect), "Charge reopened");
    }
    for (int t : {28000, 28500}) {
        exact.judge(player, t, J::Good);
        late.advance(t + 60);
        require(late.judge(player, t, J::Good) && late.time() == t + 60, "Late guard lost or rewound");
        require(!late.judge(player, t, J::Good), "Guard counted twice");
    }
    exact.advance(30000);
    late.advance(30000);
    require(exact.view(player) == late.view(player) && late.view(player).defense == Defense::Block,
            "Late attack changed defense");

    auto frozen = armed(Power::Invert, {1, 100, true});
    frozen.advance(29560);
    require(frozen.judge(player, 29500, J::Perfect) && frozen.judge(player, 28500, J::Assisted),
            "Out-of-order defense");
    frozen.advance(30000);
    const auto resolved = frozen.view(player);
    require(resolved.defense == Defense::Block && !frozen.judge(player, 28000, J::Good) &&
                resolved == frozen.view(player),
            "Closed defense changed retroactively");
    auto active = armed(Power::Riff);
    active.advance(30000);
    require(!active.judge(player, 29500, J::Perfect) && active.view(player).warning &&
                active.view(player).startsAt - active.time() == 4000,
            "Locked preview notice changed");
    active.advance(42000);
    require(!active.judge(player, 41500, J::Perfect), "Closed response reopened");
}

void clockAndFailure() {
    auto paused = armed(Power::Invert);
    paused.pause();
    auto frozen = paused.view(player);
    require(frozen.paused && !paused.advance(40000) && !paused.judge(player, 28000, J::Perfect) &&
                !paused.fail(rival) && paused.view(player) == frozen && paused.time() == 24000,
            "Paused battle mutated");
    paused.resume();
    paused.advance(34000);
    require(!paused.advance(30000) && paused.view(player).active, "Clock rewound");
    require(paused.fail(rival) && !paused.fail(player) && !paused.advance(40000) &&
                paused.view(player).phase == Phase::Failed && paused.view(player).failed == rival &&
                !paused.view(player).active && !paused.mapping(player, 34000).inverted,
            "Failure was not terminal");

    auto single = armed(Power::Riff);
    for (int t : {38000, 38500, 40000, 41500})
        single.judge(player, t, J::Perfect);
    auto granular = single;
    for (int t = granular.time(); t < granular.end(); t += 7)
        granular.advance(t);
    granular.advance(granular.end());
    single.advance(900000);
    require(single.time() == single.end() && single.view(player).phase == Phase::Finished &&
                single.view(player).bonus == 4 && single.view(player) == granular.view(player) &&
                single.view(rival) == granular.view(rival) && !single.attack(rival, Power::Invert),
            "Skipped frame changed result");

    for (auto option : {Options{-1}, Options{5}, Options{0, -1}, Options{1, 101}}) {
        bool rejected = false;
        try {
            (void)Duel(option);
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        require(rejected, "Invalid setup accepted");
    }
}
} // namespace

int main() {
    try {
        timingAndCharge();
        inversion();
        defense();
        easyShake();
        accessAndResponse();
        delayedJudgement();
        clockAndFailure();
        std::cout << "Battle duel OK: resources, warning, defense, accessibility, timing and replay\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
