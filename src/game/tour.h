#pragma once
#include "../career/store.h"

namespace tour {
using career::Choice;
using career::Stage;
inline career::State band;
inline Stage gig = Stage::Decision;
inline bool playing = false;
inline bool pending = false;
inline int row = 0;

fs::path savePath() {
    return testing ? fs::path("Teste/carreira.sqlite3") : fs::path("Perfil/carreira.sqlite3");
}

void enter() {
    sound.run(false);
    band = career::Store(savePath()).load();
    playing = pending = false;
    row = 0;
    screen = Tour;
}

int track() {
    int fallback = -1;
    for (int i = 0; i < int(songs.size()); ++i) {
        auto name = songs[i].dir.filename();
        if (name == L"Asfalto")
            fallback = i;
        if (band.stage == Stage::Club && name == L"Pitty")
            return i;
    }
    return fallback;
}

void settle() {
    if (!pending)
        return;
    band = career::Store(savePath()).finish(gig, game.pct(), game.failed);
    pending = false;
}

void result() {
    if (!playing)
        return;
    pending = !game.failed;
    settle();
}

void leave() {
    screen = Menu;
    pick = 1;
    playing = false;
}

void handle(Action action, int direction) {
    if (action == Back) {
        leave();
        return;
    }
    const bool decision = band.stage == Stage::Decision;
    const bool done = band.stage == Stage::Complete;
    if (!decision && !done && (action == Left || action == Right || action == LB || action == RB)) {
        diff = (diff + levels + direction) % levels;
        persist();
        return;
    }
    if (direction && (decision || canUpgrade(band)))
        row = 1 - row;
    if (action != OK)
        return;
    if (done) {
        leave();
    } else if (decision) {
        band = career::Store(savePath()).choose(row ? Choice::Promote : Choice::Rehearse);
        row = 0;
    } else if (row && canUpgrade(band)) {
        band = career::Store(savePath()).upgrade();
        row = 0;
    } else {
        const int index = track();
        check(index >= 0, "Restaure a faixa Asfalto na pasta Musicas para iniciar a carreira.");
        sel = index;
        play();
        playing = true;
        gig = band.stage;
    }
}

void click(bool move) {
    if (over(95, 773, 236, 68)) {
        if (!move)
            leave();
        return;
    }
    if (!move && band.stage != Stage::Decision && band.stage != Stage::Complete && over(94, 490, 772, 68)) {
        handle(mx < 478 ? Left : Right, mx < 478 ? -1 : 1);
        return;
    }
    const bool two = band.stage == Stage::Decision || canUpgrade(band);
    for (int i = 0; i < (two ? 2 : 1); ++i)
        if (over(96, 577 + 91 * i, 758, 76)) {
            row = i;
            if (!move)
                handle(OK, 0);
            return;
        }
}
} // namespace tour
#include "../ui/backstage.h"
