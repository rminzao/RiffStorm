#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/input/focus.h"
#include "../src/input/lane_events.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using rhythm::Keys;
using rhythm::Session;
constexpr SDL_JoystickID pad = 8;

// SDL timestamps may wrap during the pause. Feed the same calibrated
// position and age that the host supplies, without polling a real device.
struct Live {
    Session game;
    input::LaneEvents lanes;
    input::Focus focus;
    Match<Session> match;
    Uint32 origin = 0xffff9800u;
    SDL_JoystickID active = pad;

    Session &reset(const Chart &notes, int level) {
        game.reset(notes, level, 0, false, true);
        return game;
    }
    Live(const Chart &notes, int level, Arrangement version)
        : match(reset(notes, level), 100, 2019u, true, version, true, true, true) {}

    void frame(int ms) { lanes.advance(match, ms, origin + ms, lanes.keyboardHeld, lanes.padHeld); }

    void key(int ms, int lane, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.keysym.scancode = input::keys[lane];
        e.common.timestamp = origin + ms;
        lanes.push(e, active);
    }

    void trigger(int ms, SDL_JoystickID id, bool down) {
        SDL_Event e{};
        e.type = SDL_CONTROLLERAXISMOTION;
        e.caxis.axis = SDL_CONTROLLER_AXIS_TRIGGERLEFT;
        e.caxis.value = input::trigger + int(down);
        e.caxis.which = id;
        e.common.timestamp = origin + ms;
        lanes.push(e, active);
    }

    void shoulder(int ms, bool down) {
        SDL_Event e{};
        e.type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
        e.cbutton.which = active;
        e.common.timestamp = origin + ms;
        lanes.push(e, active);
    }

    void arm(int stamp, int dispatched) {
        SDL_Event e{};
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_Y;
        e.cbutton.which = active;
        e.common.timestamp = origin + stamp;
        if (!focus.suppressed()) {
            lanes.push(e, active);
            match.enqueue(dispatched - input::age(origin + dispatched, e.common.timestamp), Command::Arm);
        }
    }

    void prefix(const CutWindow &plan, bool keep) {
        for (size_t i = 0; i < game.notes.size() && game.notes[i].t <= plan.armAt;) {
            const int stamp = game.notes[i].t;
            int release = stamp + 40;
            const auto begin = i;
            do {
                const auto &n = game.notes[i++];
                key(stamp, n.l, true);
                release = max(release, stamp + n.d);
            } while (i < game.notes.size() && game.notes[i].t == stamp);
            if (!keep || stamp != plan.armAt)
                for (auto j = begin; j < i; ++j)
                    key(release, game.notes[j].l, false);
            frame(release);
        }
        frame(plan.armAt + 800);
        check(match.cutAvailable() && game.mistakes == 0 && !game.broken, "Frase de carga perdida");
    }

    void interrupt(int at, bool disconnect, bool held, int delay = 0) {
        SDL_Event e{};
        if (disconnect) {
            e.type = SDL_CONTROLLERDEVICEREMOVED;
            e.cdevice.which = active;
        } else {
            e.type = SDL_WINDOWEVENT;
            e.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
        }
        e.common.timestamp = origin + at;
        check(focus.interrupted(e, active), "Pausa automática ausente");
        const int now = at + delay;
        const int age = input::age(origin + now, e.common.timestamp);
        frame(now - age);
        match.pause();
        focus.ignoreBatch = true;
        const auto frozen = match.duel.view(Player);
        arm(at, now);
        frame(now + 5000);
        check(frozen.paused && match.duel.view(Player) == frozen && match.duel.time() == at,
              "O corte avançou sem foco");
        focus.nextBatch();
        if (disconnect) {
            ++active;
        } else {
            e.type = SDL_WINDOWEVENT;
            e.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
            check(!focus.interrupted(e, active) && focus.suppressed(), "Foco reabriu o lote de entrada");
            arm(at, now);
            focus.nextBatch();
        }
        origin += 5000;
        check(!focus.suppressed(), "Nova confirmação bloqueada");
        // Mirror the host's reset. The physical snapshot after focus returns
        // is independent of the last edge observed before the interruption.
        lanes.reset(nullptr);
        lanes.keyboardHeld = Keys{held};
        match.resume(lanes.merged());
        check(game.held == lanes.merged(), "Retomada sem sincronizar o controle");
    }
};

enum class Path { Reentry, Held, Replacement, BeforePause, Late, None, DoubleArm, DelayedFocus };

