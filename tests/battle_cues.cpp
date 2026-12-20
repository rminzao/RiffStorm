#include "../src/battle/cues.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using J = rhythm::Judgement;
constexpr Side player = Side::Player, rival = Side::Rival;
constexpr Device pad = Device::DualSense, keyboard = Device::Keyboard;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

Cue at(Duel &d, int ms) {
    check(d.advance(ms), "Clock rejected");
    auto view = d.view(player);
    auto c = cue(d, pad);
    check(d.time() == ms && c.view == view && d.view(player) == view, "Presentation changed play");
    return c;
}

// First four groups of the authored charging phrase earn one charge per side.
Duel charged(int level, int shift = 0, int intensity = 100) {
    constexpr int stamps[][4] = {{16000, 16500, 17500, 18000},
                                 {16000, 16250, 16500, 17500},
                                 {16000, 16250, 16500, 17500},
                                 {16000, 16250, 16500, 16750},
                                 {16000, 16250, 16500, 16750}};
    Options options{level, intensity, true};
    Duel d(options, options, 2);
    for (int t : stamps[level])
        for (auto side : {player, rival})
            check(d.judge(side, t + shift, J::Good), "Charge rejected");
    check(at(d, 23999 + shift).title.empty(), "Early cue");
    check(at(d, 24000 + shift).view.charges == 1, "Missing charge");
    return d;
}

void labels(const Duel &d, int level, Side side, int stamp, bool invert) {
    constexpr std::string_view buttons[] = {"L2", "L1", "R1", "R2", "X"};
    constexpr std::string_view letters[] = {"A", "S", "D", "F", "G"};
    int lanes = rhythm::rules[level].lanes;
    for (int i = -1; i <= rhythm::laneCount; ++i) {
        auto p = buttonLabel(d, side, i, stamp, pad);
        auto k = buttonLabel(d, side, i, stamp, keyboard);
        if (i < 0 || i >= lanes) {
            check(p.empty() && k.empty(), "Inactive lane labelled");
        } else {
            int index = invert ? lanes - 1 - i : i;
            check(p == buttons[index] && k == letters[index], "Wrong physical button");
        }
    }
}

void boundaries(int level, int shift) {
    auto d = charged(level, shift);
    const auto from = shift ? player : rival, to = shift ? rival : player;
    auto turn = cue(d, pad, Power::Invert);
    check(turn.canArm == (from == player) && turn.view.attacker == from, "Wrong arm prompt");
    check(d.attack(from, Power::Invert), "Arm rejected");
    auto armed = cue(d, pad);
    check(armed.title == "PODER ARMADO" && !armed.canArm && !armed.confirmed && armed.name == "INVERSÃO" &&
              armed.icon == CueIcon::CrossedArrows && armed.remainingMs == 2000,
          "Armed cue");
    check(at(d, 25999 + shift).remainingMs == 1, "Arm cut short");
    auto guard = at(d, 26000 + shift);
    check(guard.icon == CueIcon::Shield && guard.remainingMs == 4000 && !guard.confirmed &&
              guard.title == (shift ? "JÔ DEFENDE" : "DEFENDA"),
          "Defense timing");
    auto last = at(d, 29999 + shift);
    check(last.remainingMs == 1 && last.seconds() == 1 && !last.confirmed, "Early confirmation");
    labels(d, level, to, 34000 + shift, false);
    auto preview = at(d, 30000 + shift);
    check(preview.confirmed && preview.seconds() == 4 && preview.remainingMs == 4000 &&
              preview.target == (shift ? "JÔ" : "VOCÊ") && preview.view.warning,
          "Missing final preview");
    labels(d, level, to, 33999 + shift, false);
    labels(d, level, to, 34000 + shift, true);
    labels(d, level, from, 34000 + shift, false);
    check(at(d, 30999 + shift).seconds() == 4 && at(d, 31000 + shift).seconds() == 3, "Rounded too soon");
    auto countdown = at(d, 33999 + shift);
    check(countdown.remainingMs == 1 && countdown.seconds() == 1 && !countdown.view.active, "Preview cut");
    auto start = at(d, 34000 + shift);
    check(start.view.active && !start.view.warning && start.confirmed && start.remainingMs == 4000 &&
              start.instruction.empty() == (to == rival),
          "Impact timing or player instruction");
    check(at(d, 37999 + shift).remainingMs == 1, "Early expiry");
    auto expired = at(d, 38000 + shift);
    check(!expired.confirmed && expired.title.empty() && expired.target.empty() && !expired.seconds() &&
              expired.name.empty() && expired.icon == CueIcon::None,
          "Stale cue");
    labels(d, level, to, 37999 + shift, true);
    labels(d, level, to, 38000 + shift, false);
}

