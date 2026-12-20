// Compile the real stage against the client declarations. Observe only its
// draw requests. No texture, renderer, audio device or window is created.
#include "ui.h"
#include "../src/stage/betim_sequence.h"
#include <iostream>

namespace {
struct Sample {
    int lead = -1, bass = -1, drums = -1;
    int layers = 0, effects = 0;
    bool operator==(const Sample &) const = default;
};
Sample observed;
int passes = 0;
} // namespace

namespace show {
// Local probes shadow the renderer at the stage boundary. The actual
// choreography, atlas coordinates and static-stage branch are exercised.
constexpr auto blit = [](SDL_Texture *, float x = 0, float = 0, float = 0, float = 0,
                         const SDL_Rect *src = nullptr) {
    if (!src) {
        ++observed.layers;
        return;
    }
    int cell = -1;
    for (int i = 0; i < 8; ++i)
        if (src->x == (i % 4) * 1774 / 4 && src->y == (i / 4) * 887 / 2 && src->w == 443 && src->h == 443)
            cell = i;
    check(cell >= 0, "Invalid drum atlas coordinates");
    if (x == 611)
        observed.drums = cell;
    else if (x == 72)
        observed.lead = cell;
    else if (x == 1053)
        observed.bass = cell;
    else
        throw runtime_error("Unexpected musician position");
};
constexpr auto effect = [](auto...) { ++observed.effects; };
constexpr auto glow = effect, stroke = effect, oval = effect, SDL_RenderGeometry = effect;
} // namespace show
#include "palco.h"

namespace {
namespace sc = riffstorm::stage::betim;
Sample sample(const Song &song, int ms, bool power, optional<bool> rest) {
    observed = {};
    if (rest)
        show::draw(ms, song, power, *rest);
    else
        show::draw(ms, song, power);
    ++passes;
    return observed;
}

bool signal(const sc::Sequence &take) {
    return take.route().mode == sc::Mode::Career && take.playing() && take.frame().count == sc::Count::Rest;
}

void entrance(const Song &song, sc::Reply reply, bool skip, bool power) {
    sc::Sequence take({sc::Mode::Career, sc::Arrival::BetoLoan, 2, true});
    check(!signal(take) && (skip ? take.skip() : take.scene(13000)) && !take.start(), "Dressing room");
    check(take.choose(reply) && (skip ? take.skip() : take.scene(13000)) && !signal(take) && take.start(),
          "Stage entrance");
    const auto start = take;
    for (int ms : {0, 500, 999, 1000, 1125, 1250, 1375, 1499, 1500, 1999, 2000}) {
        check(take.track(ms), "Audio position");
        const bool rest = ms >= 1000 && ms < 1500;
        check(signal(take) == rest, "Wrong suspension interval");
        auto expected = sample(song, ms, power, nullopt);
        check(expected.lead >= 0 && expected.bass >= 0 && expected.drums >= 0 && expected.layers == 2 &&
                  expected.effects > 0,
              "Missing animated layer");
        if (rest)
            expected.drums = 6;
        const auto got = sample(song, ms, power, signal(take));
        check(got == expected, "Changed another musician, light count or layer");
        if (ms == 999)
            check(got.drums == 2, "Rest started before three");
        if (ms == 1500)
            check(got.drums == 1, "Four did not resume the stroke");
        if (ms == 1250) {
            take.pause(true);
            check(!take.skip() && !take.track(1500) && take.songMs() == ms &&
                      sample(song, take.songMs(), power, signal(take)) == got,
                  "Pause lost the raised sticks");
            take.pause(false);
        }
        show::animated = false;
        const Sample still{.layers = 1};
        check(sample(song, ms, power, signal(take)) == still, "Static stage started moving");
        show::animated = true;
    }
    // Large frame steps may completely skip the rest. No render timer can
    // carry the suspension into the next attack or into a fresh replay.
    take = start;
    check(take.track(999) && take.track(1500) && sample(song, 1500, power, signal(take)).drums == 1,
          "Skipped rest delayed four");
    take = start;
    check(take.track(1000) && sample(song, 1000, power, signal(take)).drums == 6, "Replay at three");
    take = start;
    check(!signal(take) && sample(song, 0, power, signal(take)).drums == 4, "Stale suspension");
}

void ordinary(Song song) {
    sc::Sequence free;
    check(free.track(1000) && free.frame().count == sc::Count::Rest && !signal(free), "Free-play opt-in");
    check(sample(song, 1000, false, signal(free)).drums == 2, "Free-play drum changed");
    for (int tick = 0; tick < 64; ++tick) {
        const int ms = tick * 125;
        const auto original = show::choreography(tick * .25f, false, false);
        const auto current = sample(song, ms, false, nullopt);
        check(current == sample(song, ms, false, false) && current.lead == original.lead &&
                  current.bass == original.bass && current.drums == original.drums,
              "Editor/default argument");
    }
    song.dir = L"Asfalto";
    song.bpm = 144;
    for (int ms : {0, 999, 1000, 1499, 1500, 72000})
        check(sample(song, ms, false, nullopt) == sample(song, ms, false, true),
              "Asfalto count-in or finale changed");
}
} // namespace

int main() try {
    Song song;
    song.dir = L"Betim";
    song.bpm = 120;
    for (auto reply : {sc::Reply::Promise, sc::Reply::InviteLia})
        for (bool skip : {false, true})
            for (bool power : {false, true})
                entrance(song, reply, skip, power);
    ordinary(song);
    std::cout << "Betim rest: " << passes << " stage probes, no renderer\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