void verify(const Chart &notes, int level, Arrangement version, const CutWindow &plan, Path path) {
    const int pause = plan.armAt + 1000, first = plan.notes[0].t, second = plan.notes[1].t;
    const bool reentry = path == Path::Reentry;
    const bool replacement = path == Path::Replacement;
    const bool held = path == Path::Held;
    const bool delayed = path == Path::DelayedFocus;
    const bool reserve = path != Path::None && path != Path::Late;
    const bool miss = reentry || held || delayed;
    Live live(notes, level, version);
    live.origin = 0u - unsigned(first) - 5000;
    live.prefix(plan, held || replacement);
    auto &match = live.match;
    const auto *cut = match.cutAttempt();
    check(cut && cut->state() == CutState::Ready, "Sem oferta de corte");
    if (path == Path::BeforePause || delayed)
        live.arm(pause - 1, pause);
    live.interrupt(pause, replacement, held || reentry, delayed ? 1250 : 0);
    check(cut->state() == (path == Path::BeforePause || delayed ? CutState::Reserved : CutState::Ready) &&
              !cut->hits() && !cut->misses() && match.duel.view(Player).charges == 2,
          "Reserva da pausa perdida ou comando aceito sem foco");

    if (reentry) {
        // No new L2 after resuming. The first frame contains an old Arm
        // and no L1 pickup. A stale Match::physical used to release L2
        // internally and award the still-held button at the first pick.
        live.arm(pause + 10, first);
        live.frame(first);
        check(cut->state() == CutState::Reserved && !cut->hits() && live.game.mistakes == 1,
              "L2 em repouso virou uma palhetada na retomada");
        live.key(first + 20, 0, false);
    } else if (delayed) {
        // The host may have stopped audio later than the SDL focus event.
        // It is advancing song time here, not wall time spent on pause.
        live.frame(pause + 1250);
        check(cut->misses() == 1 && match.duel.view(Player).charges == 2,
              "A primeira perda deve aguardar a segunda decisão");
    } else {
        if (replacement || held) {
            live.arm(pause + 10, pause + 12);
            live.frame(pause + 12);
            check(live.game.mistakes == 0 && cut->state() == CutState::Reserved,
                  "A troca de controle simulou um toque");
        }
        live.shoulder(first - 500, true);
        if (path == Path::Late) {
            live.frame(first - 400);
            live.arm(pause, first);
            live.arm(plan.reserveUntil, first);
        }
        if (path == Path::DoubleArm) {
            live.arm(plan.reserveUntil - 1, first);
            live.arm(plan.reserveUntil - 1, first);
        }
        live.shoulder(first - 120, false);
        if (replacement) {
            live.trigger(first - 70, pad, true);
            live.trigger(first - 50, pad, false);
        }
        // When the previous keyboard A remains held, L2 on the pad is
        // the same physical colour. It cannot manufacture a second edge.
        live.trigger(first, live.active, true);
        live.trigger(first + 30, live.active, false);
        if (held)
            live.key(first + 40, 0, false);
    }
    live.shoulder(second, true);
    live.shoulder(second + 30, false);
    live.frame(second + 180);
    const auto view = match.duel.view(Player);
    const auto result = !reserve ? CutResult::None : miss ? CutResult::Failed : CutResult::Interrupted;
    check(view.cut == result && view.charges == (miss ? 1 : 2) && !live.game.broken &&
              live.game.mistakes == int(miss) + int(delayed || reentry) && live.lanes.pending.empty(),
          "Acerto, falha ou gasto de carga indevido");
    check(cut->state() == (!reserve ? CutState::Expired
                           : miss   ? CutState::Failed
                                    : CutState::Interrupted) &&
              cut->hits() == (reserve ? 2 - int(miss) : 0) && cut->misses() == int(miss),
          "Registro do corte divergente das teclas");
    live.frame(second + 180);
    check(view == match.duel.view(Player), "Quadro repetido duplicou a cobrança");

    const int start = plan.armAt - Duel::armAt;
    for (int at : {plan.defenseAt, start + 12500, start + 13500}) {
        auto it = lower_bound(notes.begin(), notes.end(), Note{at, 0, 0});
        check(it != notes.end() && it->t == at, "Ataque de defesa ausente");
        live.key(at, it->l, true);
        live.key(at + 40, it->l, false);
    }
    live.frame(start + Duel::previewAt);
    const auto guard = match.duel.view(Player);
    check(guard.defense == (!reserve ? Defense::Reverse
                            : miss   ? Defense::Block
                                     : Defense::None) &&
              guard.charges == (reserve && !miss ? 2 : 1) && guard.cut == result,
          "A defesa repetiu ou perdeu o custo");
    const int impact = start + Duel::impactAt;
    check(live.game.button(0, first) == 0 && live.game.button(0, impact) == 0 &&
              match.duel.mapping(Rival, impact).inverted == (!reserve && start == Duel::introMs),
          "Disposição dos botões mudou fora do efeito");
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto chart = song.load(level, true);
        checkRehearsalChart(chart, level, version);
        const auto notes = roundChart(chart, version);
        for (int round = 0; round < Duel::rounds(version); round += 2) {
            auto plan = planCut(notes, level, round, version);
            check(plan.has_value(), "Falta uma passagem para o corte");
            for (auto path : {Path::Reentry, Path::Held, Path::Replacement, Path::BeforePause, Path::Late,
                              Path::None, Path::DoubleArm, Path::DelayedFocus})
                verify(notes, level, version, *plan, path);
        }
    }
    cout << "Input OK " << Duel::rounds(version) << " rounds\n";
}
} // namespace

int main(int argc, char **argv) {
    try {
        run(argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal);
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
