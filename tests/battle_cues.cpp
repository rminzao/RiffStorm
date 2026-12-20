#include "../src/battle/cues.h"
#include <iostream>
#include <stdexcept>

#include "../src/battle/variation.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <tuple>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef small
#undef small
#endif
#pragma comment(lib, "gdi32.lib")
#endif

// Draw with the client's layout and GDI fonts but no SDL or sound.
namespace {
using std::clamp;
using std::string;
using std::to_string;
enum C { white, black, red, yellow, cyan, dim };
constexpr C paint[] = {red, white, cyan, yellow, white};
constexpr float skyline = 207, hitY = 754;
bool pad = false;
int overlays = 0, checks = 0;
float laneX(float, float) {
    return 0;
}
C shade(C c, float) {
    return c;
}
C alpha(C c, int) {
    return c;
}
void box(double, double, double, double, C) {
}
void outline(double, double, double, double, C) {
}
void stroke(double, double, double, double, double, C) {
}
void tape(double, double, double, double) {
}
void oval(double, double, double, double, C) {
}

struct Size {
    int w, h;
};
struct Bounds {
    string text;
    int x, y, w, h;
};
std::vector<Bounds> drawn;
std::map<std::tuple<string, int, bool>, Size> widths;
Size measure(const string &text, int size, bool heavy) {
    auto key = std::tuple{text, size, heavy};
    if (auto found = widths.find(key); found != widths.end())
        return found->second;
    Size result{0, size};
#ifdef _WIN32
    const auto n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, nullptr, 0);
    if (n <= 1)
        throw std::runtime_error("Invalid UTF-8");
    std::wstring word(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, word.data(), n);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-2 * size, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE extent{};
    const bool measured = font && old && GetTextExtentPoint32W(dc, word.c_str(), n - 1, &extent);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    if (!measured)
        throw std::runtime_error("GDI measurement failed");
    result = {int((extent.cx + size + 1) / 2), int((extent.cy + 5) / 2)};
#endif
    widths.emplace(key, result);
    return result;
}

void txt(const string &text, int x, int y, int size, C, bool center, int maxW = 1600, bool heavy = true) {
    const auto [w, h] = measure(text, size, heavy);
    if (w > maxW)
        throw std::runtime_error(text + " too wide: " + to_string(w) + " > " + to_string(maxW));
    x -= center ? w / 2 : 0;
    y -= h / 2;
    if (x < 464 || x + w > 1136 || y < 12 || y + h > 186)
        throw std::runtime_error("Outside duel banner: " + text);
    for (const auto &prev : drawn) {
        if (x < prev.x + prev.w && x + w > prev.x && y < prev.y + prev.h && y + h > prev.y)
            throw std::runtime_error("Overlap: " + text + " / " + prev.text);
    }
    drawn.push_back({text, x, y, w, h});
}
void small(const string &text, int x, int y, int size, C c, bool center, int maxW) {
    txt(text, x, y, size, c, center, maxW, false);
}
void chip(int, int, int, int, const string &, bool, int) {
}
} // namespace

#include "../src/ui/duel_hud.h"

namespace {
using namespace battle;
using J = rhythm::Judgement;
constexpr Side player = Side::Player, rival = Side::Rival;
constexpr Device dualSense = Device::DualSense, keyboard = Device::Keyboard;

void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}

Cue at(Duel &d, int ms) {
    check(d.advance(ms), "Clock rejected");
    auto view = d.view(player);
    auto c = cue(d, dualSense);
    check(d.time() == ms && c.view == view && d.view(player) == view, "Presentation changed play");
    return c;
}

