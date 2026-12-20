#include "riff.h"
#include "../rhythm/session.h"
#include <memory>
#include <numeric>

namespace {
struct Player {
    rhythm::Session game;
    std::vector<int> index;
    int time = -10000;
};
} // namespace

void *rs_create(const int *triples, int count, int difficulty, int assist) {
    if (!triples || count <= 0 || count > 50000 || difficulty < 0 || difficulty >= rhythm::levels ||
        (assist != 0 && assist != 1))
        return nullptr;
    try {
        auto player = std::make_unique<Player>();
        rhythm::Chart chart;
        std::vector<int> order(count);
        std::iota(order.begin(), order.end(), 0);
        auto note = [triples](int i) {
            return rhythm::Note{triples[3 * i], triples[3 * i + 1], triples[3 * i + 2]};
        };
        std::sort(order.begin(), order.end(), [&](int a, int b) { return note(a) < note(b); });
        player->index.resize(count);
        for (auto i : order) {
            const auto n = note(i);
            if (!chart.empty() && n.t == chart.back().t && n.l == chart.back().l)
                return nullptr;
            player->index[i] = int(chart.size());
            chart.push_back(n);
        }
        // The standalone stage is a rehearsal. It keeps playing after zero health.
        player->game.reset(std::move(chart), difficulty, 0, true, assist != 0);
        return player.release();
    } catch (...) {
        return nullptr;
    }
}

void rs_destroy(void *session) { delete static_cast<Player *>(session); }

int rs_step(void *session, int ms, int keyMask) {
    auto player = static_cast<Player *>(session);
    if (!player || ms < player->time || ms > 910000 || keyMask < 0 || keyMask >= (1 << rhythm::laneCount))
        return -1;
    player->time = ms;
    rhythm::Keys keys{};
    for (int i = 0; i < rhythm::laneCount; ++i)
        keys[i] = (keyMask & (1 << i)) != 0;
    player->game.step(ms, keys);
    return player->game.hits;
}

int rs_score(void *session) { return session ? static_cast<Player *>(session)->game.score : -1; }
int rs_combo(void *session) { return session ? static_cast<Player *>(session)->game.combo : -1; }

int rs_state(void *session, int index) {
    auto player = static_cast<Player *>(session);
    if (!player || index < 0 || index >= int(player->index.size()))
        return -1;
    return player->game.state[player->index[index]];
}
