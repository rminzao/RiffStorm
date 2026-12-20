#pragma once
#include "../stage/contract_intro.h"
#include "contract_set.h"

namespace betimui {
// The catalog key and display title come from the same entry. Never put a
// stale title over a different track, even if that track is also playable.
[[nodiscard]] inline Panel contractIntroPanel(const tour::setlist::Controller &show, std::string_view id,
                                              std::string_view title, tour::setlist::Catalog playable) {
    if (show.phase() != tour::setlist::Phase::Ready)
        return {};
    if (show.set().tracks.at(show.played()).id != id)
        title = {};
    auto card = contractSetPanel(show, title, playable);
    // The second title row is optional. The catalog title, availability
    // message, arrangement and instructions always take precedence.
    if (card.count() == 2 && card.continuation.empty()) {
        if (auto line = riffstorm::stage::contractIntro(show, id, title, playable); !line.empty())
            card.continuation = "“" + std::string(line) + "”";
    }
    return card;
}
} // namespace betimui
