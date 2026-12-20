#include "base.h"
#include "contract_keys.h"
#include "../src/career/betim_recap.h"
#include "../src/game/garage_take.h"
#include "../src/input/lane_events.h"
#include <iostream>

namespace {
using namespace tour::garage;
using enum Cut;
using rhythm::Session;
using Snapshot = Sound::Snapshot;
constexpr auto shortCut = ShortNoLongSolo, fullCut = LongFullSolo;
const array<string, 1> catalog{"Asfalto"};

History refusal() {
    using namespace career;
    using namespace career::betim;
    using enum v1::Event;
    constexpr array<itinerary::Record, 3> seed{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(seed);
    const auto visit = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(Reply::PromiseSaturday)
                           .duel(Result::Won, Slot::Sunday)
                           .finishOpening()
                           .leave(Exit::Radio);
    return recap::evidence(plan, visit).record({events::Id::Contract, int(booking::Route::Decline)});
}

void rejected(auto action) {
    try {
        action();
    } catch (const invalid_argument &) {
        return;
    }
    throw runtime_error("Uma tomada inválida foi aceita.");
}

// Snapshot uses a rounded cursor and a truncated buffer duration. Drive
// those values directly, with no playback device or wall-clock sleeps.
Snapshot endOf(Cut cut) {
    const auto frames = bounds(cut).outputFrames();
    return {tour::arrangement::milliseconds(frames), int(frames * 2 / 88.2), false};
}

Chart finalGroup(Cut cut) {
    return cut == shortCut ? Chart{{36250, 2, 312}} : Chart{{70000, 0, 1975}, {70000, 2, 1975}};
}

bool report(Controller &room, const Attempt &take, const Session &game, Snapshot clock) {
    return room.report(take, "Asfalto", game, clock.now, clock.duration, clock.active);
}

void boundary(Cut cut) {
    Controller room(refusal());
    const auto take = room.start(cut, catalog);
    const auto eof = endOf(cut);
    Session game;
    game.reset(finalGroup(cut), 2, 0, false, true);
    room.bind(take, game);
    const Snapshot early{1234, eof.duration, false};
    check(early.interrupted() && !report(room, take, game, early) && !game.failed,
          "Pausa precoce virou resultado");
    contracttest::perform(game);
    for (int remaining : {2, 1}) {
        const Snapshot stop{eof.duration - remaining, eof.duration, false};
        check(stop.interrupted() == (remaining > 1), "Tolerância do relógio alterada");
        check(!report(room, take, game, stop) && room.current() == take,
              "A última nota encerrou uma tomada interrompida");
    }
    check(!eof.interrupted() && report(room, take, game, eof) && room.phase() == Phase::Finished,
          "O fim natural não encerrou a fita");
    rejected([&] { report(room, take, game, eof); });
}

void interruptionAndRestart() {
    Controller room(refusal());
    const auto first = room.start(shortCut, catalog);
    Session game;
    game.reset(finalGroup(shortCut), 2);
    room.bind(first, game);
    const auto eof = endOf(shortCut);
    const Snapshot stopped{eof.duration - 1, eof.duration, false};
    check(!report(room, first, game, stopped), "Falta de julgamento virou vitória");
    room.cancel(first);
    rejected([&] { (void)room.start(fullCut, {}); });
    check(room.phase() == Phase::Ready && !room.current(), "Erro na troca bloqueou a seleção");

    const auto other = room.start(fullCut, catalog);
    rejected([&] { report(room, first, game, eof); });
    rejected([&] { room.bind(other, game); });
    game.reset(finalGroup(fullCut), 2);
    room.bind(other, game);
    rejected([&] { report(room, other, game, eof); });
    game.reset(finalGroup(fullCut), 2, 0, true, true);
    rejected([&] { report(room, other, game, endOf(fullCut)); });
    // A missing file discovered before begin() does not create a token.
    // Cancel the current one so the player can leave or restore the file.
    rejected([&] { (void)room.repeat({}); });
    check(room.current() == other, "A recarga perdida trocou a tomada");
    room.cancel(other);
    const auto restored = room.start(shortCut, catalog);
    const auto repeat = room.repeat(catalog);
    rejected([&] { room.cancel(restored); });
    room.cancel(repeat);
    rejected([&] { report(room, repeat, game, eof); });
    check(!room.current() && !room.selected() && room.back() && room.phase() == Phase::Exited,
          "Não foi possível sair após cancelar a repetição");
}

void delayedFrame(Cut cut, int offset) {
    Controller room(refusal());
    const auto take = room.start(cut, catalog);
    Session game;
    game.reset(finalGroup(cut), 2, 0, false, true);
    room.bind(take, game);
    const auto eof = endOf(cut);
    const int stamp = game.notes.front().t + offset;
    const Snapshot active{stamp - 1, eof.duration, true};
    input::LaneEvents lanes;
    lanes.advance(game, active.now - offset, Uint32(active.now), {}, {});
    check(!report(room, take, game, active), "O quadro anterior encerrou a música");
    rhythm::Keys keys{};
    for (const auto &note : game.notes)
        keys[note.l] = true;
    lanes.pending.push_back({Uint32(stamp), keys});
    lanes.pending.push_back({Uint32(stamp + game.notes.front().d), {}});
    lanes.advance(game, eof.now - offset, Uint32(eof.now), {}, {});
    check(game.pct() == 100 && !game.mistakes && !game.broken && !report(room, take, game, active) &&
              report(room, take, game, eof),
          "O último lote perdeu o acorde ou a sustentação");
}

// The old take pointer and the old judge are independent stale inputs.
// Also reject a copy of the current judge, even with the same generation.
void previousSession(Cut from, Cut to) {
    Controller room(refusal());
    const auto prior = room.start(from, catalog);
    Session previous;
    previous.reset(finalGroup(from), 2);
    room.bind(prior, previous);
    contracttest::perform(previous);
    room.cancel(prior);
    const auto fresh = room.start(to, catalog);
    Session current;
    current.reset(finalGroup(to), 2);
    rejected([&] { room.bind(prior, current); });
    rejected([&] { room.bind(fresh, previous); });
    rejected([&] { report(room, fresh, current, endOf(to)); });
    room.bind(fresh, current);
    rejected([&] { room.bind(fresh, current); });
    rejected([&] { report(room, prior, previous, endOf(from)); });
    rejected([&] { report(room, fresh, previous, endOf(to)); });
    auto copy = current;
    contracttest::perform(copy);
    rejected([&] { report(room, fresh, copy, endOf(to)); });
    check(room.current() == fresh && !report(room, fresh, current, endOf(to)),
          "Uma sessão de fora terminou a tomada");
    contracttest::perform(current);
    check(report(room, fresh, current, endOf(to)), "A tomada válida se perdeu");
}

void sameRound(Cut cut) {
    Controller room(refusal());
    auto token = room.start(cut, catalog);
    Session game;
    const auto eof = endOf(cut);
    game.reset(finalGroup(cut), 2, 0, true);
    rejected([&] { room.bind(token, game); });
    game.reset(finalGroup(cut), 2);
    contracttest::perform(game);
    rejected([&] { room.bind(token, game); });
    game.reset(finalGroup(cut), 2);
    room.bind(token, game);

    // Even without an input, a restart must reset the round.
    token = room.repeat(catalog);
    rejected([&] { room.bind(token, game); });
    game.reset(finalGroup(cut), 2);
    room.bind(token, game);
    const auto generation = game.generation();
    game.reset(finalGroup(cut), 2);
    check(game.generation() != generation, "Reset preservou a geração");
    contracttest::perform(game);
    rejected([&] { report(room, token, game, eof); });
    rejected([&] { room.bind(token, game); });

    // A new attempt recovers from a reset without disturbing the room.
    token = room.repeat(catalog);
    game.reset(finalGroup(cut), 2);
    room.bind(token, game);
    contracttest::perform(game);
    check(report(room, token, game, eof), "Falha ao repetir no mesmo endereço");
}
} // namespace

int main() {
    try {
        for (auto cut : {shortCut, fullCut}) {
            boundary(cut);
            sameRound(cut);
            for (auto next : {shortCut, fullCut})
                previousSession(cut, next);
            for (int offset : {-300, 0, 300})
                delayedFrame(cut, offset);
        }
        interruptionAndRestart();
        cout << "Garage edges OK: 4 stale session pairs rejected, same-round resets, practice, "
                "interruptions, retries and 6 delayed frames\n";
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
