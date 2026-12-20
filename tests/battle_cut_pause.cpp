#include "../src/input/duel_pause.h"
#include "../src/rhythm/session.h"
#include <iostream>
#include <stdexcept>

namespace {
using input::duelPause;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void boundary(int now, int age, int offset, int last, int audio, int judge) {
    const auto at = duelPause(now, age, offset, last);
    check(at.audioMs == audio && at.judgeMs == judge && at.seek == (audio != now) && at.audioMs <= now &&
              at.judgeMs >= last,
          "Pausa adiantou a faixa ou recuou o juiz");
    const auto again = duelPause(at.audioMs, age, offset, at.judgeMs);
    check(!again.seek && again.audioMs == audio && again.judgeMs == judge,
          "Foco duplicado recuou o áudio duas vezes");
}

// Same three onsets as the Betim pickup and the two cut picks. No input
// is generated while away, even if the wall clock has advanced by seconds.
void lateFocus(int level, bool assist, int offset) {
    constexpr int pause = 25000, first = 26000, second = 26500;
    const auto p = duelPause(26250 + offset, 1250, offset, 24990);
    check(p.seek && p.audioMs == pause + offset && p.judgeMs == pause,
          "Perda de foco deixou a faixa depois do primeiro ataque");

    rhythm::Session game;
    game.reset({{25500, 1, 380}, {first, 0, 0}, {second, 1, 0}}, level, 0, false, assist);
    game.step(p.judgeMs, {});
    auto skipped = game;
    skipped.step(26250, {});
    check(skipped.mistakes == 2, "O controle sem reposicionamento não perdeu as duas notas");

    const int resume = p.audioMs - offset;
    game.step(resume, {});
    game.step(resume + 500, {false, true});
    game.step(resume + 880, {});
    game.step(resume + 1000, {true});
    game.step(resume + 1040, {});
    game.step(resume + 1500, {false, true});
    check(game.mistakes == 0 && game.perfect == 3 && !game.broken,
          "Faltou tempo para tocar a retomada e o corte");

    const int deadline = first + game.window();
    boundary(26250 + offset, 26250 - deadline, offset, pause, deadline + offset, deadline);
    boundary(26250 + offset, 1250, offset, deadline + 1, deadline + 1 + offset, deadline + 1);
}

void run() {
    constexpr int low = std::numeric_limits<int>::min(), high = std::numeric_limits<int>::max();
    static_assert(noexcept(duelPause(0, 0, 0, 0)));
    boundary(-3450, 73, 0, 0, -3450, 0);
    boundary(-100, 500, -300, 0, -300, 0);
    boundary(0, 24, 300, 0, 0, 0);
    boundary(123, 0, 300, 0, 123, 0);
    boundary(310, 20, 300, 0, 300, 0);
    boundary(25000, 0, 0, 25001, 25000, 25001);
    boundary(25000, -17, 0, 24980, 25000, 25000);
    boundary(low, high, low, low, low, 0);
    boundary(high, high, high, high, high, high);
    boundary(high, 0, low, high, high, high);
    boundary(low, low, high, 0, low, 0);
    for (int offset : {-300, -15, 0, 15, 300}) {
        boundary(25000 + offset, 0, offset, 24900, 25000 + offset, 25000);
        boundary(25000 + offset, 7, offset, 24900, 24993 + offset, 24993);
        boundary(25000 + offset, 23, offset, 24995, 24995 + offset, 24995);
        boundary(25000 + offset, high, offset, 24995, 24995 + offset, 24995);
        for (int level = 0; level < rhythm::levels; ++level)
            for (bool assist : {false, true})
                lateFocus(level, assist, offset);
    }
}
} // namespace

int main() {
    try {
        run();
        std::cout << "Duel pause OK, 50 delayed focus cases\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
