#include "../src/battle/groups.h"
#include "../src/battle/opponent.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using rhythm::Chart;
using J = rhythm::Judgement;
constexpr Side player = Side::Player;
constexpr Side rival = Side::Rival;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void chordAndTiming() {
    const Chart notes{{16000, 0, 0}, {16000, 2, 0}, {16250, 1, 0}, {16500, 2, 0}};
    Duel battle({2}, {2}, 2);
    Groups groups(battle, notes, notes);
    check(!groups.record(Side::None, {16000, 15920, J::Good, 0}) &&
              !groups.record(player, {16000, 15920, J::Good, 5}) &&
              !groups.record(player, {16000, 15920, J::Idle, 0}) &&
              !groups.record(player, {16000, 15920, J::Perfect, 2}),
          "Invalid event accepted");
    check(groups.record(player, {16000, 15880, J::Assisted, 0}), "First finger");
    check(groups.record(player, {16000, 15880, J::Assisted, 0}), "Duplicate finger");
    check(groups.advance(15960) && groups.resolved().empty(), "One finger counted as chord");
    check(groups.record(player, {16000, 15980, J::Perfect, 1}), "Second finger");
    check(groups.advance(15999) && battle.time() == 15999 && groups.resolved().empty(),
          "Early hit jumped clock");
    check(groups.advance(16000) &&
              groups.resolved() == std::vector<GroupResult>{{player, 16000, 16000, J::Assisted, true}},
          "Wrong weakest finger");
    check(!groups.record(player, {16000, 16000, J::Perfect, 1}), "Settled group replayed");
    check(!groups.advance(15999) && battle.time() == 16000, "Reversed time");
    check(!groups.record(player, {16250, 15999, J::Perfect, 2}), "Stale event accepted");
    check(groups.advance(16000) && groups.resolved().empty(), "Repeated frame duplicated hit");
}

void missesAndSustains() {
    const Chart notes{{16000, 0, 0}, {16000, 2, 0}, {16250, 1, 0}, {16500, 2, 340}, {17500, 0, 260}};
    Duel battle({2}, {2}, 2);
    Groups groups(battle, notes, notes);
    std::vector<GroupEvent> events{{16000, 16000, J::Perfect, 0}, {16000, 16106, J::Passed, 0},
                                   {16250, 16250, J::Perfect, 2}, {16250, 16250, J::Wrong, 2},
                                   {16500, 16500, J::Perfect, 3}, {16500, 16620, J::Dropped, 3},
                                   {-1, 17000, J::Wrong, -1},     {17500, 17500, J::Good, 4}};
    check(groups.consume(player, events) == 8 && events.empty(), "Observer batch not drained");
    check(groups.advance(16105) && groups.resolved().empty(), "Partial chord settled before deadline");
    check(groups.advance(17600), "Miss frame");
    const std::vector<GroupResult> expected{{player, 16000, 16106, J::Passed, true},
                                            {player, 16250, 16250, J::Wrong, true},
                                            {player, 16500, 16620, J::Dropped, true},
                                            {player, -1, 17000, J::Wrong, false}};
    check(groups.resolved() == expected && groups.resolved().back().standalone(),
          "Partial, wrong, dropped, or stray misidentified");
    check(groups.advance(17760) &&
              groups.resolved() == std::vector<GroupResult>{{player, 17500, 17760, J::Good, true}},
          "Hold was not settled at its end");
    check(groups.advance(24000) && battle.view(player).charges == 0, "Failed groups charged a power");
}

void lateFrame(bool atDeadline) {
    const Chart notes{{16000, 0, 0}, {16250, 1, 0}, {16500, 2, 0}, {17500, 1, 0},
                      {28000, 2, 0}, {28500, 1, 0}, {29500, 0, 0}};
    Duel battle({2}, {2}, 2);
    Groups groups(battle, notes, notes);
    // The host drains the two musicians separately, in reverse time order.
    for (auto side : {rival, player})
        for (int i = 3; i >= 0; --i)
            check(groups.record(side, {notes[i].t, notes[i].t, J::Perfect, i}), "Charge input");
    check(groups.advance(24000) && groups.resolved().size() == 8, "Skipped charge boundary");
    for (int i = 0; i < 8; ++i) {
        const auto &event = groups.resolved()[i];
        check(event.side == (i % 2 ? rival : player) && event.at == notes[i / 2].t && event.accepted,
              "Cross-side order changed");
    }
    check(battle.view(player).charges == 1 && battle.view(rival).charges == 1, "Charge lost");
    check(battle.attack(rival, Power::Invert), "Attack not armed");
    check(groups.record(player, {28000, 28106, J::Passed, 4}) &&
              groups.record(player, {28500, 28530, J::Perfect, 5}) &&
              groups.record(player, {29500, atDeadline ? 30000 : 29560, J::Good, 6}),
          "Guard input");
    battle.pause();
    check(!groups.advance(31000) && battle.time() == 24000, "Paused cursor moved");
    battle.resume();
    check(groups.advance(31000) && groups.resolved().size() == 3, "Lost guard while paused");
    const auto view = battle.view(player);
    check(groups.resolved().back().accepted == !atDeadline, "Deadline is not exclusive");
    check(view.guardHits == (atDeadline ? 1 : 2) &&
              view.defense == (atDeadline ? Defense::None : Defense::Block),
          "Guard resolved in wrong order");
    check(!groups.record(player, {29500, 29560, J::Good, 6}), "Closed defence reopened");
}

