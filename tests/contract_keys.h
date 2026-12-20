#pragma once
#include "../src/rhythm/session.h"
#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>

namespace contracttest {
// Use the portable, non-virtual Session::step even for the host's Round.
// Round::step would play a whole song's feedback in a single video frame.
inline void perform(rhythm::Session &game) {
    using rhythm::Technique;
    const auto &notes = game.notes;
    if (notes.empty() || game.failed || game.hits || game.mistakes)
        throw std::runtime_error("A simulação requer uma nova partida com notas.");

    constexpr int never = std::numeric_limits<int>::max();
    std::array<int, rhythm::laneCount> release;
    release.fill(never);
    rhythm::Keys keys{};
    auto releaseThrough = [&](int until) {
        for (;;) {
            const int at = *std::min_element(release.begin(), release.end());
            if (at == never || at > until)
                return;
            for (int lane = 0; lane < rhythm::laneCount; ++lane)
                if (release[lane] == at) {
                    keys[lane] = false;
                    release[lane] = never;
                }
            game.step(at, keys);
        }
    };

    game.step(notes.front().t - 1, keys);
    for (std::size_t i = 0; i < notes.size();) {
        const int at = notes[i].t;
        releaseThrough(at);
        if (notes[i].technique == Technique::Pick) {
            do {
                const auto &note = notes[i++];
                if (keys[note.l])
                    throw std::runtime_error("Outra nota ocupa esse botão.");
                keys[note.l] = true;
                if (note.d)
                    release[note.l] = at + note.d;
            } while (i < notes.size() && notes[i].t == at);
        } else {
            // The lower fret stays pressed. A pull-off is just a release.
            if (!i || !rhythm::moveFinger(keys, notes[i - 1], notes[i]))
                throw std::runtime_error("Movimento de ligado inválido.");
            ++i;
        }

        const auto result = game.step(at, keys);
        if (result.last != rhythm::Judgement::Perfect || game.hits != int(i))
            throw std::runtime_error("Ataque perdido na simulação do contrato.");
        if (i == notes.size() || notes[i].technique == Technique::Pick) {
            // Release taps after a short press, respecting even a repeated
            // note on the same button. Sustains keep their own end times.
            const int up = i == notes.size() ? at + 40 : std::min(at + 40, notes[i].t);
            for (int lane = 0; lane < rhythm::laneCount; ++lane)
                if (keys[lane] && release[lane] == never)
                    release[lane] = up;
        }
    }
    releaseThrough(never);
    if (game.failed || game.mistakes || game.broken || game.perfect != int(notes.size()) ||
        game.held != rhythm::Keys{})
        throw std::runtime_error("A partida terminou com erro ou botão pressionado.");
}
} // namespace contracttest
