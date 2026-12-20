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
    bool defend = false, skipRepair = false, singleCharge = false, missCut = false;
    bool leaveSpace = false, threePicks = false;
    size_t i = 0;
    auto until = [&](int ms) {
        while (i < game.notes.size() && game.notes[i].t <= ms) {
            const int t = game.notes[i].t;
            rehearsal->step(t - 20, {});
            rhythm::Keys keys{};
            // The Insano charging phrase has six attacks per bar. Omit
            // every fourth attack to earn the quota but never a streak.
            const int phrase = t - (t < 48000 ? 16000 : 48000);
            const bool rest = singleCharge && phrase >= 0 && phrase < 8000 &&
                              (phrase % 4000 == 750 || phrase % 4000 == 2250 || phrase % 4000 == 3750);
            // Make room for recovery through missed notes, never by setting HP.
            const bool omit = leaveSpace && ((t >= 54250 && t < 56000) || (t >= 66000 && t < 70000) ||
                                             (threePicks && t == 73500));
            while (i < game.notes.size() && game.notes[i].t == t) {
                if (!rest && !omit && (defend || t < 28000 || t >= 30000) && !(skipRepair && t == 66500) &&
                    !(missCut && t == 26500))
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
    until(28800);
    check(rehearsal->guardLost() && !rehearsal->guardMarks(), "Escudo ativo sem chance de bloqueio");
    frame(28800, "duelo-sem-bloqueio");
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
    // The two pickups belong to the chart. An optional reservation must
    // settle before the shield, even if no frame was drawn in between.
    diff = 4;
    returnPower = true;
    defend = true;
    for (int mode : {0, 1, 2}) {
        using battle::CutResult;
        using battle::CutState;
        const bool late = mode == 2;
        missCut = mode == 1;
        i = 0;
        handle(Pause);
        sound.run(false);
        until(25000);
        const auto &duel = rehearsal->duel;
        const auto *cut = rehearsal->cutAttempt();
        auto player = [&] { return duel.view(Side::Player); };
        auto caption = [&] {
            return showduel::cutCue(*cut, duel, true, 0, bool(pad), false, rehearsal->cutPending());
        };
        check(cut && rehearsal->cutAvailable() && player().charges == 2 && caption().visible() &&
                  player().power == battle::Power::Invert && player().target == Side::Player,
              "Faltou a janela de Curto-circuito");
        if (mode == 0)
            frame(25000, "duelo-corte-oferta");
        const int at = late ? cut->plan().reserveUntil : 25000;
        if (late)
            until(at);
        sound.seek(at);
        SDL_Event command{};
        if (missCut) {
            command.type = SDL_KEYDOWN;
            command.key.keysym.sym = SDLK_p;
        } else {
            command.type = SDL_CONTROLLERBUTTONDOWN;
            command.cbutton.which = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
            command.cbutton.button = SDL_CONTROLLER_BUTTON_Y;
        }
        command.common.timestamp = SDL_GetTicks();
        dispatch(command, focus);
        rehearsal->step(at, game.held);
        check(player().charges == 2 && !rehearsal->cutAvailable() &&
                  cut->state() == (late ? CutState::Expired : CutState::Reserved),
              "Reserva de corte ignorada ou debitada antes da hora");
        if (mode == 0) {
            frame(25000, "duelo-corte-reserva");
            // Simulate a queued focus loss that crossed the first pickup.
            sound.seek(26250);
            pauseRound(1250);
            check(sound.now() == 25000 && duel.time() == 25000 && screen == Paused && cut->paused() && !caption().visible(), "Reserva durante pausa");
            handle(Pause);
            sound.run(false);
            check(!cut->paused() && cut->state() == CutState::Reserved, "Reserva não sobreviveu à pausa");
        }
        until(26000);
        if (late) {
            check(!rehearsal->guardLost() && rehearsal->guardMarks(), "Defesa disponível sem a dupla");
            frame(26000, "duelo-apos-dupla");
        }
        if (!late)
            check(cut->hits() == 1 && cut->state() == CutState::Reserved, "Primeira palhetada de corte");
        if (mode == 0) {
            frame(26000, "duelo-corte-primeira");
            rehearsal->step(26050, {});
            check(i < game.notes.size() && game.notes[i].t == 26500 && game.notes[i].l == 1,
                  "Segunda nota de corte inesperada");
            ++i; // Tap the real L1 early. Do not replay it on its nominal beat.
            rehearsal->step(26400, {false, true});
            rehearsal->step(26420, {});
            until(26430);
            check(rehearsal->cutPending() && cut->hits() == 1 &&
                      caption().instruction == "Toque recebido. Aguarde.",
                  "O corte pediu para tocar duas vezes");
            frame(26430, "duelo-corte-pendente");
        }
        until(26700);
        check(!rehearsal->cutPending(), "Toque pendente depois do julgamento");
        check(player().cut == (late ? CutResult::None : missCut ? CutResult::Failed : CutResult::Interrupted) &&
                  player().charges == (missCut ? 1 : 2) && caption().visible() != late,
              "Desfecho ou custo do corte incorreto");
        if (!late)
            frame(26700, missCut ? "duelo-corte-falha" : "duelo-corte-sucesso");
        until(28000);
        check(!caption().visible(), "O cartão encobriu o compasso de defesa");
        const auto marks = rehearsal->guardMarks();
        if (mode == 0)
            check(!marks, "Escudos de um ataque já cortado");
        else
            check(marks && marks->defender == Side::Player && marks->canReverse == late &&
                      marks->notes[0].t == 28000 && marks->notes[1].t == 28500 && marks->notes[2].t == 29500,
                  "Escudo ou devolução não confere com o corte");
        if (missCut)
            frame(28000, "duelo-corte-bloqueio");
        if (mode != 0) {
            // Inspect the very same green pick, at the same position.
            // Only the camera speed changes for these two screenshots.
            until(28400);
            const int scroll = game.scroll;
            game.scroll = 85;
            frame(28400, missCut ? "duelo-escudo-simples" : "duelo-escudo-duplo");
            game.scroll = scroll;
            until(28800);
            check(bool(rehearsal->guardMarks()) == late, "Último escudo sem possibilidade de devolução");
        }
        until(30000);
        const auto expected = late ? battle::Defense::Reverse
                            : missCut ? battle::Defense::Block : battle::Defense::None;
        check(player().defense == expected && player().charges == (mode == 0 ? 2 : 1) &&
                  !duel.mapping(Side::Player, 34000).inverted &&
                  duel.mapping(Side::Rival, 34000).inverted == late,
              "O corte interferiu na defesa ou cobrou duas vezes");
        until(34100);
        check(game.button(0, 34100) == 0 && prefs == before, "Inversão fantasma ou recorde no corte");
        sound.seek(34100);
        handle(Pause);
        pick = 3;
        handle(OK);
        check(screen == Setlist && !rehearsal && prefs == before, "Saída do corte");
    }
    missCut = false;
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
        check(extra && extra->l == 1 && extra->t == 67500 && !extra->d && !rehearsal->extraNote(Side::Rival),
              "Palhetada na pista errada");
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
        check(screen == Paused && !rehearsal->extraNote(Side::Player) && game.mistakes == misses + !press &&
                  game.combo == (press ? streak + 1 : 0) && game.hits == count && game.score == score &&
                  rehearsal->attacks(Side::Player) == attacks + press &&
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
    // A buffered L1 becomes due at the exact instant a stray L2
    // knocks out the player. The pending reward cannot revive the bar.
    i = 0;
    handle(Pause);
    sound.run(false);
    until(56500);
    sound.seek(56500);
    for (int n = 0; n < 3; ++n)
        handle(Right);
    rehearsal->step(56500, game.held);
    handle(Triangle);
    until(61999);
    rehearsal->step(62000, {});
    rehearsal->step(67000, {});
    check(game.hp == 2 && game.mistakes == 14 && rehearsal->extraNote(Side::Player),
          "A volta de Jô não deixou a palhetada pendente");
    const int priorAttacks = rehearsal->attacks(Side::Player);
    rehearsal->step(67450, {false, true});
    rehearsal->step(67500, {true, true});
    sound.seek(67500);
    update();
    check(screen == Results && rehearsal->result() == Outcome::Loss && game.failed && game.hp == 0 &&
              !game.combo && rehearsal->attacks(Side::Player) == priorAttacks && game.msg == "ERROU!" &&
              prefs == before,
          "O nocaute pagou bônus, perdeu o aviso ou gravou dados");
    draw();
    shot("duelo-eliminacao");
    handle(Back);
    check(screen == Setlist && !rehearsal, "Saída após nocaute");
    // The same seed returns the broken string to the player. The two
    // normal chart notes repair it. No second judge, gesture or hold.
    const bool hasGuitar = !sound.guitar.samples.empty();
    using State = battle::StringState;
    for (bool miss : {false, true}) {
        i = 0;
        skipRepair = miss;
        handle(Pause);
        sound.run(false);
        check(screen == Play && rehearsal && rehearsal->stringAvailable() == hasGuitar,
              "Corda rompida sem guitarra isolada");
        until(56500);
        sound.seek(56500);
        handle(Left);
        handle(Left);
        rehearsal->step(56500, game.held);
        if (!hasGuitar) {
            check(rehearsal->selected == battle::Power::Improv, "Opção sem pista de guitarra");
            handle(Pause);
            pick = 3;
            handle(OK);
            check(screen == Setlist && !rehearsal, "Saída do duelo sem guitarra");
            break;
        }
        check(rehearsal->selected == battle::Power::String, "Seleção de corda");
        if (!miss)
            frame(56500, "duelo-corda-selecao");
        handle(Triangle);
        until(62000);
        auto string = [&] { return rehearsal->stringEffect().view(Side::Player); };
        check(string().warning() && string().lane == 0 &&
                  rehearsal->stringEffect().view(Side::Rival).state == State::Hidden,
              "Devolução de corda no lado errado");
        if (!miss)
            frame(62000, "duelo-corda-aviso");
        until(66000);
        check(string().altered() && string().hits == 1, "Primeira palhetada de reparo");
        const int mistakes = game.mistakes, hits = game.hits;
        sound.seek(66100);
        handle(Pause);
        check(screen == Paused && string().altered(), "Pausa perdeu a corda");
        handle(Pause);
        sound.run(false);
        until(66200);
        if (!miss)
            frame(66200, "duelo-corda-quebrada");
        until(66750);
        check(game.mistakes == mistakes + miss && game.hits == hits + !miss &&
                  string().state == (miss ? State::Broken : State::Repaired),
              "Contagem dupla no reparo");
        frame(66750, miss ? "duelo-corda-erro" : "duelo-corda-reparada");
        until(70000);
        check(string().restoredAt == (miss ? 70000 : 66500) && !string().altered(),
              "Duração da corda incorreta");
        if (miss) {
            frame(70000, "duelo-corda-automatica");
            until(71600);
            check(!showduel::stringRepairCue(rehearsal->stringEffect(), Side::Player, 71600).visible(),
                  "Aviso ultrapassou a frase");
        }
        until(80000);
        update();
        check(screen == Results && prefs == before, "A corda alterou recordes");
        handle(Back);
        check(screen == Setlist && !rehearsal, "Saída após reparo");
    }
    // In the second round the 2019 tape returns the steal. A single
    // charge has already been spent arming, so the reversal must refund
    // both musicians. With two charges, the last one changes hands.
    skipRepair = false;
    for (bool refund : {false, true}) {
        singleCharge = refund;
        returnPower = refund;
        i = 0;
        handle(Pause);
        sound.run(false);
        check(screen == Play && rehearsal && rehearsal->stealAvailable(), "Roubo indisponível");
        until(56500);
        sound.seek(56500);
        handle(Right);
        handle(Right);
        rehearsal->step(56500, game.held);
        const auto &duel = rehearsal->duel;
        auto card = [&] { return showduel::stealCue(rehearsal->lastSteal(), duel); };
        const auto offer = rehearsal->stealPreview();
        const auto risk = showduel::stealPreviewCue(duel, true);
        check(rehearsal->selected == battle::Power::Steal && offer.canArm() && offer.reverse &&
                  offer.now.total[0] == (refund ? 1 : 2) && risk.visible() && risk.balances == offer.now.total,
              "Saldos na escolha do roubo");
        frame(56500, refund ? "duelo-roubo-ultima" : "duelo-roubo-escolha");
        handle(Triangle);
        until(58000);
        check(!showduel::stealPreviewCue(duel, true).visible() && !card().visible() &&
                  duel.view(Side::Player).charges == offer.paid.total[0],
              "Custo incorreto ao armar o roubo");
        until(62000);
        check(duel.view(Side::Player).defense == battle::Defense::Reverse && !rehearsal->lastSteal(),
              "Devolução de roubo antes do impacto");
        if (!refund)
            frame(62000, "duelo-roubo-aviso");
        until(65999);
        check(!rehearsal->lastSteal() && !card().visible(), "Cobrança antecipada do roubo");
        until(66000);
        const auto receipt = rehearsal->lastSteal();
        check(receipt && receipt == offer.reverse && receipt->at == 66000 && card().visible() &&
                  card().balances == receipt->after.total &&
                  duel.view(Side::Player).charges == receipt->after.total[0] &&
                  duel.view(Side::Rival).charges == receipt->after.total[1],
              "Relógio, projeção ou saldo divergente no roubo");
        if (refund) {
            check(receipt->result == battle::TransferResult::NoFreeCharge && receipt->after == offer.now &&
                      receipt->attackRefund == battle::ChargeRefund::Returned &&
                      receipt->reverseRefund == battle::ChargeRefund::Returned,
                  "Reembolso do roubo incompleto");
        } else
            check(receipt->result == battle::TransferResult::Moved && receipt->victim == Side::Player &&
                      receipt->after.total[0] == 0,
                  "A carga do jogador não foi transferida");
        frame(66000, refund ? "duelo-roubo-reembolso" : "duelo-roubo-impacto");
        handle(Pause);
        check(screen == Paused && !card().visible(), "Recibo do roubo durante a pausa");
        handle(Pause);
        sound.run(false);
        until(69999);
        check(card().visible() && rehearsal->lastSteal() == receipt, "Roubo repetido após pausa");
        until(70000);
        check(!card().visible(), "Recibo de roubo fora da janela");
        until(80000);
        update();
        check(screen == Results && prefs == before, "O roubo alterou recordes");
        handle(Back);
        check(screen == Setlist && !rehearsal, "Fim do roubo");
    }
    // Same short Betim recording, three possible responses from the 2019 tape.
    singleCharge = returnPower = false;
    for (const auto &[level, missReply] :
         {pair{0, false}, pair{2, false}, pair{4, false}, pair{4, true}}) {
        diff = level;
        i = 0;
        handle(Pause);
        sound.run(false);
        until(56500);
        sound.seek(56500);
        handle(Right);
        rehearsal->step(56500, game.held);
        check(rehearsal->selected == battle::Power::Riff, "Seleção do riff");
        handle(Triangle);
        until(61999);
        check(!rehearsal->riffCall(), "O riff antecipou a defesa");
        until(66500);
        auto call = rehearsal->riffCall();
        if (level == 2)
            check(!call, "Riff bloqueado ainda aparece");
        else if (!missReply) {
            check(call && call->target == (level ? Side::Player : Side::Rival) &&
                      call->startsAt == 70000 && call->endsAt == 74000 && call->restOnThree &&
                      call->notes[0].t == 70000 && call->notes[1].t == (level ? 70500 : 71500),
                  "Aviso de resposta errado");
            frame(66500, level ? "duelo-riff-voce" : "duelo-riff-jo");
            handle(Pause);
            check(!rehearsal->riffCall(), "Chamada na pausa");
            handle(Pause);
            sound.run(false);
            check(rehearsal->riffCall() == call, "Retomar perdeu a chamada");
        }
        if (level != 4) {
            until(70000);
            check(!rehearsal->riffCall() && !rehearsal->riffResponse(), "Resposta sem alvo humano");
        } else {
            using battle::RiffGoal;
            auto reply = [&](int hits, RiffGoal goal) {
                const auto cue = rehearsal->riffResponse();
                check(!rehearsal->riffCall() && cue && cue->goal == goal &&
                          rehearsal->duel.view(Side::Player).replyHits == hits,
                      "Meta do riff divergente");
            };
            check(call && call->target == Side::Player && !rehearsal->riffResponse(),
                  "Resposta antes da devolução ou durante a chamada");
            if (missReply) {
                // Only the smoke's input cursor skips R2 and L1. Leave the
                // chart untouched and let both real note windows expire.
                until(69500);
                rehearsal->step(69540, {});
                while (i < game.notes.size() && game.notes[i].t < call->notes[2].t)
                    ++i;
                until(70750);
                reply(0, RiffGoal::OutOfReach);
                frame(70750, "duelo-riff-perdida");
            } else {
                until(70000);
                reply(1, RiffGoal::Open);
                frame(70000, "duelo-riff-resposta");
                until(70500);
                rehearsal->step(70540, {});
                until(71100);
                reply(2, RiffGoal::Open);
                check(rehearsal->riffResponse()->restOnThree, "Faltou o terceiro tempo vazio");
                frame(71100, "duelo-riff-tres");
                until(72175);
                reply(3, RiffGoal::Met);
                frame(72175, "duelo-riff-atingida");
            }
            until(73999);
            reply(missReply ? 2 : 4, missReply ? RiffGoal::OutOfReach : RiffGoal::Met);
            check(!rehearsal->duel.view(Side::Player).bonus, "Bônus antes do fim da resposta");
            until(74000);
            check(!rehearsal->riffResponse() &&
                      rehearsal->duel.view(Side::Player).bonus == (missReply ? 0 : 4),
                  "Fechamento incorreto do riff");
        }
        until(80000);
        update();
        check(screen == Results && prefs == before, "O riff gerou recorde");
        handle(Back);
        check(screen == Setlist && !rehearsal, "Saída do riff");
    }
    // Keep Insano and the 2019 replay from the last riff case. No selector input.
    {
        i = 0;
        handle(Pause);
        sound.run(false);
        check(screen == Play && rehearsal && diff == 4 && rehearsal->selected == battle::Power::Shake,
              "O duelo não começou com Tremor no Insano");
        auto tremor = [&] { return battle::cue(rehearsal->duel, battle::Device::DualSense); };
        until(56500);
        sound.seek(56500);
        handle(Triangle);
        until(62000);
        const auto warning = tremor();
        check(warning.view.defense == battle::Defense::Reverse && warning.view.target == Side::Player &&
                  warning.title == "JÔ DEVOLVEU" && warning.instruction == "ACERTE OS 2 PRIMEIROS ATAQUES",
              "Faltou a meta do Tremor devolvido");
        until(65999);
        check(i < game.notes.size() && game.notes[i].t == 66000 && game.notes[i].l == 3,
              "Primeira palhetada do Tremor fora do mapa");
        ++i; // Skip only R2 in the smoke input. The real note must expire.
        rehearsal->step(66000, {});
        until(66250);
        const auto lost = tremor();
        check(lost.view.active && lost.view.staticEdges && lost.view.shakeMisses == 1 &&
                  lost.instruction == "SIGA A MÚSICA",
              "Tremor pediu um ataque impossível");
        frame(66250, "duelo-tremor-perdido");
        handle(Restart);
        sound.run(false);
        check(screen == Play && rehearsal && !rehearsal->duel.time() && !game.mistakes &&
                  !tremor().view.shakeMisses && tremor().instruction.empty(),
              "O Tremor passou para o duelo seguinte");
        handle(Pause);
        pick = 3;
        handle(OK);
        check(screen == Setlist && !rehearsal && prefs == before, "Saída do Tremor");
    }
    // Give up the second attack to recover. On the third run Jô can
    // still catch up by cutting this phrase, so she risks a charge.
    singleCharge = returnPower = false;
    for (int path : {4, 3, 0}) {
        leaveSpace = path != 0;
        threePicks = path == 3;
        i = 0;
        handle(Pause);
        sound.run(false);
        check(screen == Play && rehearsal && rehearsal->improvAvailable(), "Improviso ausente");
        const auto &duel = rehearsal->duel;
        auto player = [&] { return duel.view(Side::Player); };
        auto card = [&] {
            return showduel::improvCue(*rehearsal->improvAttempt(), duel.time(), rehearsal->lastImprov());
        };
        if (path == 4) {
            until(13000);
            frame(13000, "duelo-improviso-dica");
        }
        until(55999);
        sound.seek(56000);
        for (int turn = 0; turn < 4; ++turn)
            handle(Right);
        rehearsal->step(56000, {});
        check(rehearsal->selected == battle::Power::Improv && player().charges == 2 &&
                  game.hp == (leaveSpace ? 65 : 100),
              "Seleção ou saldo antes do Improviso");
        if (path == 4)
            frame(56000, "duelo-improviso-escolha");
        handle(Triangle);
        handle(Triangle);
        rehearsal->step(56000, {});
        check(rehearsal->improvAttempt() && !rehearsal->cutAttempt() && !card().visible() &&
                  player().charges == 1 && player().power == battle::Power::Improv &&
                  player().target == Side::None && player().startsAt == 70000 && player().endsAt == 74000,
              "Improviso cobrado duas vezes ou reserva revelada");
        until(59000);
        if (!leaveSpace) {
            check(player().cut == battle::CutResult::Interrupted &&
                      rehearsal->improvAttempt()->state() == battle::ImprovState::Interrupted,
                  "Jô deixou de interromper o Improviso");
            frame(59000, "duelo-improviso-corte");
        } else {
            check(player().cut == battle::CutResult::None, "Jô cortou com vantagem acima de dez");
            if (path == 4)
                frame(59000, "duelo-improviso-armado");
        }
        until(70000);
        check(card().visible() && card().interrupted == !leaveSpace &&
                  player().defense == battle::Defense::None && player().charges == 1 &&
                  !rehearsal->lastImprov(),
              "Escudo ou recompensa antes da hora");
        if (!leaveSpace)
            frame(70000, "duelo-improviso-interrompido");
        until(72000);
        if (path == 4) {
            check(card().hits == 3 && card().visible(), "Faltou orientar a quarta palhetada");
            frame(72000, "duelo-improviso-frase");
            handle(Pause);
            check(!card().visible() && !rehearsal->lastImprov(), "Improviso ativo na pausa");
            handle(Pause);
            sound.run(false);
        }
        until(73999);
        const int hp = game.hp, score = game.score, notes = game.hits;
        check(!rehearsal->lastImprov(), "Recuperação antes do fim");
        rehearsal->step(74000, {});
        const auto reward = rehearsal->lastImprov();
        const int gain = path == 4 ? 10 : threePicks ? 6 : 0;
        check(game.hp == hp + gain && game.score == score && game.hits == notes &&
                  player().charges == 1 && bool(reward) == leaveSpace &&
                  (!reward || (reward->at == 74000 && reward->owner == Side::Player &&
                               reward->gain == gain && reward->hits == path && card().visible())),
              "O Improviso afetou notas, gasto ou recuperação");
        if (leaveSpace)
            frame(74000, threePicks ? "duelo-improviso-seis" : "duelo-improviso-dez");
        rehearsal->step(74000, {});
        check(game.hp == hp + gain && rehearsal->lastImprov() == reward, "Improviso repetido");
        until(75600);
        check(!card().visible(), "Bônus de Improviso não saiu da tela");
        until(80000);
        update();
        check(screen == Results && prefs == before, "Improviso gerou recorde");
        handle(Back);
        check(screen == Setlist && !rehearsal, "Saída do Improviso");
    }
    handle(OK);
    sound.run(false);
    check(screen == Play && !rehearsal && game.button(0, 34000) == 0, "Partida comum");
}
