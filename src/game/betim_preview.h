#pragma once
#include "../career/legacy.h"
#include "../ui/betim_table.h"
#include "../ui/betim_departure.h"
#include "festival_menu.h"
#include "../ui/festival.h"

// This rehearsal has no write path into the completed chapter's Store.
// The normal setlist and tour ignore it unless the player opts in.
namespace tour::preview {
namespace sc = riffstorm::stage::betim;
namespace cb = career::betim;
using career::itinerary::Plan;
using career::itinerary::Transport;
enum class Part { Trip, Amp, Scene, Duel, Opening, Receipt, Travel, Festival };

struct Run {
    Plan history;
    int priorSelection;
    Part part = Part::Trip;
    int cursor = 0;
    Uint64 lastFrame = 0;
    std::optional<cb::Visit> arrival;
    std::optional<sc::VisitSequence> sequence, soundcheck;
    std::optional<table::Controller> desk;
    std::optional<departure::Controller> travel;
    std::optional<festival::Menu> afternoon;

    Run(const Plan &plan, int selection) : history(plan), priorSelection(selection) {}

    betimui::Panel panel() const {
        if (part == Part::Trip)
            return betimui::transportPanel(history);
        if (part == Part::Amp)
            return betimui::ampPanel(*arrival);
        if (part == Part::Receipt)
            return betimui::tablePanel(*desk);
        if (part == Part::Travel)
            return betimui::departurePanel(*travel);
        if (part == Part::Festival && !afternoon->finished())
            return betimui::festivalPanel(afternoon->session(), afternoon->review());
        return part == Part::Scene ? betimui::panel(*sequence) : betimui::Panel{};
    }
    void cut(Part next) {
        part = next;
        cursor = 0;
        lastFrame = ticks();
    }
    void afterLine() {
        if (sequence->frame().prompt == sc::Prompt::Results && sequence->visit().openingPlayed()) {
            if (!desk)
                desk.emplace(history, sequence->visit());
            cut(Part::Receipt);
        } else
            cut(Part::Scene);
    }
};
inline std::optional<Run> run;

inline int indexOf(const wchar_t *wanted) {
    for (int i = 0; i < int(songs.size()); ++i)
        if (songs[i].dir.filename() == wanted)
            return i;
    return -1;
}

inline bool available() {
    return indexOf(L"Betim") >= 0 && indexOf(L"Asfalto") >= 0;
}

inline void begin() {
    check(available(), "Restaure Betim e Asfalto para ensaiar o segundo capítulo.");
    const auto plan = career::legacy::read(savePath());
    check(plan.chapter() == band && band.stage == Stage::Complete,
          "A carreira mudou. Abra a banda de novo para continuar.");
    run.emplace(plan, sel);
    run->cut(Part::Trip);
}

inline void exitPreview() {
    sound.run(false);
    rehearsal.reset();
    sel = run->priorSelection;
    run.reset();
    screen = Tour;
    row = 0;
}

// Loading the song can fail, for example after an edit. Keep the same
// question available for a retry and do not take the player's answer twice.
inline void launch(Part next) {
    auto &r = *run;
    auto take = *r.sequence;
    const bool duel = next == Part::Duel;
    if (duel)
        check(take.start(), "Conclua a passagem de som antes da disputa.");
    else
        check(take.readyForOpening(), "Falta definir o horário de abertura.");
    const int prior = sel;
    const int track = indexOf(duel ? L"Betim" : L"Asfalto");
    check(track >= 0, "A faixa do ensaio está indisponível.");
    sel = track;
    try {
        play(duel);
    } catch (...) {
        sel = prior;
        throw;
    }
    if (duel)
        r.soundcheck = take;
    r.sequence = take;
    r.cut(next);
}

inline void restart() {
    const bool duel = run->part == Part::Duel;
    play(duel);
    if (duel)
        run->sequence = run->soundcheck;
}

inline void afterShow(std::optional<int> row) {
    auto &r = *run;
    if (r.part == Part::Receipt && row && r.desk->command(*row) == table::Command::Done) {
        // A signature fixes the route. Review travel separately, including
        // zero-cost transport. A refusal can only return to the garage.
        r.travel.emplace(r.desk->history());
        r.cut(Part::Travel);
        return;
    }
    if (r.part == Part::Travel && row && r.travel->command(*row) == departure::Command::Done &&
        r.travel->route() == career::booking::Route::Divinopolis) {
        // Keep the festival decision with this rehearsal. The original
        // travel history alone cannot tell us if Lia has already rehearsed.
        r.afternoon.emplace(cb::festival::Session(r.travel->history()));
        r.cut(Part::Festival);
        return;
    }
    if (r.part == Part::Festival) {
        if (row ? r.afternoon->choose(*row) : r.afternoon->back())
            r.cursor = 0;
        if (r.afternoon->finished())
            exitPreview();
        return;
    }
    const auto navigate = [&](auto &menu, auto last) {
        const bool changed = row ? menu.choose(*row) : menu.back();
        if (changed)
            r.cursor = 0;
        return menu.page() == last;
    };
    const bool done = r.part == Part::Receipt ? navigate(*r.desk, table::Page::Exit)
                                              : navigate(*r.travel, departure::Page::Exit);
    if (done)
        exitPreview();
}

inline void backPanel() {
    if (run->part == Part::Receipt || run->part == Part::Travel || run->part == Part::Festival)
        return afterShow(std::nullopt);
    exitPreview();
}

inline void choose(int index) {
    auto &r = *run;
    const auto card = r.panel();
    if (index < 0 || index >= card.count())
        return;
    if (r.part == Part::Receipt || r.part == Part::Travel || r.part == Part::Festival)
        return afterShow(index);
    if (r.part == Part::Trip) {
        r.arrival.emplace(r.history.choose(index ? Transport::LeaveWithBeto : Transport::Van));
        r.cut(Part::Amp);
        return;
    }
    if (r.part == Part::Amp) {
        r.sequence.emplace(*r.arrival, index ? cb::Amp::Jo : cb::Amp::Own);
        r.cut(Part::Scene);
        return;
    }
    using enum betimui::Command;
    auto &v = *r.sequence;
    switch (card.command(index)) {
    case Skip:
        v.skip();
        break;
    case Promise:
        v.choose(sc::Reply::Promise);
        break;
    case InviteLia:
        v.choose(sc::Reply::InviteLia);
        break;
    case GiveSaturday:
        v.choose(sc::Saturday::Jo);
        break;
    case KeepSaturday:
        v.choose(sc::Saturday::Band);
        break;
    case LoadGear:
        v.choose(cb::Exit::LoadGear);
        break;
    case SkipRadio:
        v.choose(cb::Exit::SkipRadio);
        break;
    case Radio:
        v.choose(cb::Exit::Radio);
        break;
    case StartDuel:
        return launch(Part::Duel);
    case StartOpening:
        return launch(Part::Opening);
    default:
        return;
    }
    r.afterLine();
}

inline bool simulating() {
    return run->part == Part::Receipt && run->desk->page() == table::Page::Simulation;
}
inline void adjustProjection(int delta) {
    auto &projection = run->desk->simulation();
    if (delta == -2 || delta == 2)
        projection.jump(delta / 2);
    else
        projection.adjust(delta);
}
inline void handlePanel(Action action, int direction) {
    if (action == Back)
        return backPanel();
    if (direction && simulating())
        return adjustProjection((action == Up || action == Down) ? 2 * direction : direction);
    if (direction)
        run->cursor = run->panel().move(run->cursor, direction);
    if (action == OK)
        choose(run->cursor);
}
inline void mouse(bool move) {
    if (simulating()) {
        if (const int delta = betimui::seteAdjustmentAt(mx, my)) {
            if (!move)
                adjustProjection(delta);
            return;
        }
    }
    const int index = run->panel().hit(mx, my);
    if (index == betimui::Panel::back && !move)
        return backPanel();
    if (index >= 0) {
        run->cursor = index;
        if (!move)
            choose(index);
    }
}

inline void tick(bool focused) {
    auto &r = *run;
    const Uint64 now = ticks();
    const auto elapsed = std::min<Uint64>(now - r.lastFrame, 150);
    r.lastFrame = now;
    if (!focused || r.part != Part::Scene)
        return;
    auto &take = *r.sequence;
    const auto prior = take.frame();
    if (take.scene(int(elapsed))) {
        const auto current = take.frame();
        if (current.shot != prior.shot || current.prompt != prior.prompt)
            r.afterLine();
    }
}

inline void track(int t, bool finished) {
    auto &take = *run->sequence;
    const auto result = rehearsal->result();
    const auto &duel = rehearsal->duel;
    const bool eliminated = game.failed || rehearsal->opponent().failed;
    const int ms = eliminated ? std::min(duel.time(), sc::Sequence::duelEnd - 1)
                   : finished ? sc::Sequence::trackEnd
                              : std::clamp(t, take.sequence().songMs(), sc::Sequence::trackEnd - 1);
    check(take.track(ms, result, duel.view(battle::Side::Player).target), "Relógio inválido no duelo.");
}

inline void result(Action a) {
    if (a == Back)
        return exitPreview();
    if (a != OK && a != Restart)
        return;
    if (rehearsal) {
        if (rehearsal->result() == battle::Outcome::Tie)
            return restart();
        rehearsal.reset();
    } else if (game.failed) {
        return restart();
    }
    screen = Tour;
    run->afterLine();
}

inline void drawPanel() {
    auto card = run->panel();
    if (run->part == Part::Scene && run->sequence->readyForOpening())
        card.title = "ABERTURA   /   ASFALTO";
    betimui::draw(card, run->cursor, profile);
    if (simulating())
        betimui::drawSeteAdjustments();
}
} // namespace tour::preview
