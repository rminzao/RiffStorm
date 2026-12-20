#pragma once
#include "../game/garage_take.h"
#include <string>
#include <string_view>

namespace betimui {
struct GarageRecording {
    // Above the bassist, between the right edge of the drums and the logo.
    static constexpr int left = 1010, top = 14, width = 246, height = 64;
    std::string_view heading, version;
    bool visible() const { return !heading.empty(); }
    bool operator==(const GarageRecording &) const = default;
};

// Pass the attempt retained after bind(), not a pending load. Read the
// playback snapshot before applying offsets, as for Controller::report().
[[nodiscard]] inline GarageRecording garageRecording(const tour::garage::Controller &room,
                                                     const tour::garage::Attempt &boundTake,
                                                     const rhythm::Session &game, const auto &audio,
                                                     bool paused) {
    using namespace tour::garage;
    if (paused || !audio.active || audio.now < 0 || audio.now >= audio.duration || game.practice ||
        game.failed || game.notes.empty() || room.phase() != Phase::Playing || !boundTake ||
        boundTake != room.current())
        return {};

    // The two edits share the same song ID. A stale audio buffer can still
    // belong to the other edit even when its title matches.
    const auto source = bounds(boundTake->cut);
    const int frames = source.outputFrames();
    const int floorMs = int(std::int64_t{frames} * 1000 / tour::arrangement::rate);
    if (boundTake->music.id != source.id ||
        (audio.duration != floorMs && audio.duration != tour::arrangement::milliseconds(frames)))
        return {};
    return {"ENSAIO   /   CONTAGEM", boundTake->cut == Cut::LongFullSolo ? "COM SOLO" : "CURTA"};
}

inline void drawGarageRecording(const GarageRecording &cue) {
    if (!cue.visible())
        return;
    constexpr int x = GarageRecording::left, y = GarageRecording::top, w = GarageRecording::width;
    box(x, y, w, GarageRecording::height, alpha(black, 232));
    txt(std::string(cue.heading), x + w / 2, y + 18, 22, cyan, true, w - 20);
    small(std::string(cue.version), x + w / 2, y + 47, 17, white, true, w - 20);
}
} // namespace betimui
