#include "../src/game/garage_take.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>
#include <type_traits>

namespace {
using namespace tour::garage;
using career::betim::events::Id;
using career::booking::Route;
using enum Cut;
constexpr auto shortCut = ShortNoLongSolo;
constexpr auto longCut = LongFullSolo;
const std::array<std::string, 1> catalog{"Asfalto"};

void check(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}

void reject(auto action) {
    try {
        action();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Invalid garage transition accepted");
}

History table() {
    using namespace career;
    using namespace career::betim;
    using enum v1::Event;
    constexpr std::array<itinerary::Record, 3> seed{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(seed);
    const auto visit = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(Reply::RehearseWithLia)
                           .duel(Result::Won, Slot::Saturday)
                           .finishOpening()
                           .leave(Exit::Radio);
    return recap::evidence(plan, visit);
}

void eligibility() {
    static_assert(bounds(shortCut).musicFrames() == 1'617'000);
    static_assert(bounds(longCut).musicFrames() == 3'234'000);
    static_assert(bounds(shortCut).id == "Asfalto" && bounds(longCut).id == "Asfalto");
    static_assert(!std::is_convertible_v<Attempt, tour::setlist::Attempt>);
    static_assert(!std::is_copy_constructible_v<Controller>);
    const auto unclaimed = table();
    reject([&] { (void)Controller(unclaimed); });
    const auto declinedManager = unclaimed.record({Id::DeclineDario});
    reject([&] { (void)Controller(declinedManager); });
    for (auto route : {Route::BeloHorizonte, Route::SeteLagoas}) {
        const auto deal = unclaimed.record({Id::Contract, int(route)});
        reject([&] { (void)Controller(deal); });
        const auto onRoad = deal.record({Id::Depart});
        reject([&] { (void)Controller(onRoad); });
    }
    const auto decline = declinedManager.record({Id::Contract, int(Route::Decline)});
    Controller room(decline);
    check(room.phase() == Phase::Ready && !room.selected() && !room.current(), "Room not idle");
    reject([&] { (void)room.repeat(catalog); });
    reject([&] { (void)room.start(Other, catalog); });
    reject([&] { (void)room.start(Cut(99), catalog); });
    reject([&] { (void)room.start(shortCut, {}); });
    const std::array<std::string, 2> duplicate{"Asfalto", "Asfalto"};
    reject([&] { (void)room.start(longCut, duplicate); });
    const auto first = room.start(shortCut, catalog);
    check(room.phase() == Phase::Playing && room.selected() == shortCut && first == room.current(),
          "Short take did not start");
    reject([&] { (void)room.start(longCut, catalog); });
    reject([&] { (void)room.repeat({}); });
    check(room.current() == first, "Rejected restart replaced the live take");
    const auto restarted = room.repeat(catalog);
    check(restarted != first && restarted->cut == first->cut, "Restart reused a token");
    reject([&] { room.cancel(first); });
    room.cancel(restarted);
    check(room.phase() == Phase::Ready && !room.current() && !room.selected(), "Cancel retained take");
    reject([&] { room.cancel(restarted); });
    const auto full = room.start(longCut, catalog);
    check(full->music.id == "Asfalto" && room.exit() && !room.exit() && !room.current(),
          "Exit retained take");
    reject([&] { (void)room.start(shortCut, catalog); });
    reject([&] { (void)room.repeat(catalog); });
    check(std::ranges::equal(room.history().events(), decline.events()), "Exit affected the campaign");
}

void lifecycle() {
    const auto refusal = table().record({Id::Contract, int(Route::Decline)});
    Controller room(refusal);
    const auto take = room.start(shortCut, catalog);
    constexpr int eof = 36866; // Sound::duration truncates a fractional millisecond
    rhythm::Session game;
    const rhythm::Chart notes{{1000, 1, 450}};
    reject([&] { room.bind(take, game); });
    game.reset(notes, 2, 0, true);
    reject([&] { room.bind(take, game); });
    reject([&] { room.report(take, "Asfalto", game, eof, eof, false); });
    game.reset(notes, 2);
    reject([&] { room.report(take, "Asfalto", game, eof, eof, false); });
    room.bind(take, game);
    reject([&] { room.bind(take, game); });
    reject([&] { room.report(take, "Betim", game, eof, eof, false); });
    reject([&] { room.report(take, "Asfalto", game, 73333, 73333, false); });
    auto early = [&] { return room.report(take, "Asfalto", game, eof, eof, false); };
    check(!early(), "Waiting attack was ignored");
    game.step(1000, {false, true});
    check(!early(), "Active sustain was ignored");
    game.step(1450, {});
    check(!room.report(take, "Asfalto", game, eof - 1, eof, false) &&
              !room.report(take, "Asfalto", game, eof, eof, true),
          "Audio interruption or active playback became a completed take");
    check(room.report(take, "Asfalto", game, eof + 1, eof, false) && room.phase() == Phase::Finished &&
              room.selected() == shortCut && !room.current(),
          "Missing natural end");
    reject(early);
    const auto repeat = room.repeat(catalog);
    reject(early);
    game.reset(notes, 2);
    room.bind(repeat, game);
    game.step(eof, {});
    check(!game.failed && !game.hits && room.report(repeat, "Asfalto", game, eof, eof, false) &&
              room.phase() == Phase::Finished,
          "Created an approval threshold");
    check(room.back() && room.phase() == Phase::Ready, "Could not change version");

    const auto full = room.start(longCut, catalog);
    rhythm::Chart hard;
    for (int t = 1000; t < 4000; t += 200)
        hard.push_back({t, 0, 0});
    game.reset(hard, 2);
    room.bind(full, game);
    game.step(5000, {});
    check(game.failed && room.report(full, "Asfalto", game, 5000, 73333, true) &&
              room.phase() == Phase::Failed,
          "Failed take could not stop early");
    check(room.back() && room.back() && room.phase() == Phase::Exited && !room.back(),
          "Back did not close the selector");
    check(std::ranges::equal(room.history().events(), refusal.events()), "Result touched the campaign");
}
} // namespace

int main() {
    try {
        eligibility();
        lifecycle();
        std::cout << "Garage OK: full refusal, retries, song end, cancellation and exit\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
