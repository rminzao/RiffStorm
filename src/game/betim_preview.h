#pragma once
#include "../career/legacy.h"
#include "../ui/betim_table.h"
#include "../ui/betim_departure.h"
#include "festival_menu.h"
#include "../ui/festival.h"
#include "contract_visit.h"
#include "../ui/contract_intro.h"
#include "../ui/contract_result.h"
#include "../ui/contract_settlement.h"
#include "../ui/sabara.h"
#include "../ui/sabara_favor.h"
#include "../ui/sabara_cable.h"
#include "../ui/sabara_dario.h"
#include "../ui/lia_focus.h"
#include "../audio/lia_reprise.h"
#include "../ui/garage_tape.h"
#include "../ui/garage_label.h"
#include "../ui/garage_take_result.h"
#include "../ui/garage_recording.h"

// This rehearsal has no write path into the completed chapter's Store.
// The normal setlist and tour ignore it unless the player opts in.
namespace tour::preview {
namespace sc = riffstorm::stage::betim;
namespace cb = career::betim;
using career::itinerary::Plan;
using career::itinerary::Transport;
enum class Part {
    Trip, Amp, Scene, Duel, Opening, Receipt, Travel, Festival,
    Program, ContractSong, Payment, Sabara, Listen, Dario, Favor, Cable, Tape, Take, Label
};

// Keep the actual folder IDs and song indices paired. A repeated ID or
// removed audio must not silently substitute a different song at launch.
struct Catalog {
    std::vector<std::string> ids;
    std::vector<int> indices;

    Catalog() {
        for (int i = 0; i < int(songs.size()); ++i) {
            const auto &track = songs[i];
            const auto name = track.dir.filename();
            if (name != L"Asfalto" && name != L"Betim")
                continue;
            std::error_code ec;
            if (!fs::is_regular_file(track.audio, ec))
                continue;
            indices.push_back(i);
            ids.push_back(utf(name));
        }
    }

    int index(const std::string &id) const {
        auto pos = std::ranges::find(ids, id);
        return pos == ids.end() ? -1 : indices[std::size_t(pos - ids.begin())];
    }
};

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
    std::optional<contract::Visit> show;
    std::optional<Catalog> catalog;
    setlist::Attempt attempt;
    std::optional<betimui::SabaraReview> review;
    std::optional<sabara::dario::Menu> dario;
    std::optional<sabara::Menu> favor;
    std::optional<sabara::cable::Menu> cable;
    sabara::entry::View entry;
    std::vector<float> passage;
    std::optional<garage::label::Menu> room;
    garage::Attempt take;
    int beforeTape = 0;

    Run(const Plan &plan, int selection) : history(plan), priorSelection(selection) {}

