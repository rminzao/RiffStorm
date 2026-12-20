#pragma once
#include "../game/contract_set.h"
#include <string>

namespace betimui {
// Read on the Results screen only, while the host still owns this attempt.
// The host sets failed on elimination OR interrupted playback. Only a real
// end of track may pass false. Confirming this result is a separate action.
[[nodiscard]] inline std::string contractResult(const tour::setlist::Controller &show, bool failed) {
    using namespace tour::setlist;
    if (show.phase() != Phase::Playing)
        return {};
    const auto position = show.played() + 1;
    const auto count = show.set().tracks.size();
    if (failed)
        return "Tente outra vez na faixa " + std::to_string(position) + " de " + std::to_string(count) + ".";
    if (position == count)
        return "Repertório concluído — confira o acerto do show.";
    if (show.set().route == Route::BeloHorizonte)
        return "Intervalo em BH antes da segunda faixa.";
    return "A próxima é a faixa " + std::to_string(position + 1) + " de " + std::to_string(count) + ".";
}
} // namespace betimui
