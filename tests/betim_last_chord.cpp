// Probe the real stage's draw requests. No renderer, audio device or input.
#include "ui.h"
#include "../src/ui/betim_count.h"
#include <iostream>

namespace {
struct FrameProbe {
    int lead = -1, bass = -1, drums = -1, layers = 0, effects = 0;
    float leadY = 0;
    bool operator==(const FrameProbe &) const = default;
};
FrameProbe probe;
int samples;
} // namespace

namespace show {
constexpr auto blit = [](SDL_Texture *, float x = 0, float y = 0, float w = 0, float h = 0,
                         const SDL_Rect *src = nullptr) {
    if (!src) {
        ++probe.layers;
        return;
    }
    int cell = -1;
    for (int i = 0; i < 8; ++i)
        if (src->x == (i % 4) * 1774 / 4 && src->y == (i / 4) * 887 / 2 && src->w == 443 && src->h == 443)
            cell = i;
    check(cell >= 0 && w == h, "Invalid atlas crop");
    if (x == 72 && w == 545) {
        check(y >= 137 && y <= 143, "Guitar moved out of bounds");
        probe.lead = cell;
        probe.leadY = y;
    } else if (x == 1053 && w == 531)
        probe.bass = cell;
    else if (x == 611 && w == 378)
        probe.drums = cell;
    else
        throw runtime_error("Changed stage geometry");
};
constexpr auto effect = [](auto...) { ++probe.effects; };
constexpr auto glow = effect, stroke = effect, oval = effect, SDL_RenderGeometry = effect;
} // namespace show

#include "../src/ui/palco.h"

namespace {
namespace sc = riffstorm::stage::betim;
FrameProbe sample(const Song &song, int ms, bool power, const sc::Sequence *scene = nullptr) {
    probe = {};
    const auto signal = betimui::stagePresentation(scene, show::animated);
    if (scene)
        show::draw(ms, song, power, signal.drumRest, signal.lastChordMs);
    else
        show::draw(ms, song, power);
    ++samples;
    return probe;
}

sc::Sequence career(int guitar) {
    sc::Sequence scene({sc::Mode::Career, sc::Arrival::BetoLoan, guitar});
    check(scene.skip() && scene.choose(guitar == 1 ? sc::Reply::Promise : sc::Reply::InviteLia) &&
              scene.skip() && scene.start() && scene.track(1000),
          "Career entry");
    const auto count = betimui::stagePresentation(&scene, true);
    check(count.drumRest && !count.showDuelHud && count.lastChordMs == -1, "Third beat changed");
    return scene;
}

void finish(const Song &song, int guitar, sc::Result result, bool power) {
    auto scene = career(guitar);
    for (int ms : {79879, 79880, 79999, 80000, 80124, 80125, 80249, 80250, 80500, 81000, 81999, 82000}) {
        check(scene.track(ms, ms < 80000 ? sc::Result::Playing : result), "Career clock");
        const auto signal = betimui::stagePresentation(&scene, true);
        const bool tail = ms >= 80000 && ms < 82000 && result != sc::Result::Tie;
        check(signal.showDuelHud && !signal.drumRest && signal.lastChordMs == (tail ? ms - 80000 : -1),
              "Wrong tail window");
        auto original = sample(song, ms, power);
        const auto actual = sample(song, ms, power, &scene);
        if (tail) {
            original.lead = ms < 80125 ? 1 : ms < 80250 ? 2 : 3;
            if (ms >= 80250)
                original.leadY = 140;
            scene.pause(true);
            check(!scene.track(82000) && sample(song, ms, power, &scene) == actual, "Paused pose drifted");
            scene.pause(false);
        }
        check(actual == original, "Wrong pose or changed another performer");
        show::animated = false;
        check(sample(song, ms, power, &scene) == FrameProbe{.layers = 1} &&
                  betimui::stagePresentation(&scene, false).lastChordMs == -1,
              "F8 restarted the gesture");
        show::animated = true;
    }
}
} // namespace

int main() try {
    Song song;
    song.dir = L"Betim";
    song.bpm = 120;
    for (int guitar : {1, 2})
        for (bool power : {false, true})
            for (auto result : {sc::Result::Win, sc::Result::Loss, sc::Result::Tie})
                finish(song, guitar, result, power);

    auto early = career(1);
    sc::Sequence free;
    sc::Sequence rematch({sc::Mode::Rematch, sc::Arrival::Van, 2, false, sc::Saturday::Band});
    check(early.track(79999, sc::Result::Loss) && free.track(80500, sc::Result::Win) && rematch.skip() &&
              rematch.start() && rematch.track(80500, sc::Result::Win),
          "Excluded endings");
    for (auto *scene : {&early, &free, &rematch})
        check(sample(song, 80500, false, scene) == sample(song, 80500, false), "Unrelated tail changed");

    auto skipped = career(2);
    check(skipped.track(81999, sc::Result::Win) && sample(song, 81999, false, &skipped).lead == 3,
          "Seek repeated the downstroke");
    check(skipped.track(82000) && skipped.choose(sc::Saturday::Jo), "Slot decision blocked");
    song.dir = L"Asfalto";
    song.bpm = 144;
    for (int ms : {0, 1000, 3500, 72000})
        check(sample(song, ms, false, &skipped) == sample(song, ms, false), "Opening show changed");
    std::cout << "Betim final chord: " << samples << " stage probes, no renderer\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