// First four groups of the authored charging phrase earn one charge per side.
Duel charged(int level, int shift = 0, int intensity = 100, bool canReturn = true) {
    constexpr int stamps[][4] = {{16000, 16500, 17500, 18000},
                                 {16000, 16250, 16500, 17500},
                                 {16000, 16250, 16500, 17500},
                                 {16000, 16250, 16500, 16750},
                                 {16000, 16250, 16500, 16750}};
    Options options{level, intensity, canReturn};
    Duel d(options, options, shift >= 64000 ? 4 : 2);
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
        auto p = buttonLabel(d, side, i, stamp, dualSense);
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
    auto turn = cue(d, dualSense, Power::Invert);
    check(turn.canArm == (from == player) && turn.view.attacker == from, "Wrong arm prompt");
    check(d.attack(from, Power::Invert), "Arm rejected");
    auto armed = cue(d, dualSense);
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
    check(!at(empty, 56000).canArm && cue(empty, dualSense).title == "SEM CARGA", "No charge prompt");
    check(at(empty, 58000).title.empty(), "Unarmed effect");
    check(at(empty, 80000).title.empty(), "Stale finish");
    auto d = charged(2, 32000);
    auto command = cue(d, dualSense, Power::Riff);
    check(command.name == "DESAFIO DE RIFF" && command.instruction == "TRIÂNGULO PARA ARMAR" &&
              cue(d, keyboard).instruction == "P PARA ARMAR" && !cue(d, dualSense, Power::None).canArm,
          "Wrong control");
    d.pause();
    check(!cue(d, dualSense).canArm && cue(d, dualSense).instruction.empty(), "Armed during pause");
    d.resume();
    auto timeout = d;
    check(at(timeout, 57999).canArm && !at(timeout, 58000).canArm, "Arm limit");
    check(d.attack(player, Power::Riff), "Player riff");
    check(at(d, 62900).remainingMs == 3100, "Preview");
    d.pause();
    check(!d.advance(67000) && cue(d, dualSense).title == "PAUSA" && cue(d, dualSense).remainingMs == 3100,
          "Countdown drift");
    d.resume();
    check(at(d, 66000).title == "CHAMADA" && at(d, 69999).remainingMs == 1, "Call");
    check(at(d, 70000).title == "JÔ RESPONDE" && at(d, 73999).remainingMs == 1, "Reply");
    check(at(d, 74000).title.empty(), "Stale riff");
}

bool visible(std::string_view word) {
    return std::any_of(drawn.begin(), drawn.end(),
                       [&](const auto &field) { return field.text.find(word) != string::npos; });
}

void inspect(const Duel &duel, bool available = true, Power selected = Power::Difficulty,
             bool stringAvailable = false, bool stealAvailable = false) {
    for (bool controller : {false, true}) {
        pad = controller;
        drawn.clear();
        ++overlays;
        const auto state =
            cue(duel, controller ? dualSense : keyboard, selected, stringAvailable, stealAvailable);
        showduel::drawDuelHud(duel, selected, 100, 17, true, available, stringAvailable, stealAvailable);
        if (state.view.paused) {
            check(!visible("PALHETADA") && !visible("CORDA ROMPIDA") && !visible("ROUBO DE CARGA"),
                  "Cue drawn over pause");
        } else if (state.view.phase == Phase::Intro) {
            check(visible("PALHETADA EXTRA") == available && visible("CORDA ROMPIDA") == stringAvailable &&
                      visible("DESAFIO DE RIFF") && visible("ROUBO DE CARGA") == stealAvailable,
                  "Wrong intro");
            if (stealAvailable) {
                string order;
                for (const auto &line : drawn)
                    order += line.text;
                const auto steal = order.find("ROUBO DE CARGA");
                check(order.find("INVERSÃO") < order.find("TREMOR") &&
                          order.find("TREMOR") < order.find("DESAFIO DE RIFF") &&
                          order.find("DESAFIO DE RIFF") < steal &&
                          (!available || steal < order.find("PALHETADA EXTRA")) &&
                          (!stringAvailable || (available ? order.find("PALHETADA EXTRA") : steal) <
                                                   order.find("CORDA ROMPIDA")) &&
                          visible(pad ? "Triângulo" : "P para armar"),
                      "Intro power order or control");
            }
        } else {
            check(visible("PALHETADA EXTRA") == (state.name == "PALHETADA EXTRA") &&
                      visible("CORDA ROMPIDA") == (state.name == "CORDA ROMPIDA") &&
                      visible("ROUBO DE CARGA") == (state.name == "ROUBO DE CARGA"),
                  "Power availability");
            if (state.view.power == Power::String)
                check(!visible("SOM") && !visible("TIMBRE") && !visible("SILÊNCIO") && !visible("ATAQUES"),
                      "Unexpected audio or extra repair meter");
            if (!state.title.empty())
                check(visible(state.title), "Missing phase");
            if (!state.instruction.empty())
                check(visible(state.instruction), "Instruction lost");
            if (!state.target.empty())
                check(visible("ALVO   " + string(state.target)), "Wrong target label");
        }
        check(!visible("SEGURE") && !visible("640") && !visible("NÍVEL"), "Unsupported hold or level");
    }
}

