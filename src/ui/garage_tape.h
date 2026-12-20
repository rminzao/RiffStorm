#pragma once
#include "../game/garage_take.h"
#include "../stage/garage_tape.h"
#include "betim_route.h"

namespace betimui {
// Look up the row only after checking for the Back action. A missing
// recording replaces both play options with a single exit in row zero.
[[nodiscard]] constexpr tour::setlist::Cut garageTapeCut(int row) {
    using enum tour::setlist::Cut;
    return row == 0 ? ShortNoLongSolo : row == 1 ? LongFullSolo : Other;
}

namespace tape_ui {
inline std::string duration(tour::setlist::Cut cut) {
    const auto frames = tour::garage::bounds(cut).outputFrames();
    const auto seconds = (tour::arrangement::milliseconds(frames) + 500) / 1000;
    std::string text = "   /   CERCA DE ";
    if (seconds >= 60)
        text += std::to_string(seconds / 60) + " MIN ";
    return text + std::to_string(seconds % 60) + " S";
}
} // namespace tape_ui

[[nodiscard]] inline Panel garageTapePanel(const tour::garage::Controller &room,
                                           tour::setlist::Catalog playable, int cursor = 0) {
    if (room.phase() != tour::garage::Phase::Ready)
        return {};
    const auto &history = room.history();
    const auto scene = riffstorm::stage::betim::tape::prepare(history);
    if (!scene.visible())
        return {};

    const auto band = history.visit().value();
    auto p = route::card(band.journey().chapter(), history.balance(), band.reputation());
    p.place = "CONTAGEM, MG   •   2006";
    p.title = "ASFALTO   /   ENSAIO";
    p.context = scene.terms;
    p.detail = "Fita sem envio. Aprovação em Sabará pendente.";
    const auto matches = std::ranges::count(playable, scene.title);
    if (matches != 1) {
        p.amp = "ENSAIO INDISPONÍVEL";
        p.role = "FITA ISOLANTE   /   GARAGEM";
        p.speech =
            matches ? "Asfalto aparece mais de uma vez no catálogo." : "Áudio de Asfalto indisponível.";
        p.continuation = "A fita continua na garagem de Contagem.";
        route::choice(p, 0, "SAIR DO ENSAIO");
        p.buttons[0].action = Command::Back;
        return p;
    }

    const auto line = scene.take(garageTapeCut(cursor == 1 ? 1 : 0));
    p.role = scene.prompt.role;
    p.speech = line.speech;
    p.continuation = line.continuation;
    p.amp = "ENSAIO LOCAL   /   PODE REPETIR";
    route::choice(p, 0, "CURTA SEM SOLO" + tape_ui::duration(garageTapeCut(0)));
    route::choice(p, 1, "INTEGRAL COM SOLO" + tape_ui::duration(garageTapeCut(1)));
    return p;
}
} // namespace betimui