void defense(int level, int shift) {
    auto d = charged(level, shift);
    const auto from = shift ? player : rival, to = shift ? rival : player;
    check(d.attack(from, Power::Invert), "Attack");
    check(d.judge(to, (level ? 28000 : 27500) + shift, J::Assisted) && d.judge(to, 28500 + shift, J::Good),
          "Guard");
    auto blocked = d;
    auto block = at(blocked, 30000 + shift);
    check(block.icon == CueIcon::Shield && block.view.guardHits == 2 && block.target.empty() &&
              block.title == (shift ? "JÔ BLOQUEOU" : "VOCÊ BLOQUEOU") && !block.confirmed &&
              !block.seconds(),
          "Block still threatens");
    labels(blocked, level, to, 34000 + shift, false);
    check(at(blocked, 34000 + shift).title.empty(), "Stale block");
    check(d.advance(29560 + shift) && d.judge(to, 29500 + shift, J::Perfect), "Late third guard");
    check(!at(d, 29999 + shift).confirmed, "Return announced early");
    auto reversed = at(d, 30000 + shift);
    check(reversed.icon == CueIcon::Return && reversed.confirmed && reversed.remainingMs == 4000 &&
              reversed.title == (shift ? "JÔ DEVOLVEU" : "VOCÊ DEVOLVEU") &&
              reversed.target == (shift ? "VOCÊ" : "JÔ") && reversed.name == "INVERSÃO",
          "Return notice");
    labels(d, level, to, 34000 + shift, false);
    labels(d, level, from, 34000 + shift, true);
    check(at(d, 33999 + shift).seconds() == 1 && at(d, 34000 + shift).view.target == from,
          "Return did not keep warning");
}

void choiceAndPause() {
    Duel empty({}, {}, 2);
    check(at(empty, 15999).title.empty(), "Intro prompt");
    check(!at(empty, 56000).canArm && cue(empty, pad).title == "SEM CARGA", "No charge prompt");
    check(at(empty, 58000).title.empty(), "Unarmed effect");
    check(at(empty, 80000).title.empty(), "Stale finish");
    auto d = charged(2, 32000);
    auto command = cue(d, pad, Power::Riff);
    check(command.name == "DESAFIO DE RIFF" && command.instruction == "TRIÂNGULO PARA ARMAR" &&
              cue(d, keyboard).instruction == "P PARA ARMAR" && !cue(d, pad, Power::None).canArm,
          "Wrong control");
    d.pause();
    check(!cue(d, pad).canArm && cue(d, pad).instruction.empty(), "Armed during pause");
    d.resume();
    auto timeout = d;
    check(at(timeout, 57999).canArm && !at(timeout, 58000).canArm, "Arm limit");
    check(d.attack(player, Power::Riff), "Player riff");
    check(at(d, 62900).remainingMs == 3100, "Preview");
    d.pause();
    check(!d.advance(67000) && cue(d, pad).title == "PAUSA" && cue(d, pad).remainingMs == 3100,
          "Countdown drift");
    d.resume();
    check(at(d, 66000).title == "CHAMADA" && at(d, 69999).remainingMs == 1, "Call");
    check(at(d, 70000).title == "JÔ RESPONDE" && at(d, 73999).remainingMs == 1, "Reply");
    check(at(d, 74000).title.empty(), "Stale riff");
}

void accessibility() {
    for (int intensity : {0, 50, 100}) {
        auto d = charged(2, 0, intensity);
        check(d.attack(rival, Power::Shake), "Shake");
        auto shake = at(d, 34000);
        check(shake.icon == CueIcon::CrackedSpeaker && shake.edgePixels() == intensity / 25.f &&
                  shake.view.staticEdges == (intensity == 0) && shake.remainingMs == 1000,
              "Edge intensity");
        labels(d, 2, player, 34000, false);
        d.pause();
        check(!cue(d, pad).edgePixels(), "Motion in pause");
        d.resume();
        check(at(d, 34999).remainingMs == 1 && at(d, 35000).title.empty(), "Stale shake");
    }
    auto riff = charged(0);
    check(riff.attack(rival, Power::Riff), "Riff");
    auto response = at(riff, 38000);
    check(response.title == "RESPONDA" && response.instruction == "ACERTE 3 DE 4", "Riff instruction");
    check(riff.fail(player) && cue(riff, pad).title.empty(), "Stale failure");
}
} // namespace

int main() {
    try {
        for (int level = 0; level < rhythm::levels; ++level) {
            for (int shift : {0, 32000}) {
                boundaries(level, shift);
                defense(level, shift);
            }
        }
        choiceAndPause();
        accessibility();
        std::cout << "Battle cues OK: 5 levels, 2 turns, preview, guard, return, pause and controls\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
