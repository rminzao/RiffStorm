#pragma once
// Runs with a virtual pad and the dummy SDL audio driver. Exercise actual
// screen transitions in an isolated setlist built from the Betim score.
void testDuel() {
    using battle::Outcome;
    using battle::Side;
    input::Focus focus;
    SDL_Event e{};
    e.type = SDL_CONTROLLERDEVICEREMOVED;
    e.cdevice.which = 42;
    check(!focus.interrupted(e, 41) && focus.interrupted(e, 42), "Controle ativo trocado");
    e.type = SDL_WINDOWEVENT;
    e.window.event = SDL_WINDOWEVENT_FOCUS_LOST;
    check(focus.interrupted(e, -1) && focus.suppressed(), "Sem foco");
    focus.nextBatch();
    SDL_Event blocked{};
    blocked.type = SDL_KEYDOWN;
    blocked.key.keysym.sym = SDLK_F11;
    check(!focus.dispatchCommon(blocked), "F11 sem foco");
    blocked.type = SDL_CONTROLLERDEVICEADDED;
    check(focus.dispatchCommon(blocked), "Reconectar sem foco");
    e.window.event = SDL_WINDOWEVENT_FOCUS_GAINED;
    check(!focus.interrupted(e, -1) && focus.suppressed(), "Ações na fila de pausa");
    blocked.type = SDL_MOUSEBUTTONDOWN;
    blocked.button.button = SDL_BUTTON_LEFT;
    check(!focus.dispatchCommon(blocked), "Clique de reativação");
    focus.nextBatch();
    check(!focus.suppressed() && focus.dispatchCommon(blocked), "Nova confirmação");
    loadList();
    auto found =
        find_if(songs.begin(), songs.end(), [](const auto &s) { return s.dir.filename() == L"Betim"; });
    check(found != songs.end(), "Falta a faixa de ensaio");
    sel = int(found - songs.begin());
    diff = 2;
    offset = videoOffset = 0;
    const J before = prefs;
    auto frame = [&](int t, const char *name) {
        sound.seek(t);
        draw();
        shot(name);
    };
    draw();
    shot("duelo-lista");
    handle(Pause);
    sound.run(false);
    check(screen == Play && rehearsal && !tour::playing, "Abrir duelo");
    frame(3500, "duelo-intro");
    sound.seek(0);
    handle(Pause);
    check(screen == Paused && rehearsal->duel.view(Side::Player).paused, "Pausar duelo");
    pick = 2;
    handle(OK);
    check(shakeStrength == 0 && !game.practice, "Tremor desligado");
    handle(Triangle);
    check(!returnPower, "Defesa sem devolução");
    draw();
    shot("duelo-pausa");
    handle(Triangle);
    handle(Pause);
    sound.run(false);
    check(screen == Play && !rehearsal->duel.view(Side::Player).paused, "Retomar duelo");
    // Deliberately miss all three guards in the first round to inspect the mirror.
    bool defend = false;
    size_t i = 0;
    auto until = [&](int ms) {
        while (i < game.notes.size() && game.notes[i].t <= ms) {
            const int t = game.notes[i].t;
            rehearsal->step(t - 20, {});
            rhythm::Keys keys{};
            while (i < game.notes.size() && game.notes[i].t == t) {
                if (defend || t < 28000 || t >= 30000)
                    keys[game.button(game.notes[i].l, t)] = true;
                ++i;
            }
            rehearsal->step(t, keys);
        }
        rehearsal->step(ms, game.held);
    };
    until(27000);
    check(rehearsal->duel.view(Side::Player).warning, "Aviso da oponente");
    frame(27000, "duelo-defesa");
    until(31000);
    check(rehearsal->duel.mapping(Side::Player, 34000).inverted, "Inversão confirmada");
    frame(31000, "duelo-aviso");
    until(33970);
    check(game.receptorButton(1, 33970) == game.button(1, 34000), "Rótulo antecipado");
    frame(33970, "duelo-espelho");
    until(34100);
    frame(34100, "duelo-inversao");
    until(56000);
    frame(56000, "duelo-escolha");
    until(57999);
    sound.seek(57999);
    handle(Left);
    handle(Triangle);
    handle(Pause);
    check(screen == Paused && rehearsal->duel.time() == 57999, "Comando antes da pausa");
    check(rehearsal->duel.view(Side::Player).power == battle::Power::Invert, "Armar com Triângulo");
    handle(Pause);
    sound.run(false);
    until(80000);
    update();
    check(screen == Results && rehearsal->result() != Outcome::Playing && prefs == before,
          "Resultado sem recorde");
    draw();
    shot("duelo-final");
    mx = 800;
    my = 735;
    click(false);
    check(screen == Results, "Clique entre os botões");
    mx = 600;
    my = 700;
    click(false);
    sound.run(false);
    check(screen == Play && rehearsal->duel.time() == 0 && game.hits == 0 && !game.failed, "Revanche");
    rehearsal->step(79999, {});
    update();
    check(screen == Results && rehearsal->result() == Outcome::Loss && prefs == before, "Derrota");
    draw();
    shot("duelo-derrota");
    handle(Back);
    check(screen == Setlist && !rehearsal && prefs == before && !tour::pending, "Retorno do duelo");
    // A complete first guard and the existing 2019 tape return the extra
    // pick to L1 in the Insano second round. Tap it through the SDL queue.
    diff = 4;
    returnPower = false;
    defend = true;
    for (bool press : {true, false}) {
        i = 0;
        handle(Pause);
        sound.run(false);
        check(screen == Play && rehearsal && rehearsal->extraAvailable(), "Mapa sem palhetada extra");
        until(56500);
        sound.seek(56500);
        handle(Right);
        handle(Right);
        rehearsal->step(56500, game.held);
        check(rehearsal->selected == battle::Power::Difficulty, "Seleção de dificuldade");
        if (press)
            frame(56500, "duelo-selecao-extra");
        handle(Triangle);
        until(61999);
        check(!rehearsal->extraNote(Side::Player) && !rehearsal->extraNote(Side::Rival),
              "Palhetada antes da devolução");
        until(62000);
        const auto extra = rehearsal->extraNote(Side::Player);
        check(extra && extra->l == 1 && extra->t == 67500 && !extra->d &&
                  !rehearsal->extraNote(Side::Rival), "Palhetada na pista errada");
        if (press)
            frame(62000, "duelo-previa-extra");
        until(66900);
        rehearsal->step(67000, {});
        if (press) {
            frame(67000, "duelo-palhetada");
            handle(Pause);
            check(screen == Paused && rehearsal->extraNote(Side::Player) == extra, "Pausa perdeu a extra");
            handle(Pause);
            sound.run(false);
        }
        const int misses = game.mistakes, streak = game.combo, count = game.hits;
        const int health = game.hp, score = game.score, attacks = rehearsal->attacks(Side::Player);
        const int end = press ? extra->t : extra->t + game.window() + 1;
        if (press) {
            SDL_Event shoulder{};
            shoulder.type = SDL_CONTROLLERBUTTONDOWN;
            shoulder.cbutton.which = 42;
            shoulder.cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
            shoulder.common.timestamp = SDL_GetTicks();
            laneEvents.push(shoulder, 42);
        }
        sound.seek(end);
        handle(Pause);
        check(screen == Paused && !rehearsal->extraNote(Side::Player) &&
                  game.mistakes == misses + !press && game.combo == (press ? streak + 1 : 0) &&
                  game.hits == count && game.score == score && rehearsal->attacks(Side::Player) == attacks + press &&
                  game.hp == (press ? min(100, health + 2) : health - rhythm::rules[diff].penalty),
              "Julgamento duplicado ou ausente na palhetada");
        check(game.msg == (press ? "EXTRA PERFEITA!" : "PERDEU A EXTRA") && !extraFeedback(),
              "Feedback da palhetada repetido");
        handle(Pause);
        sound.run(false);
        frame(end + 60, press ? "duelo-extra-acerto" : "duelo-extra-erro");
        rehearsal->step(end + 60, {});
        until(80000);
        update();
        check(screen == Results && prefs == before, "Poder alterou recordes");
        handle(Back);
        check(screen == Setlist && !rehearsal, "Fim da rodada extra");
    }
    handle(OK);
    sound.run(false);
    check(screen == Play && !rehearsal && game.button(0, 34000) == 0, "Partida comum");
}
