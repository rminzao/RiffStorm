#pragma once
#include "../game/contract_set.h"
#include "betim_route.h"
#include <algorithm>
#include <string_view>

namespace betimui {
namespace set_ui {
// Titles are catalog text, not dialogue. Keep the artist role intact even
// when the title has an em dash. Leave room for two lines of wide glyphs.
inline std::string titleLine(std::string_view &text, bool last) {
    constexpr std::size_t columns = 27;
    std::size_t end = 0;
    for (std::size_t i = 0; i < columns && end < text.size(); ++i) {
        ++end;
        while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
            ++end;
    }
    if (end < text.size()) {
        const auto split = text.rfind(' ', end);
        if (split != text.npos && split >= end / 2)
            end = split;
    }
    std::string result(text.substr(0, end));
    text.remove_prefix(end);
    while (text.starts_with(' '))
        text.remove_prefix(1);
    if (last && !text.empty())
        result += "…";
    return result;
}
} // namespace set_ui

// Pass the UTF-8 title of tracks[played()] and the same live catalog as
// Controller::start. Back always leaves the rehearsal, including a lone
// exit row when the full set cannot be played.
[[nodiscard]] inline Panel contractSetPanel(const tour::setlist::Controller &show, std::string_view title,
                                            tour::setlist::Catalog playable) {
    using namespace tour::setlist;
    if (show.phase() != Phase::Ready)
        return {};

    const auto &program = show.set();
    const auto position = show.played();
    const auto &track = program.tracks.at(position);
    const auto band = show.history().visit().value();
    auto p = route::card(band.journey().chapter(), show.history().balance(), band.reputation());
    if (program.amplifier == Amplifier::House)
        p.amp = "AMPLIFICADOR DA CASA";
    p.title = position ? "ENTRE AS FAIXAS" : "ANTES DO SHOW";
    p.role = "FITA ISOLANTE   /   FAIXA " + std::to_string(position + 1) + "/" +
             std::to_string(program.tracks.size());
    switch (program.route) {
    case Route::BeloHorizonte:
        p.place = "BELO HORIZONTE   •   2006";
        p.context = "Duas faixas curtas, sem o solo comprido.";
        break;
    case Route::SeteLagoas:
        p.place = "SETE LAGOAS, MG   •   2006";
        p.context = track.cut == Cut::LongFullSolo ? "Agora é a versão longa com o solo inteiro."
                                                   : "O repertório inclui a versão com o solo inteiro.";
        break;
    case Route::Divinopolis:
        p.place = "DIVINÓPOLIS, MG   •   2006";
        p.context =
            position ? "O refrão da garagem abriu o festival." : "O refrão da garagem abre o festival.";
        break;
    case Route::Decline:
        return {};
    }

    const bool titled = title.find_first_not_of(" \t\r\n") != title.npos &&
                        title.find_first_of("\t\r\n\0", 0, 4) == title.npos;
    if (titled) {
        title.remove_prefix(title.find_first_not_of(' '));
        title = title.substr(0, title.find_last_not_of(' ') + 1);
        p.speech = set_ui::titleLine(title, false);
        p.continuation = set_ui::titleLine(title, true);
    } else {
        p.speech = "Título indisponível";
    }
    // The controller validates every ID, including prior and later songs.
    const auto missing = std::ranges::find_if(
        program.tracks, [&](const Track &entry) { return std::ranges::count(playable, entry.id) != 1; });
    int exitRow = 0;
    if (missing != program.tracks.end()) {
        p.detail = "Áudio indisponível ou duplicado na faixa " +
                   std::to_string(1 + (missing - program.tracks.begin())) + ".";
    } else if (!titled) {
        p.detail = "Confira o título da faixa antes de tocar.";
    } else {
        p.detail = position + 1 == program.tracks.size() ? "Complete esta faixa para encerrar o show."
                                                         : "Complete esta faixa para passar à próxima.";
        route::choice(p, 0, "INICIAR FAIXA");
        exitRow = 1;
    }
    route::choice(p, exitRow, "SAIR DO ENSAIO");
    p.buttons[exitRow].action = Command::Back;
    return p;
}
} // namespace betimui