void extraPick(int level, int shift) {
    auto d = charged(level, shift);
    const bool second = (shift / Duel::roundMs) % 2 != 0;
    const auto from = second ? player : rival, to = second ? rival : player;
    const int start = 34000 + shift;
    const auto choice = cue(d, dualSense, Power::Difficulty);
    check(choice.canArm == second && choice.title == (second ? "SUA VEZ" : "VEZ DE JÔ"),
          "New selection timing");
    if (second) {
        check(choice.name == "PALHETADA EXTRA" && choice.icon == CueIcon::ExtraPick &&
                  choice.instruction.starts_with("TRIÂNGULO") &&
                  cue(d, keyboard, Power::Difficulty).instruction.starts_with("P   /"),
              "Selection prompts");
    }
    inspect(d);
    check(d.attack(from, Power::Difficulty), "Extra pick rejected");
    const auto armed = at(d, 25999 + shift);
    check(armed.remainingMs == 1 && armed.icon == CueIcon::ExtraPick &&
              armed.target == (second ? "JÔ" : "VOCÊ") && armed.instruction.find("RIFF") != string::npos,
          "Armed target");
    inspect(d);
    const auto guard = at(d, 26000 + shift);
    check(guard.remainingMs == 4000 && guard.icon == CueIcon::Shield && !guard.confirmed &&
              guard.instruction.find("2 DE 3") != string::npos,
          "Defense timing");
    inspect(d);

    auto defended = d;
    check(defended.judge(to, (level ? 28000 : 27500) + shift, J::Assisted) &&
              defended.judge(to, 28500 + shift, J::Good),
          "Two defense attacks");
    auto blocked = defended;
    const auto stopped = at(blocked, 30000 + shift);
    check(stopped.icon == CueIcon::Shield && stopped.target.empty() && !stopped.confirmed &&
              stopped.instruction.empty() && stopped.title == (second ? "JÔ BLOQUEOU" : "VOCÊ BLOQUEOU"),
          "Extra survived block");
    inspect(blocked);
    check(at(blocked, start).title.empty(), "Stale blocked impact");
    check(defended.advance(29560 + shift) && defended.judge(to, 29500 + shift, J::Perfect), "Third attack");

    for (bool reverse : {false, true}) {
        auto match = reverse ? defended : d;
        const auto target = reverse ? from : to;
        check(!at(match, 29999 + shift).confirmed, "Premature variation");
        const auto warning = at(match, 30000 + shift);
        check(warning.confirmed && warning.remainingMs == 4000 && warning.view.target == target &&
                  warning.icon == (reverse ? CueIcon::Return : CueIcon::ExtraPick) &&
                  warning.instruction.find(target == player ? "SEU RIFF" : "RIFF DE JÔ") != string::npos,
              "Preview");
        inspect(match);
        match.pause();
        check(!match.advance(start) && cue(match, dualSense).remainingMs == 4000 &&
                  cue(match, dualSense).instruction.empty(),
              "Pause drift");
        inspect(match);
        match.resume();
        check(at(match, start - 1).remainingMs == 1, "Short warning");
        const auto impact = at(match, start);
        check(impact.remainingMs == 4000 && impact.view.active && impact.confirmed &&
                  impact.icon == CueIcon::ExtraPick && impact.view.target == target &&
                  impact.instruction.find(target == player ? "SEU RIFF" : "RIFF DE JÔ") != string::npos,
              "Impact target");
        inspect(match);
        labels(match, level, target, start, false);
        const rhythm::Chart call{
            {start, 0, 0}, {start + (level ? 500 : 1500), 1, 0}, {start + 2000, 2, 0}, {start + 3500, 1, 0}};
        const auto version = shift >= 64000 ? Arrangement::Stage : Arrangement::Rehearsal;
        const auto plan = planVariation(call, level, shift / Duel::roundMs, version);
        check(plan && plan->extra().t == start + (level ? 1500 : 500) && !plan->extra().d &&
                  plan->previewMs() == start - 4000 && plan->endMs() == start + 4000,
              "Variation out of sync");
        check(at(match, plan->extra().t).view.active && at(match, start + 3999).remainingMs == 1,
              "Cut short");
        const auto done = at(match, start + 4000);
        check(!done.confirmed && done.target.empty() && done.title.empty() && done.name.empty() &&
                  done.instruction.empty(),
              "Stale variation");
        inspect(match);
    }
}

