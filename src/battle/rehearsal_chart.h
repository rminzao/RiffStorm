#pragma once
#include "duel.h"
#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>
#include <vector>

namespace battle {
namespace rehearsal_detail {
[[noreturn]] inline void reject(const char *reason, int stamp) {
    throw std::invalid_argument(std::string(reason) + " em " + std::to_string(stamp) + " ms.");
}

struct Attack {
    int stamp;
    int settled;
};

inline bool invertible(int stamp, int duelEnd) {
    if (stamp < Duel::introMs || stamp >= duelEnd)
        return false;
    const int local = (stamp - Duel::introMs) % Duel::roundMs;
    return local >= Duel::impactAt && local < Duel::impactEnd;
}

// Test both possible button sequences at every transition. Holds cannot
// enter an inversion, so the ordinary phrases isolate consecutive powers.
inline std::vector<Attack> attacks(const rhythm::Chart &notes, int level, int duelEnd, int endMs) {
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
        const bool mirror = invertible(t, duelEnd);
        const bool afterMirror = i && invertible(notes[i - 1].t, duelEnd);
        const bool entersCoda = t >= duelEnd && i && notes[i - 1].t < duelEnd;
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
            if (entersCoda && note.technique != rhythm::Technique::Pick)
                reject("Ligado atravessa a coda", t);
            if (mirror && note.d)
                reject("Sustentação durante a inversão", t);
            const int release = t + note.d;
            for (int edge = Duel::introMs + Duel::impactAt; edge < duelEnd; edge += Duel::roundMs)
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
        // A tie may start a new judge at duelEnd. No pending judgement or
        // sustain can leak from one session to the other across that cut.
        if (result.back().settled >= (t < duelEnd ? duelEnd : endMs))
            reject("Nota sem tempo para julgamento", t);
    }
    return result;
}

inline void requireAttack(const std::vector<Attack> &groups, int stamp, int deadline, const char *missing) {
    const auto it = std::lower_bound(groups.begin(), groups.end(), stamp,
                                     [](const Attack &attack, int t) { return attack.stamp < t; });
    if (it == groups.end() || it->stamp != stamp)
        reject(missing, stamp);
    if (it->settled >= deadline)
        reject("Ataque termina após o prazo da frase", stamp);
}

// The four charging bars and the opening two bars of the coda use the same
// rhythm. The chord shape and the choice of frets remain editable.
inline void motif(const std::vector<Attack> &groups, int level, int start, int deadline,
                  const char *missing) {
    for (int bar = start; bar < deadline; bar += 2000) {
        auto require = [&](int t) { requireAttack(groups, bar + t, deadline, missing); };
        require(0);
        if (level >= 1)
            require(250);
        require(500);
        if (level >= 3)
            require(750);
        require(1500);
        if (level == 4)
            require(1750);
    }
}

inline void checkRound(const std::vector<Attack> &groups, int level, int start) {
    // Duel::judge addresses these slots by exact onset. A chord still takes
    // just one slot. Edits to the other groups cannot replace a missing slot.
    motif(groups, level, start, start + Duel::armAt, "Falta ataque de carga");
    for (int t : {level == 0 ? 11500 : 12000, 12500, 13500})
        requireAttack(groups, start + t, start + Duel::previewAt, "Falta ataque de defesa");
    for (int t : {Duel::impactAt, level == 0 ? 19500 : 18500, 20000, 21500}) {
        const int limit = t < Duel::shakeEnd ? Duel::shakeEnd : Duel::impactEnd;
        requireAttack(groups, start + t, start + limit, "Falta ataque da chamada");
        const int reply = start + t + (Duel::impactEnd - Duel::impactAt);
        requireAttack(groups, reply, start + Duel::replyEnd, "Falta ataque de resposta");
    }
}

inline void checkCoda(const std::vector<Attack> &groups, int level, int start) {
    motif(groups, level, start, start + 4000, "Falta ataque da coda");
    for (int t : {4000, 4500, 5500, 6000, 7500})
        requireAttack(groups, start + t, start + Duel::codaMs, "Falta ataque da coda");
}
} // namespace rehearsal_detail

// The loader supplies the sorted, normalized chart of the selected level.
// A longer file must never silently turn the two-round rehearsal into a match.
inline void checkRehearsalChart(const rhythm::Chart &notes, int level,
                                Arrangement arrangement = Arrangement::Rehearsal) {
    if (level < 0 || level >= rhythm::levels)
        rehearsal_detail::reject("Nível inválido", 0);
    if (notes.empty())
        rehearsal_detail::reject("Mapa vazio", 0);
    if (arrangement != Arrangement::Rehearsal && arrangement != Arrangement::Stage)
        rehearsal_detail::reject("Arranjo inválido", 0);
    const int duelEnd = Duel::duration(arrangement);
    const int endMs = duelEnd + (arrangement == Arrangement::Stage ? Duel::codaMs : 0);
    const auto groups = rehearsal_detail::attacks(notes, level, duelEnd, endMs);
    for (int start = Duel::introMs; start < duelEnd; start += Duel::roundMs)
        rehearsal_detail::checkRound(groups, level, start);
    if (arrangement == Arrangement::Stage)
        rehearsal_detail::checkCoda(groups, level, duelEnd);
}
} // namespace battle