    betimui::Panel panel() const {
        if (part == Part::Trip)
            return betimui::transportPanel(history);
        if (part == Part::Amp)
            return betimui::ampPanel(*arrival);
        if (part == Part::Receipt)
            return betimui::tablePanel(*desk);
        if (part == Part::Travel)
            return betimui::departurePanel(*travel, true, true);
        if (part == Part::Tape)
            return betimui::garageTapePanel(room->room(), catalog->ids, cursor);
        if (part == Part::Label)
            return betimui::garageLabelPanel(*room);
        if (part == Part::Festival && !afternoon->finished())
            return betimui::festivalPanel(afternoon->session(), afternoon->review(), true);
        if (part == Part::Program) {
            const auto &set = show->set();
            const auto &id = set.set().tracks.at(set.played()).id;
            const int idx = catalog->index(id);
            const std::string_view title = idx >= 0 ? std::string_view(songs[idx].title) : std::string_view{};
            return betimui::contractIntroPanel(set, id, title, catalog->ids);
        }
        if (part == Part::Payment)
            return betimui::settlementPanel(show->settlement(), true);
        if (part == Part::Sabara) {
            auto panel = betimui::sabaraPanel(*review);
            if (review->atSummary() && sabara::dario::Menu::eligible(show->history()))
                betimui::route::choice(panel, 0, "FALAR COM DÁRIO");
            else if (review->atSummary() && !favor->finished())
                betimui::route::choice(panel, 0, "CONVERSAR COM JÔ");
            else if (review->atSummary() && cable && !cable->finished())
                betimui::route::choice(panel, 0, "FALAR COM A OUTRA BANDA");
            if (review->atSummary() && betimui::sabara_ui::hasReprise(entry) && passage.empty())
                panel.notice = "Ensaio sem salvar. Passagem feita, áudio indisponível.";
            betimui::offerSabaraReprise(panel, *review, entry, !passage.empty());
            return panel;
        }
        if (part == Part::Listen) {
            // The callback can end between tick() and draw(). Keep the
            // stop button for this frame so a click never advances the story.
            const auto audio = sound.snapshot();
            return betimui::sabaraReprisePanel(*review, entry, std::clamp(audio.now, 0, 5999), true);
        }
        if (part == Part::Dario)
            return betimui::sabaraDarioPanel(*dario);
        if (part == Part::Favor)
            return betimui::sabaraFavorPanel(*favor);
        if (part == Part::Cable)
            return betimui::sabaraCablePanel(*cable);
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
    if (!sound.stopLia())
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

inline void programCard() {
    run->catalog.emplace();
    run->cut(Part::Program);
    screen = Tour;
}

inline void startTrack() {
    auto &r = *run;
    const int prior = sel;
    r.catalog.emplace();
    try {
        auto &show = *r.show;
        r.attempt = show.current() ? show.restart(r.catalog->ids) : show.start(r.catalog->ids);
        const int index = r.catalog->index(r.attempt->id);
        check(index >= 0, "Restaure a faixa do contrato.");
        sel = index;
        play(false, r.attempt.get());
        r.cut(Part::ContractSong);
    } catch (...) {
        sound.run(false);
        sel = prior;
        if (const auto token = r.show->current())
            r.show->audioFailed(token);
        r.attempt.reset();
        programCard();
        throw;
    }
}

inline void finishTrack() {
    if (game.failed)
        return startTrack();
    auto &r = *run;
    r.show->report({r.attempt, utf(song().dir.filename()), settlement::Outcome::Completed}, r.catalog->ids);
    r.attempt.reset();
    if (!r.show->hasSettlement())
        return programCard();
    r.cut(Part::Payment);
    screen = Tour;
}

inline void paymentChoice(int index) {
    auto &r = *run;
    auto &desk = r.show->settlement();
    if (desk.command(index) == settlement::Command::Done) {
        r.favor.emplace(r.show->history(), r.show->record());
        if (r.favor->finished())
            r.cable.emplace(*r.favor);
        const bool ask = r.cable && !r.cable->finished();
        r.review.emplace(r.show->history(), r.show->record(), ask);
        r.entry = sabara::entry::project(r.favor->history(), r.favor->record());
        const int betim = indexOf(L"Betim");
        if (betim >= 0 && betimui::sabara_ui::hasReprise(r.entry))
            r.passage = decodeLiaReprise(L"Producao/Betim/baixo.flac", songs[betim].audio.c_str());
        return r.cut(Part::Sabara);
    }
    if (desk.choose(index))
        r.cursor = 0;
    if (desk.page() == settlement::Page::Exit)
        exitPreview();
}

inline void stopPassage(bool interrupted = false) {
    sound.stopLia(interrupted);
    run->cut(Part::Sabara);
    run->cursor = 1; // A second press replays instead of accepting the next event.
}

inline bool interruptPassage() {
    if (!run || run->part != Part::Listen)
        return sound.stopLia(true); // Also silence a manual fade already in progress.
    stopPassage(true);
    return true;
}

inline void sabaraChoice(std::optional<int> index) {
    auto &r = *run;
    auto nextEncounter = [&] {
        if (!r.favor->finished())
            return r.cut(Part::Favor);
        if (r.cable && !r.cable->finished())
            return r.cut(Part::Cable);
        exitPreview();
    };
    if (r.part == Part::Dario) {
        if (index ? r.dario->choose(*index) : r.dario->back())
            r.cursor = 0;
        if (r.dario->finished())
            nextEncounter();
        return;
    }
    if (r.part == Part::Cable) {
        if (index ? r.cable->choose(*index) : r.cable->back())
            r.cursor = 0;
        if (r.cable->finished())
            exitPreview();
        return;
    }
    if (r.part == Part::Favor) {
        if (index ? r.favor->choose(*index) : r.favor->back())
            r.cursor = 0;
        if (r.favor->finished())
            exitPreview();
        return;
    }
    if (index && *index == 1 && r.review->atSummary() && !r.passage.empty()) {
        sound.playLia(r.passage);
        return r.cut(Part::Listen);
    }
    if (index ? r.review->choose(*index) : r.review->back())
        r.cursor = 0;
    if (r.review->finished()) {
        // Only the explicit summary action opens the encounter.
        // Back on the first page must still leave the rehearsal.
        if (!index)
            return exitPreview();
        r.dario.emplace(r.show->history(), true);
        if (!r.dario->finished())
            return r.cut(Part::Dario);
        nextEncounter();
    }
}

// Refusing the proposals leaves no concert to settle. Keep this loop
// separate even though it uses the same two edits as the tour.
inline void tapeCard() {
    auto &r = *run;
    sound.run(false);
    if (auto active = r.room->room().current())
        r.room->cancel(active);
    else if (r.room->room().phase() != garage::Phase::Ready)
        r.room->back();
    r.take.reset();
    sel = r.beforeTape;
    r.catalog.emplace();
    r.cut(Part::Tape);
    screen = Tour;
}

inline void startTape(std::optional<setlist::Cut> cut = std::nullopt) {
    auto &r = *run;
    r.catalog.emplace();
    try {
        auto take = cut ? r.room->start(*cut, r.catalog->ids) : r.room->repeat(r.catalog->ids);
        const int index = r.catalog->index(take->music.id);
        check(index >= 0, "Restaure Asfalto para tocar na garagem.");
        sel = index;
        play(false, &take->music);
        r.room->bind(take, game);
        r.take = std::move(take);
        r.cut(Part::Take);
    } catch (...) {
        tapeCard();
        throw;
    }
}

inline void finishTake(const Sound::Snapshot &audio) {
    auto &r = *run;
    try {
        if (r.room->report(r.take, utf(song().dir.filename()), game, audio.now, audio.duration, audio.active)) {
            sound.run(false);
            screen = Results;
        } else if (!audio.active) {
            tapeCard();
            toast("Áudio interrompido. Escolha a versão para tentar outra vez.");
        }
    } catch (...) {
        tapeCard();
        throw;
    }
}

inline void restart() {
    if (run->part == Part::Take)
        return startTape();
    if (run->part == Part::ContractSong)
        return startTrack();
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
        r.travel->route() == career::booking::Route::Decline) {
        r.room.emplace(r.travel->history());
        r.beforeTape = sel;
        return tapeCard();
    }
    if (r.part == Part::Travel && row && r.travel->command(*row) == departure::Command::Done &&
        r.travel->route() == career::booking::Route::Divinopolis) {
        // Keep the festival decision with this rehearsal. The original
        // travel history alone cannot tell us if Lia has already rehearsed.
        r.afternoon.emplace(cb::festival::Session(r.travel->history()));
        r.cut(Part::Festival);
        return;
    }
    if (r.part == Part::Travel && row && r.travel->command(*row) == departure::Command::Done &&
        r.travel->route() == career::booking::Route::BeloHorizonte) {
        r.show.emplace(r.travel->history());
        return programCard();
    }
    if (r.part == Part::Festival) {
        if (row && *row == 0 && r.afternoon->session().choice()) {
            const auto &session = r.afternoon->session();
            r.show.emplace(session.history(), session.record());
            return programCard();
        }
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

// The label is a local decision over a completed take. Keep the score
// available for replay, even after backing out of a replacement.
inline void labelChoice(int index) {
    if (!run->room->choose(index))
        return;
    run->cursor = 0;
    if (run->room->page() == garage::label::Page::Results) {
        run->cut(Part::Take);
        screen = Results;
    }
}

inline void backPanel() {
    if (run->part == Part::Label)
        return labelChoice(0);
    if (run->part == Part::Listen)
        return stopPassage();
    if (run->part == Part::Sabara || run->part == Part::Dario ||
        run->part == Part::Favor || run->part == Part::Cable)
        return sabaraChoice(std::nullopt);
    if (run->part == Part::Receipt || run->part == Part::Travel || run->part == Part::Festival)
        return afterShow(std::nullopt);
    exitPreview();
}

inline void choose(int index) {
    auto &r = *run;
    const auto card = r.panel();
    if (index < 0 || index >= card.count())
        return;
    if (r.part == Part::Listen)
        return stopPassage();
    if (r.part == Part::Receipt || r.part == Part::Travel || r.part == Part::Festival)
        return afterShow(index);
    if (r.part == Part::Label)
        return labelChoice(index);
    if (r.part == Part::Tape) {
        if (card.command(index) == betimui::Command::Back)
            return exitPreview();
        return startTape(betimui::garageTapeCut(index));
    }
    if (r.part == Part::Program) {
        if (card.command(index) == betimui::Command::Back)
            return exitPreview();
        return startTrack();
    }
    if (r.part == Part::Payment)
        return paymentChoice(index);
    if (r.part == Part::Sabara || r.part == Part::Dario ||
        r.part == Part::Favor || r.part == Part::Cable)
        return sabaraChoice(index);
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
    if (r.part == Part::Listen) {
        if (!sound.snapshot().active)
            stopPassage();
        return;
    }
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
    if (run->part == Part::Take) {
        if (a == Triangle && run->room->review()) {
            run->cut(Part::Label);
            screen = Tour;
            return;
        }
        if (a == Restart || a == Square)
            return startTape();
        if (a == OK)
            return tapeCard();
        return;
    }
    if (a != OK && a != Restart)
        return;
    if (run->part == Part::ContractSong)
        return finishTrack();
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
    if (run->part == Part::Listen)
        return betimui::drawLiaFocus(*run->review, run->entry, std::clamp(sound.snapshot().now, 0, 5999),
                                    run->cursor, profile, show::animated);
    auto card = run->panel();
    if (run->part == Part::Scene && run->sequence->readyForOpening())
        card.title = "ABERTURA   /   ASFALTO";
    betimui::draw(card, run->cursor, profile);
    if (simulating())
        betimui::drawSeteAdjustments();
}
} // namespace tour::preview
