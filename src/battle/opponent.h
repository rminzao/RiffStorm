#pragma once
#include "../rhythm/session.h"
#include <algorithm>
#include <array>
#include <compare>
#include <cstdint>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace battle {
// Jo's complete input tape is fixed before the first cue. She sees her own chart
// and the chosen difficulty only. A skipped attack is missed by the usual judge.
class Opponent {
  public:
    struct Transition {
        int ms;
        rhythm::Keys keys;
        bool operator==(const Transition &) const = default;
    };

    Opponent(rhythm::Chart chart, int level, std::uint32_t seed) {
        session.reset(std::move(chart), level);
        generate(seed);
    }

    const std::vector<Transition> &replay() const { return tape; }
    const rhythm::Session &music() const { return session; }
    // Match owns the two judges. The replay itself never sees player input.
    rhythm::Session &judge() { return session; }

    // Feed an absolute audio position. Late frames replay all intermediate
    // transitions at their original timestamps instead of coalescing taps.
    bool advance(int ms) {
        return advance(ms, {}, [](int, const rhythm::Keys &keys) { return keys; });
    }

    // A power may add a press and release in a verified gap. Read them on
    // the same clock without changing the original tape or its cursor.
    template <class Route> bool advance(int ms, std::span<const Transition> extra, Route route) {
        if (ms < 0 || ms < now)
            return false;
        if (ms == now)
            return true;
        auto play = [&](const Transition &edge) {
            physical = edge.keys;
            session.step(edge.ms, route(edge.ms, physical));
            now = edge.ms;
        };
        for (const auto &edge : extra) {
            if (edge.ms <= now || edge.ms > ms)
                continue;
            while (cursor < tape.size() && tape[cursor].ms < edge.ms)
                play(tape[cursor++]);
            play(edge);
        }
        while (cursor < tape.size() && tape[cursor].ms <= ms)
            play(tape[cursor++]);
        if (now != ms)
            session.step(ms, route(ms, physical));
        now = ms;
        return true;
    }

  private:
    struct Profile {
        int missPercent;
        int jitterMs;
    };

    // Tuning for Betim. Higher levels make fewer mistakes and have tighter
    // timing, but all five profiles can miss, even during a marked phrase.
    static constexpr Profile style[rhythm::levels] = {{24, 106}, {18, 83}, {13, 64}, {9, 48}, {6, 32}};

    struct Edge {
        int ms;
        bool down;
        int lane;
        // At a repeated fret the old key has to come up before the next press.
        auto operator<=>(const Edge &) const = default;
    };

    rhythm::Session session;
    std::vector<Transition> tape;
    rhythm::Keys physical{};
    std::size_t cursor = 0;
    int now = -1;

    void generate(std::uint32_t seed) {
        const auto &notes = session.notes;
        const auto profile = style[session.level];
        const int lanes = rhythm::rules[session.level].lanes;
        std::mt19937 rng(seed);
        std::vector<Edge> edges;
        edges.reserve(2 * notes.size());
        std::array<int, rhythm::laneCount> available{}, released{};

        for (std::size_t first = 0; first < notes.size();) {
            const int t = notes[first].t;
            std::size_t past = first;
            int earliest = 0;
            while (past < notes.size() && notes[past].t == t) {
                const auto &note = notes[past++];
                if (note.l >= lanes || t < available[note.l])
                    throw std::invalid_argument("Unavailable fret in opponent chart");
                available[note.l] = t + std::max(1, note.d);
                earliest = std::max(earliest, released[note.l]);
            }

            // Exactly two raw draws per attack, including rests caused by a
            // mistake. This keeps seed playback stable across standard libraries.
            const bool skip = int(rng() % 100u) < profile.missPercent;
            const int spread = profile.jitterMs;
            const int jitter = int(rng() % unsigned(2 * spread + 1)) - spread;
            if (!skip) {
                const int before = first ? (t - notes[first - 1].t) / 3 : t;
                const int after = past < notes.size() ? (notes[past].t - t) / 3 : spread + 52;
                const int at = std::max(earliest, t + std::clamp(jitter, -before, after));
                const int tap = std::clamp(after, 1, 52);
                for (auto index = first; index < past; ++index) {
                    const auto &note = notes[index];
                    const int end = note.d ? std::max(at + 1, t + note.d) : at + tap;
                    edges.push_back({at, true, note.l});
                    edges.push_back({end, false, note.l});
                    released[note.l] = end;
                }
            }
            first = past;
        }

        // A single snapshot carries every finger of a chord. Overlapping holds
        // on other strings survive a press or release on this one.
        std::sort(edges.begin(), edges.end());
        rhythm::Keys held{};
        for (std::size_t i = 0; i < edges.size();) {
            const auto first = edges[i];
            do {
                held[edges[i].lane] = first.down;
                ++i;
            } while (i < edges.size() && edges[i].ms == first.ms && edges[i].down == first.down);
            tape.push_back({first.ms, held});
        }
    }
};
} // namespace battle
