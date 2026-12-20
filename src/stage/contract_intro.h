#pragma once
#include "../game/contract_set.h"
#include <algorithm>
#include <string_view>

namespace riffstorm::stage {
// One line for the current Ready card, before Controller::start. The host
// owns its display time. A stale catalog selection never speaks for a song.
[[nodiscard]] inline std::string_view contractIntro(const tour::setlist::Controller &show,
                                                    std::string_view id, std::string_view title,
                                                    tour::setlist::Catalog playable) {
    using namespace tour::setlist;
    if (show.phase() != Phase::Ready || title.find_first_not_of(" \t\r\n") == title.npos ||
        title.find_first_of("\t\r\n\0", 0, 4) != title.npos)
        return {};

    const auto &program = show.set();
    const auto position = show.played();
    const auto &song = program.tracks.at(position);
    if (song.id != id)
        return {};
    for (const auto &track : program.tracks)
        if (std::ranges::count(playable, track.id) != 1)
            return {};

    // The controller has validated both short cuts in BH and the festival
    // opener. Never announce a full solo over a different cut in Sete.
    switch (program.route) {
    case Route::BeloHorizonte:
        return position ? "É a saideira, BH, bate palma com a Nina!"
                        : "BH, aqui é a Fita Isolante direto de Contagem!";
    case Route::Divinopolis:
        if (position == 0)
            return "Divinópolis, grita o refrão da garagem com a gente!";
        break;
    case Route::SeteLagoas:
        if (song.cut == Cut::LongFullSolo &&
            std::ranges::find(program.tracks, Cut::LongFullSolo, &Track::cut)->id == id)
            return "Sete Lagoas, hoje o solo vai até o fim, porra!";
        break;
    case Route::Decline:
        break;
    }
    return {};
}
} // namespace riffstorm::stage