void brokenString(int level, int shift) {
    auto d = charged(level, shift);
    const auto from = (shift / Duel::roundMs) % 2 ? player : rival;
    const auto to = from == player ? rival : player;
    const auto power = Power::String;
    const int preview = 30000 + shift, start = 34000 + shift;
    auto draw = [](const Duel &duel) { inspect(duel, true, Power::String, true); };
    check(!cue(d, dualSense, power).canArm && cue(d, keyboard, power).name.empty(),
          "String selected without opt-in");
    inspect(d, true, power, false);
    const auto arm = cue(d, dualSense, power, true);
    check(arm.canArm == (from == player) && arm.view.attacker == from, "Wrong string turn");
    if (from == player)
        check(arm.icon == CueIcon::BrokenString && arm.name == "CORDA ROMPIDA" &&
                  arm.instruction.starts_with("TRIÂNGULO") &&
                  cue(d, keyboard, power, true).instruction.starts_with("P   /"),
              "Arm control");
    draw(d);
    check(d.attack(from, power), "String attack");
    const auto armed = at(d, 25999 + shift);
    check(armed.remainingMs == 1 && armed.icon == CueIcon::BrokenString && armed.title == "PODER ARMADO" &&
              armed.name == "CORDA ROMPIDA" && armed.target == (to == player ? "VOCÊ" : "JÔ"),
          "Missing string attack");
    draw(d);
    const auto guard = at(d, 26000 + shift);
    check(guard.remainingMs == 4000 && guard.icon == CueIcon::Shield && !guard.confirmed &&
              guard.instruction.find("2 DE 3") != string::npos,
          "String guard timing");
    draw(d);
    auto reverse = d;
    check(reverse.judge(to, (level ? 28000 : 27500) + shift, J::Assisted) &&
              reverse.judge(to, 28500 + shift, J::Good),
          "Block");
    auto blocked = reverse;
    const auto block = at(blocked, preview);
    check(block.title == (to == player ? "VOCÊ BLOQUEOU" : "JÔ BLOQUEOU") && block.icon == CueIcon::Shield &&
              block.name.empty() && block.target.empty() && block.instruction.empty() && !block.confirmed,
          "Blocked string still pending");
    draw(blocked);
    check(at(blocked, start).title.empty(), "Blocked string started");
    check(reverse.advance(preview - 440) && reverse.judge(to, preview - 500, J::Perfect),
          "Late string reversal");
    for (bool returned : {false, true}) {
        auto round = returned ? reverse : d;
        const auto target = returned ? from : to;
        check(!at(round, preview - 1).confirmed, "Premature string warning");
        const auto warning = at(round, preview);
        check(warning.confirmed && warning.remainingMs == 4000 && warning.view.target == target &&
                  warning.target == (target == player ? "VOCÊ" : "JÔ") &&
                  warning.icon == (returned ? CueIcon::Return : CueIcon::BrokenString),
              "String warning");
        if (returned)
            check(warning.title == (from == player ? "JÔ DEVOLVEU" : "VOCÊ DEVOLVEU"), "Return label");
        draw(round);
        round.pause();
        check(!round.advance(start) && cue(round, dualSense).remainingMs == 4000, "Paused string");
        draw(round);
        round.resume();
        check(at(round, start - 1).remainingMs == 1, "String countdown");
        const auto impact = at(round, start);
        check(impact.view.active && impact.icon == CueIcon::BrokenString && impact.name == "CORDA ROMPIDA" &&
                  impact.remainingMs == 4000 && impact.view.target == target &&
                  impact.instruction ==
                      (target == player ? "OS BOTÕES CONTINUAM IGUAIS" : "JÔ SEGUE O RIFF DELA"),
              "Wrong impact");
        draw(round);
        labels(round, level, target, start, false);
        const int second = start + (level ? 500 : 1500);
        auto repaired = round;
        check(repaired.advance(second - 1) && !repaired.restoreString(target, second - 1) &&
                  repaired.advance(second) && repaired.restoreString(target, second) &&
                  cue(repaired, keyboard).title.empty(),
              "String cue stayed up after repair");
        draw(repaired);
        check(at(round, start + 3999).remainingMs == 1 && at(round, start + 4000).title.empty(),
              "String automatic recovery");
        draw(round);
    }
}

