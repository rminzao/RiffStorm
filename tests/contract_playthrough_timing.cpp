#include "base.h"
#include "../src/game/contract_arrangement.h"
#include "../src/input/lane_events.h"
#include <iostream>

namespace {
namespace edit = tour::arrangement;
using edit::Route;
using rhythm::Judgement;
using rhythm::Keys;
using rhythm::Session;

struct Track {
    Route city;
    size_t index;
};
constexpr Track setlist[]{
    {Route::BeloHorizonte, 0}, {Route::BeloHorizonte, 1}, {Route::Divinopolis, 0}, {Route::SeteLagoas, 0}};

// Advance the real chart only up to the first legal press of the last
// attack. A previous sustain can still be sounding at the early edge.
Session beforeLast(const Chart &notes, int level, bool assist) {
    Session game;
    game.reset(notes, level, 0, false, assist);
    const int start = notes.back().t;
    const int before = start - game.window() - 1;
    array<int, rhythm::laneCount> release{};
    auto held = [&](int t) {
        Keys keys{};
        for (int lane = 0; lane < rhythm::laneCount; ++lane)
            keys[lane] = release[lane] > t;
        return keys;
    };
    size_t i = 0;
    while (notes[i].t < start) {
        const int t = notes[i].t;
        check(t < before, "Ataque anterior na borda da última nota");
        auto keys = held(t - 1);
        game.step(t - 1, keys);
        do {
            const auto &note = notes[i++];
            keys[note.l] = true;
            release[note.l] = note.t + note.d;
        } while (notes[i].t == t);
        game.step(t, keys);
    }
    // A repeated colour in Asfalto can be released within the tail grace,
    // even when the next chord is taken on the very first assisted tick.
    auto keys = held(before);
    for (size_t j = i; j < notes.size(); ++j)
        keys[notes[j].l] = false;
    game.step(before, keys);
    check(!game.failed && !game.mistakes && !game.broken && game.hits == int(i), "Preparação da última nota");
    game.observe(true);
    return game;
}

enum class Press { Early, Late, Missing, Partial, Outside };

// Use the host's timestamp reconstruction. A single update can contain
// the first finger at the deadline and the rest of the chord 70 ms later.
void playLast(Session game, int offset, int now, Press press) {
    input::LaneEvents input;
    const int first = game.hits;
    const int size = int(game.notes.size());
    const int stamp = game.notes.back().t;
    const int late = stamp + game.window();
    const bool chord = size - first > 1;
    const bool hit = press == Press::Early || press == Press::Late;
    const int entry = press == Press::Early ? stamp - game.window() : late + (press == Press::Outside);
    Keys held = game.held;
    auto down = [&](int i, int at) {
        check(at + offset <= now, "Show encerrado antes de um evento válido no último grupo");
        const int lane = game.notes[i].l;
        check(!held[lane], "Último botão ainda ocupado");
        held[lane] = true;
        input.pending.push_back({Uint32(at + offset), held});
    };
    if (press == Press::Missing) {
        // If the last error would lose the show, reporting it as completed
        // before expiry would also unlock a payment incorrectly.
        game.hp = rules[game.level].penalty;
    } else {
        down(first, entry);
        if (hit)
            for (int i = first + 1; i < size; ++i)
                down(i, entry + (press == Press::Late ? rhythm::chordGraceMs : 0));
    }
    input.advance(game, now - offset, Uint32(now), held, {});
    check(input.pending.empty() && std::ranges::count(game.state, 0) == 0,
          "Ficou nota pendente no resultado");
    if (hit) {
        check(!game.failed && !game.mistakes && !game.broken && game.hits == size && game.pct() == 100,
              "Acerto no limite não entrou");
        check(game.events.size() == size_t(size - first), "Julgamento duplicado ou ausente");
        for (int i = first; i < size; ++i) {
            const int time = entry + (i > first && press == Press::Late ? rhythm::chordGraceMs : 0);
            const auto result = game.assist ? Judgement::Assisted : Judgement::Good;
            check(game.events[i - first] == rhythm::HitEvent{stamp, time, result, i},
                  "Tempo ou classificação incorretos no fim");
        }
        for (int end : game.end)
            check(end < 0, "Sustentação não pontuada antes do resultado");
        const int score = game.score;
        game.step(now - offset + 1000, {});
        check(game.score == score && !game.broken && !game.mistakes, "Placar mudou depois do resultado");
    } else {
        const bool partial = press == Press::Partial;
        const int expired = late + 1 + (partial && chord ? rhythm::chordGraceMs : 0);
        check(game.mistakes == 1 && game.hits == first + int(partial) && game.pct() < 100,
              "Última falha ausente ou duplicada");
        check(game.events.back() == rhythm::HitEvent{stamp, expired, Judgement::Passed, first},
              "Expiração fora da janela");
        check(game.failed == (press == Press::Missing), "Resultado antecipado com a última vida");
    }
}

void verify(const fs::path &root, Track track, int level) {
    const auto cut = edit::bounds(track.city, track.index);
    Song source;
    source.dir = root / cut.id;
    const Chart notes = edit::trim(track.city, track.index, source.load(level, true));
    // Mirror Sound::now() at the last PCM frame without opening a device.
    // Also cover one 30 Hz frame between sampling the clock and detecting EOF.
    const int end = int(round(cut.outputFrames() / 44.1));
    const int duration = int(cut.outputFrames() * edit::stereo / 88.2);
    check(end == edit::milliseconds(cut.outputFrames()) && end - duration >= 0 && end - duration <= 1,
          "Relógio de reprodução divergente da duração");
    const int naturalEnd = edit::milliseconds(cut.musicFrames());
    check(end >= naturalEnd, "O fim do relógio cortou a música");
    for (bool assist : {false, true}) {
        const Session ready = beforeLast(notes, level, assist);
        const bool chord = ready.hits + 1 < int(notes.size());
        const int deadline = notes.back().t + ready.window() + (chord ? rhythm::chordGraceMs : 0);
        if (assist)
            cout << cut.id << " " << diffFile[level] << " music " << naturalEnd << " ms, attack "
                 << notes.back().t << ", last miss " << deadline + 1 << ", EOF margin (+300) "
                 << end - 300 - (deadline + 1) << " ms\n";
        for (int offset = -300; offset <= 300; offset += 5) {
            for (int now : {end, end - 33}) {
                for (auto press : {Press::Early, Press::Late, Press::Missing, Press::Outside})
                    playLast(ready, offset, now, press);
                if (chord)
                    playLast(ready, offset, now, Press::Partial);
            }
        }
    }
}

void run(const fs::path &root) {
    for (auto track : setlist)
        for (int level = 0; level < levels; ++level)
            try {
                verify(root, track, level);
            } catch (const exception &) {
                cerr << edit::bounds(track.city, track.index).id << ", " << diffFile[level] << ", "
                     << edit::bounds(track.city, track.index).outputFrames() << " frames\n";
                throw;
            }
    cout << "Contract timing OK: 20 charts, 121 offsets, assist on/off, EOF and one frame early\n";
}
} // namespace

int wmain(int argc, wchar_t *argv[]) {
    try {
        check(argc == 2, "Usage: contract_playthrough_timing <Musicas>");
        run(argv[1]);
        return 0;
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
