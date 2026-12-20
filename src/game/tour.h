#pragma once
#include "../career/slots.h"

namespace tour {
using career::Choice;
using career::Stage;
inline career::State band;
inline Stage gig = Stage::Decision;
inline bool playing = false;
inline bool pending = false;
inline bool offerRestore = false;
inline bool discardArmed = false;
inline int row = 0;

inline int profile = 0;
inline bool recovery = false;
inline string issue;

career::Slots profiles() {
    return career::Slots(testing ? fs::path("Teste") : fs::path("Perfil"));
}

fs::path savePath() {
    return profiles().path(profile);
}

// A backup failure never rolls back an already committed gig or grants another fee.
void checkpoint() {
    try {
        profiles().checkpoint(profile);
    } catch (const std::exception &) {
        toast("Progresso salvo. Não consegui gravar a cópia de segurança.", 4800);
    }
}

void enter() {
    sound.run(false);
    const auto selected = prefs.find("carreiraAtiva");
    profile = selected != prefs.end() && selected->is_number_integer()
                  ? clamp(selected->get<int>(), 0, career::Slots::count - 1)
                  : 0;
    playing = pending = recovery = offerRestore = discardArmed = false;
    row = 0;
    band = {};
    issue.clear();
    screen = Tour;
    try {
        auto saves = profiles();
        if (!saves.exists(profile)) {
            if (const auto copy = saves.preview(profile)) {
                band = *copy;
                recovery = true;
            }
            return;
        }
        band = saves.load(profile);
        if (band.stage != Stage::Decision)
            checkpoint();
    } catch (const std::exception &problem) {
        issue = problem.what();
    }
}

void nextBand() {
    prefs["carreiraAtiva"] = (profile + 1) % career::Slots::count;
    enter();
    persist();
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

bool settle(bool confirmed = false) {
    if (!pending)
        return true;
    discardArmed = false;
    const bool restore = confirmed && offerRestore;
    offerRestore = false;
    try {
        auto saves = profiles();
        if (!saves.exists(profile)) {
            if (saves.preview(profile) != band)
                throw std::runtime_error("Sem cópia desta etapa. Verifique o arquivo da carreira.");
            if (!restore) {
                offerRestore = true;
                return false;
            }
            saves.restore(profile, band);
        }
        band = career::Store(savePath(), band).finish(gig, game.pct(), game.failed);
        pending = false;
        checkpoint();
        return true;
    } catch (const std::exception &problem) {
        toast(problem.what(), 3800);
        return false;
    }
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
    playing = pending = discardArmed = offerRestore = false;
}

} // namespace tour
#include "betim_preview.h"

namespace tour {
void handle(Action action, int direction) {
    if (preview::run)
        return preview::handlePanel(action, direction);
    if (action == Back) {
        leave();
        return;
    }
    if (action == Triangle) {
        nextBand();
        return;
    }
    if (!issue.empty()) {
        if (action == OK)
            nextBand();
        return;
    }
    if (recovery) {
        if (action == OK) {
            try {
                profiles().restore(profile, band);
            } catch (const std::exception &) {
                enter();
                throw;
            }
            enter();
            toast("Cópia de segurança restaurada.");
        }
        return;
    }
    const bool decision = band.stage == Stage::Decision;
    const bool done = band.stage == Stage::Complete;
    if (!decision && (!done || preview::available()) && (action == Left || action == Right || action == LB || action == RB)) {
        diff = (diff + levels + direction) % levels;
        persist();
        return;
    }
    if (direction && (decision || canUpgrade(band) || (done && preview::available())))
        row = 1 - row;
    if (action != OK)
        return;
    if (done) {
        if (!row && preview::available())
            preview::begin();
        else
            leave();
    } else if (decision) {
        band = career::Store(savePath()).choose(row ? Choice::Promote : Choice::Rehearse);
        checkpoint();
        row = 0;
    } else if (row && canUpgrade(band)) {
        band = career::Store(savePath(), band).upgrade();
        checkpoint();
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
    if (preview::run)
        return preview::mouse(move);
    if (over(1082, 350, 468, 64)) {
        if (!move)
            nextBand();
        return;
    }
    if (over(95, 773, 236, 68)) {
        if (!move)
            leave();
        return;
    }
    if (!issue.empty() || recovery) {
        if (!move && over(96, 577, 758, 76))
            handle(OK, 0);
        return;
    }
    if (!move && band.stage != Stage::Decision &&
        (band.stage != Stage::Complete || preview::available()) && over(94, 490, 772, 68)) {
        handle(mx < 478 ? Left : Right, mx < 478 ? -1 : 1);
        return;
    }
    const bool two = band.stage == Stage::Decision || canUpgrade(band) ||
                     (band.stage == Stage::Complete && preview::available());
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
