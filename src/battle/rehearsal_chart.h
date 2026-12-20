#pragma once
#include "duel.h"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>
#include <vector>

namespace battle {
namespace rehearsal_detail {
constexpr int endMs = Duel::introMs + 2 * Duel::roundMs;

[[noreturn]] inline void reject(const char *reason, int stamp) {
    throw std::invalid_argument(std::string(reason) + " em " + std::to_string(stamp) + " ms.");
}

struct Attack {
    int stamp;
    int settled;
};

inline bool invertible(int stamp) {
    if (stamp < Duel::introMs)
        return false;
    const int local = (stamp - Duel::introMs) % Duel::roundMs;
    return local >= 18000 && local < 22000;
}

// Validate the physical button sequence in both possible layouts. The two
// inversion windows are separated by a complete phrase on ordinary buttons.
inline std::vector<Attack> attacks(const rhythm::Chart &notes, int level) {
    constexpr int maxFingers[] = {1, 1, 2, 3, 3};
    const int width = rhythm::rules[level].lanes;
    const int window = rhythm::hitWindow(level, true);
    std::array<int, rhythm::laneCount> normal{}, flipped{};
    std::vector<Attack> result;
    for (std::size_t i = 0; i < notes.size();) {
        const int t = notes[i].t;
        if (t < 0 || t >= endMs)
            reject("Nota fora do ensaio", t);
        if (i && t - notes[i - 1].t < 90)
            reject("Ataques fora de ordem ou próximos demais", t);
        const bool mirror = invertible(t);
        const bool afterMirror = i && invertible(notes[i - 1].t);
        int fingers = 0, tail = t;
        while (i < notes.size() && notes[i].t == t) {
            const auto &note = notes[i];
            if (note.l < 0 || note.l >= width)
                reject("Botão indisponível neste nível", t);
            if (fingers && notes[i - 1].l >= note.l)
                reject("Botão repetido ou fora de ordem no acorde", t);
            if (++fingers > maxFingers[level])
                reject("Acorde grande demais para este nível", t);
            if (note.d < 0 || note.d >= endMs - t)
                reject("Duração fora do ensaio", t);
            if (note.technique < rhythm::Technique::Pick || note.technique > rhythm::Technique::Pull)
                reject("Técnica inválida", t);
            if (note.technique != rhythm::Technique::Pick && (mirror || afterMirror))
                reject("Ligado atravessa a inversão", t);
            if (mirror && note.d)
                reject("Sustentação durante a inversão", t);
            const int release = t + note.d;
            for (int edge : {Duel::introMs + 18000, Duel::introMs + Duel::roundMs + 18000})
                if (t < edge && release > edge)
                    reject("Sustentação atravessa a inversão", t);
            const int button = mirror ? width - 1 - note.l : note.l;
            if (t < normal[note.l] || t < flipped[button])
                reject("Falta tempo para soltar o botão", t);
            normal[note.l] = flipped[button] = release + 85;
            tail = std::max(tail, release);
            ++i;
        }
        // A partial chord may extend the assisted deadline. Session emits
        // its final miss one millisecond later. Group holds close at the tail.
        const int miss = t + window + (fingers > 1 ? rhythm::chordGraceMs : 0) + 1;
        result.push_back({t, std::max(tail, miss)});
        if (result.back().settled >= endMs)
            reject("Nota sem tempo para julgamento", t);
    }
    return result;
}

inline void checkRound(const std::vector<Attack> &groups, int level, int start) {
    auto require = [&](int offset, int limit, const char *missing) {
        const int stamp = start + offset;
        const auto it = std::lower_bound(groups.begin(), groups.end(), stamp,
                                         [](const Attack &attack, int t) { return attack.stamp < t; });
        if (it == groups.end() || it->stamp != stamp)
            reject(missing, stamp);
        if (it->settled >= start + limit)
            reject("Ataque termina após o prazo da frase", stamp);
    };

    // Duel::judge addresses these slots by exact onset. A chord still takes
    // just one slot. Edits to the other groups cannot replace a missing slot.
    for (int bar = 0; bar < 8000; bar += 2000) {
        auto charge = [&](int t) { require(bar + t, 8000, "Falta ataque de carga"); };
        charge(0);
        if (level >= 1)
            charge(250);
        charge(500);
        if (level >= 3)
            charge(750);
        charge(1500);
        if (level == 4)
            charge(1750);
    }
    for (int t : {level == 0 ? 11500 : 12000, 12500, 13500})
        require(t, 14000, "Falta ataque de defesa");
    for (int t : {18000, level == 0 ? 19500 : 18500, 20000, 21500})
        require(t, t < 19000 ? 19000 : 22000, "Falta ataque da chamada");
    for (int t : {22000, level == 0 ? 23500 : 22500, 24000, 25500})
        require(t, 26000, "Falta ataque de resposta");
}
} // namespace rehearsal_detail

// Betim rehearsal only. The loader supplies the sorted, normalized chart of
// the selected level. Free play and the editor may use other arrangements.
inline void checkRehearsalChart(const rhythm::Chart &notes, int level) {
    if (level < 0 || level >= rhythm::levels)
        rehearsal_detail::reject("Nível inválido", 0);
    if (notes.empty())
        rehearsal_detail::reject("Mapa vazio", 0);
    const auto groups = rehearsal_detail::attacks(notes, level);
    for (int start : {Duel::introMs, Duel::introMs + Duel::roundMs})
        rehearsal_detail::checkRound(groups, level, start);
}
} // namespace battle