void steal(int level, int shift) {
    const auto from = (shift / Duel::roundMs) % 2 ? player : rival;
    const auto to = from == player ? rival : player;
    constexpr auto power = Power::Steal;
    const int preview = 30000 + shift, impact = 34000 + shift;
    auto d = charged(level, shift);
    auto draw = [](const Duel &duel) { inspect(duel, true, Power::Steal, true, true); };
    for (bool strings : {false, true}) {
        inspect(d, true, power, strings);
        for (auto device : {dualSense, keyboard}) {
            const auto stale = cue(d, device, power, strings);
            check(!stale.canArm && stale.name.empty(), "Steal allowed without opt-in");
            const auto selected = cue(d, device, power, strings, true);
            check(selected.canArm == (from == player), "Steal advertised on the wrong turn");
            if (from == player)
                check(selected.name == "ROUBO DE CARGA" && selected.icon == CueIcon::Steal &&
                          selected.instruction.starts_with(device == dualSense ? "TRIÂNGULO" : "P   /") &&
                          selected.instruction.ends_with("1 CARGA"),
                      "Steal shortcut or price");
        }
        inspect(d, true, power, strings, true);
    }
    auto noReturn = charged(level, shift, 100, false);
    auto identical = [&](const Duel &a, const Duel &b) {
        draw(a);
        const auto first = drawn;
        draw(b);
        check(std::ranges::equal(first, drawn, {}, &Bounds::text, &Bounds::text), "Early defense leak");
    };
    identical(d, noReturn);
    check(d.attack(from, power) && noReturn.attack(from, power), "Steal attack");
    const auto armed = at(d, 25999 + shift);
    check(armed.icon == CueIcon::Steal && armed.title == "PODER ARMADO" && armed.remainingMs == 1 &&
              armed.target == (to == player ? "VOCÊ" : "JÔ"),
          "Committed steal");
    draw(d);
    const auto guard = at(d, 26000 + shift);
    check(guard.remainingMs == 4000 && guard.icon == CueIcon::Shield && !guard.confirmed &&
              guard.instruction.find("2 DE 3") != string::npos,
          "Defense");
    draw(d);
    auto returned = d;
    for (auto *test : {&returned, &noReturn}) {
        check(test->judge(to, (level ? 28000 : 27500) + shift, J::Assisted) &&
                  test->judge(to, 28500 + shift, J::Good) && test->advance(preview - 440) &&
                  test->judge(to, preview - 500, J::Perfect),
              "Late steal defense");
        const auto final = at(*test, preview - 1);
        check(!final.confirmed && final.view.defense == Defense::None && final.remainingMs == 1 &&
                  final.target == armed.target,
              "Premature reversal");
    }
    identical(returned, noReturn);
    const auto block = at(noReturn, preview);
    check(block.title == (to == player ? "VOCÊ BLOQUEOU" : "JÔ BLOQUEOU") && block.name.empty() &&
              block.target.empty() && block.instruction.empty() && !block.confirmed,
          "Blocked steal remained");
    draw(noReturn);
    check(at(noReturn, impact).title.empty() && noReturn.lastSteal() &&
              noReturn.lastSteal()->result == TransferResult::Blocked,
          "Block receipt timing");
    for (bool reverse : {false, true}) {
        auto test = reverse ? returned : d;
        const auto target = reverse ? from : to;
        const auto warning = at(test, preview);
        check(warning.confirmed && warning.remainingMs == 4000 && warning.name == "ROUBO DE CARGA" &&
                  warning.instruction == "SÓ VALE CARGA LIVRE" && warning.view.target == target &&
                  warning.icon == (reverse ? CueIcon::Return : CueIcon::Steal),
              "Conditional transfer warning");
        draw(test);
        test.pause();
        check(!test.advance(impact) && !test.lastSteal(), "Paused steal settled");
        draw(test);
        test.resume();
        check(at(test, impact - 1).remainingMs == 1 && !test.lastSteal(), "Early transfer");
        auto failed = test;
        check(failed.fail(to) && cue(failed, dualSense).title.empty() && !failed.lastSteal(), "Stale steal");
        draw(failed);
        const auto closed = at(test, impact);
        check(closed.title.empty() && closed.name.empty() && closed.target.empty() && !closed.confirmed &&
                  !closed.view.active && test.lastSteal() && test.lastSteal()->at == impact &&
                  test.lastSteal()->result ==
                      (reverse ? TransferResult::NoFreeCharge : TransferResult::Moved),
              "Receipt and banner overlapped or announced wrong result");
        draw(test);
        labels(test, level, target, impact, false);
    }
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
        check(!cue(d, dualSense).edgePixels(), "Motion in pause");
        d.resume();
        check(at(d, 34999).remainingMs == 1 && at(d, 35000).title.empty(), "Stale shake");
    }
    auto riff = charged(0);
    check(riff.attack(rival, Power::Riff), "Riff");
    auto response = at(riff, 38000);
    check(response.title == "RESPONDA" && response.instruction == "ACERTE 3 DE 4", "Riff instruction");
    check(riff.fail(player) && cue(riff, dualSense).title.empty(), "Stale failure");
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
        Duel intro;
        check(intro.advance(7000), "Intro timing");
        inspect(intro);
        inspect(intro, false);
        inspect(intro, true, Power::String, true);
        inspect(intro, false, Power::String, true);
        for (bool extra : {false, true})
            for (bool strings : {false, true})
                inspect(intro, extra, Power::Steal, strings, true);
        for (int level = 0; level < rhythm::levels; ++level)
            for (int shift : {0, 32000, 64000, 96000}) {
                extraPick(level, shift);
                brokenString(level, shift);
                steal(level, shift);
            }
        choiceAndPause();
        accessibility();
        std::cout << "Battle cues OK: " << overlays << " overlays, " << widths.size() << " labels, " << checks
                  << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
