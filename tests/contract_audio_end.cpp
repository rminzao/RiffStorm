#include "base.h"
#include "../src/game/contract_arrangement.h"
#include "../src/input/lane_events.h"
#include <iostream>

namespace {
namespace edit = tour::arrangement;
constexpr auto cut = edit::bounds(edit::Route::BeloHorizonte, 1);
constexpr int level = 4;
constexpr int endMs = edit::milliseconds(cut.outputFrames());
// Last pick on Betim's Insano chart. The full map is verified separately.
constexpr Note last{33'750, 1, 0};
constexpr int deadline = last.t + rhythm::hitWindow(level, true);

// Reproduce elapsed audio callbacks without sleeping, opening the device
// or depending on the thread scheduler. Include the next frame at block edges.
void callbacks(Sound &player, int ms) {
    array<float, 512> out{};
    const int frames = (ms * edit::rate + 999) / 1000;
    for (int i = 0; i <= frames; i += 256)
        player.render(out.data(), 256);
}

void interruption(Sound &player, int offset) {
    const int position = last.t - 500 + offset;
    player.seek(position);
    player.run(true);
    const auto previous = player.snapshot();
    player.run(false);
    callbacks(player, 80);
    const auto paused = player.snapshot();
    check(previous.active && !previous.interrupted() && previous.now == position, "Leitura ativa perdida");
    check(!paused.active && paused.interrupted() && paused.now == previous.now &&
              paused.duration == previous.duration,
          "Pausa precoce confundida com fim natural");
    player.run(true);
    callbacks(player, 40);
    const auto resumed = player.snapshot();
    check(resumed.active && resumed.now >= position + 40 && !resumed.interrupted(), "Retomada congelada");
}

void crossEnd(Sound &player, int offset, bool press) {
    rhythm::Session game;
    game.reset({last}, level, 0, false, true);
    game.observe(true);
    game.hp = rules[level].penalty;
    input::LaneEvents lanes;
    player.seek(deadline + offset);
    player.run(true);
    const Sound::Snapshot frame = player.snapshot();
    check(frame.active && !frame.interrupted() && frame.now - offset == deadline, "Janela inicial");
    check(frame.duration == player.duration() && endMs - frame.now >= 40, "Intervalo de reprodução");

    // Freeze the main thread between sampling position and deciding whether
    // to settle the show. A second read of player.active() is already false.
    callbacks(player, endMs - frame.now);
    check(!player.active(), "Callback não atravessou o fim");
    lanes.advance(game, frame.now - offset, Uint32(frame.now), {}, {});
    check(frame.active && game.state.front() == 0 && !game.failed && game.events.empty(),
          "Encerramento antes do julgamento");

    const auto eof = player.snapshot();
    check(!eof.active && !eof.interrupted() && eof.now == endMs && eof.duration == frame.duration,
          "Fim natural inconsistente");
    rhythm::Keys buttons{};
    if (press) {
        // Event stamped at the inclusive edge, dispatched on the next update.
        buttons[last.l] = true;
        lanes.pending.push_back({Uint32(frame.now), buttons});
    }
    lanes.advance(game, eof.now - offset, Uint32(eof.now), {}, buttons);
    const auto result = press ? rhythm::Judgement::Assisted : rhythm::Judgement::Passed;
    const auto expected = rhythm::HitEvent{last.t, deadline + int(!press), result, 0};
    check(game.events.size() == 1 && game.events.front() == expected, "Último julgamento incorreto");
    check(game.failed == !press && game.mistakes == int(!press) && game.hits == int(press),
          "Sucesso ou falha na última vida");

    callbacks(player, 50);
    const auto again = player.snapshot();
    lanes.advance(game, again.now - offset, Uint32(again.now), {}, buttons);
    check(again.now == eof.now && !again.active && !again.interrupted() && game.events.size() == 1,
          "Julgamento duplicado depois do fim");
}

void run() {
    Sound player;
    player.set(vector<float>(size_t(cut.outputFrames()) * edit::stereo));
    for (int offset : {-300, 0, 300}) {
        interruption(player, offset);
        crossEnd(player, offset, false);
        crossEnd(player, offset, true);
    }
    player.run(false);
    player.seek(player.duration() - 2);
    check(player.snapshot().interrupted(), "Interrupção a dois milissegundos do fim");
    player.seek(player.duration() - 1);
    check(!player.snapshot().interrupted(), "Tolerância de um milissegundo perdida");
    check(player.id == 0, "O teste não precisa de dispositivo");
}
} // namespace

int main() {
    try {
        run();
        cout
            << "Audio snapshot OK: pause, resume, delayed last pick and missed last life at -300/0/+300 ms\n";
        return 0;
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