std::vector<GroupResult> replay(int frameMs) {
    const Chart notes{{16000, 0, 0}, {16000, 2, 0}, {16250, 1, 0}, {16500, 2, 0},   {17500, 1, 260},
                      {18000, 0, 0}, {18000, 2, 0}, {18500, 1, 0}, {19500, 1, 260}, {20000, 0, 0},
                      {20000, 2, 0}, {28000, 2, 0}, {28500, 1, 0}, {29500, 0, 0},   {79500, 1, 380}};
    using Keys = rhythm::Keys;
    const Keys left{true}, middle{false, true}, chord{true, false, true},
        extra{false, true, false, false, true};
    const std::vector<Opponent::Transition> inputs{
        {15870, left},   {15990, chord},  {16030, {}},
        {16250, middle}, {16290, {}},     {16500, {false, false, true}},
        {16540, {}},     {17500, middle}, {17760, {}},
        {18140, left},   {18160, {}},     {18500, extra},
        {18540, {}},     {19500, middle}, {19570, {}},
        {20090, left},   {20155, chord},  {20195, {}},
        {21400, left},   {21440, {}},     {28500, middle},
        {28540, {}},     {29560, left},   {29595, {}},
        {79500, middle}, {79880, {}}};
    rhythm::Session human;
    human.reset(notes, 2, 0, false, true);
    human.observe(true);
    Opponent jo(notes, 2, 42);
    jo.judge().observe(true);
    Duel battle({2}, {2}, 2);
    Groups groups(battle, human.notes, jo.music().notes);
    std::vector<GroupResult> history;
    std::size_t cursor = 0;
    bool guarded = false;
    while (battle.time() < battle.end()) {
        // Stop for the command, but deliberately cross the guard deadline.
        const int frame = std::min(battle.time() + frameMs, battle.time() < 24000 ? 24000 : battle.end());
        while (cursor < inputs.size() && inputs[cursor].ms <= frame) {
            const auto &input = inputs[cursor++];
            human.step(input.ms, input.keys);
        }
        human.step(frame, human.held);
        check(jo.advance(frame), "Replay clock moved backwards");
        groups.consume(rival, jo.judge().events);
        groups.consume(player, human.events);
        check(human.events.empty() && jo.music().events.empty(), "Session observer not drained");
        check(groups.advance(frame) && battle.time() == frame, "Audio clock diverged");
        const auto &batch = groups.resolved();
        history.insert(history.end(), batch.begin(), batch.end());
        if (frame == 24000)
            check(battle.view(player).charges == 1 && battle.attack(rival, Power::Invert), "No charge");
        if (!guarded && frame >= 30000) {
            const auto view = battle.view(player);
            check(view.guardHits == 2 && view.defense == Defense::Block, "Lagged defence rejected");
            guarded = true;
        }
    }
    check(battle.view(player).phase == Phase::Finished && !groups.advance(80000) && groups.resolved().empty(),
          "Last audio tick not sealed");
    return history;
}

void observerCadence() {
    const auto history = replay(5);
    check(history == replay(1250), "Session outcomes depend on frame rate");
    std::vector<GroupResult> actual;
    for (const auto &event : history)
        if (event.side == player)
            actual.push_back(event);

    // The partial chord expires 70 ms after the assisted first finger. A
    // second chord begun inside the strict window keeps its Good rating.
    const std::vector<GroupResult> expected{
        {player, 16000, 16000, J::Assisted, true}, {player, 16250, 16250, J::Perfect, true},
        {player, 16500, 16500, J::Perfect, true},  {player, 17500, 17760, J::Perfect, true},
        {player, 18000, 18211, J::Passed, true},   {player, 18500, 18500, J::Wrong, true},
        {player, 19500, 19570, J::Dropped, true},  {player, 20000, 20155, J::Good, true},
        {player, -1, 21400, J::Wrong, false},      {player, 28000, 28151, J::Passed, true},
        {player, 28500, 28500, J::Perfect, true},  {player, 29500, 29560, J::Good, true},
        {player, 79500, 79880, J::Perfect, false}};
    check(actual == expected, "Session and group decisions disagree");
    check(history.size() == expected.size() + 12, "Missing opponent group");
}

void observerFailure() {
    rhythm::Session human;
    human.reset({{16000, 0, 0}}, 2);
    human.observe(true);
    Duel battle({2}, {2}, 2);
    Groups groups(battle, human.notes, {});
    for (int t = 17000; t <= 17900; t += 100) {
        human.step(t, {true});
        human.step(t + 20, {});
    }
    check(human.failed && groups.consume(player, human.events) == 11 && human.events.empty(),
          "Missing fatal event");
    check(groups.advance(17900) && groups.resolved().size() == 11 && groups.resolved().front().at == 16106 &&
              groups.resolved().back().at == 17900,
          "Lost a deadline before failure");
    check(battle.fail(player) && !groups.advance(18000) && battle.time() == 17900,
          "Advanced after fatal event");
}

} // namespace

int main() {
    try {
        chordAndTiming();
        missesAndSustains();
        lateFrame(false);
        lateFrame(true);
        observerCadence();
        observerFailure();
        std::cout << "Battle groups OK\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
