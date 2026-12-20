#pragma once
// Called only from the hidden SDL test, in a freshly allocated directory.
void testVisit() {
    namespace pv = tour::preview;
    namespace sc = riffstorm::stage::betim;
    namespace cb = career::betim;
    using P = pv::Part;
    using career::Stage;
    check(testing && !fs::exists("Teste") && !fs::exists("Perfil") && !fs::exists("perfil.json"),
          "A visita automatizada exige uma pasta de ensaio nova");
    fs::create_directory("Teste");
    diff = 2;
    offset = videoOffset = 0;
    const auto profile = prefs;
    const auto path = tour::savePath();
    {
        career::Store database(path);
        database.choose(career::Choice::Rehearse);
        database.finish(Stage::Garage, 80, false);
        database.upgrade();
        database.finish(Stage::Club, 90, false);
    }
    tour::enter();
    const auto original = tour::band;
    check(original.cash == 629 && original.stage == Stage::Complete && pv::available(), "Origem do bar");
    auto bytes = [&] {
        ifstream in(path, ios::binary);
        return string(istreambuf_iterator<char>(in), {});
    };
    const auto source = bytes();
    auto capture = [](const char *name) {
        draw();
        shot(name);
    };
    auto select = [](int index) {
        mx = 143;
        my = 603 + 91 * index;
        click(true);
        click(false);
    };
    auto part = [](P value) { return pv::run && pv::run->part == value; };
    auto intact = [&] {
        check(profile == prefs && bytes() == source && tour::band == original && !tour::playing &&
                  !tour::pending && !fs::exists("perfil.json"),
              "A visita alterou o perfil, o registro da banda ou os recordes");
    };
    capture("visita-capitulo");
    handle(OK);
    check(part(P::Trip), "Faltou escolher o transporte");
    capture("visita-perua");
    select(1);
    check(part(P::Amp) && pv::run->panel().count() == 2, "Beto sem oferta de Jô");
    capture("visita-caixa");
    handle(Down);
    handle(OK);
    check(part(P::Scene) && pv::run->sequence->sequence().borrowed(), "Caixa de Jô");
    input::Focus focus;
    SDL_Event enter{};
    enter.type = SDL_KEYDOWN;
    enter.key.keysym.sym = SDLK_RETURN;
    dispatch(enter, focus);
    dispatch(enter, focus);
    check(pv::run->sequence->frame().prompt == sc::Prompt::Reply && !pv::run->sequence->visit().answer(),
          "Pulo atravessou a pergunta");
    focus.nextBatch();
    capture("visita-camarim");
    handle(OK);
    handle(OK);
    handle(OK);
    sound.run(false);
    check(screen == Play && rehearsal && part(P::Duel), "Início do duelo de carreira");
    handle(Pause);
    pick = 1;
    handle(OK);
    sound.run(false);
    check(screen == Play && !rehearsal->duel.time() && pv::run->sequence->sequence().songMs() == 0,
          "Reinício do duelo");
    update();
    check(screen == Paused && rehearsal->result() == battle::Outcome::Playing, "Interrupção virou placar");
    handle(Pause);
    sound.run(false);
    sound.seek(1150);
    pv::track(1150, false);
    check(betimui::highwayCue(pv::run->sequence->sequence(), false).activeBeat == 2,
          "A pausa do três não apareceu");
    capture("visita-contagem");
    // Feed every real chord through both judges. No forced outcome.
    for (size_t i = 0; i < game.notes.size();) {
        const int t = game.notes[i].t;
        rehearsal->step(t - 20, {});
        rhythm::Keys keys{};
        do {
            keys[game.button(game.notes[i++].l, t)] = true;
        } while (i < game.notes.size() && game.notes[i].t == t);
        rehearsal->step(t, keys);
    }
    rehearsal->step(80000, {});
    sound.seek(80500);
    pv::track(80500, false);
    check(betimui::highwayCue(pv::run->sequence->sequence(), true).visible(), "Cadê o respiro da Lia?");
    capture("visita-lia");
    sound.seek(sound.duration());
    update();
    check(screen == Results && rehearsal->result() == battle::Outcome::Win, "Vitória em Betim");
    capture("visita-vitoria");
    handle(OK);
    check(screen == Tour && pv::run->sequence->frame().prompt == sc::Prompt::Saturday,
          "A vitória não abriu a escolha de sábado");
    capture("visita-horario");
    select(1);
    check(pv::run->sequence->visit().ninaTrustDelta() == -10, "Promessa sem consequência");
    capture("visita-nina");
    handle(OK);
    select(1);
    check(pv::run->sequence->readyForOpening() && pv::run->sequence->visit().balance() == 62900,
          "A entrevista pagou antes do show");
    capture("visita-abertura");
    handle(OK);
    sound.run(false);
    check(screen == Play && !rehearsal && part(P::Opening) && song().dir.filename() == L"Asfalto",
          "Faixa de abertura incorreta");
    const auto note = game.notes.front();
    sound.seek(note.t);
    SDL_Event first{};
    first.type = SDL_KEYDOWN;
    first.key.keysym.scancode = input::keys[note.l];
    first.common.timestamp = SDL_GetTicks();
    laneEvents.push(first, -1);
    handle(Pause);
    check(screen == Paused && game.hits > 0, "O toque anterior à pausa foi perdido");
    handle(Pause);
    sound.run(false);
    game.failed = true;
    update();
    check(screen == Results && !pv::run->sequence->visit().openingPlayed(), "Eliminação pagou o show");
    handle(OK);
    sound.run(false);
    check(screen == Play && !game.failed, "Repetir a abertura");
    // Inject just the opening performance, the same way as chapter one's smoke test.
    game.hits = int(game.notes.size());
    game.state.assign(game.notes.size(), 1);
    sound.seek(sound.duration());
    update();
    check(screen == Results && pv::run->sequence->visit().balance() == 98900 &&
              pv::run->sequence->visit().owesJo(), "Acerto da abertura");
    handle(OK);
    handle(OK);
    check(part(P::Receipt) && !pv::run->sequence->finishOpening(), "Acerto duplicado");
    capture("visita-acerto");
    handle(OK);
    check(screen == Tour && !pv::run && !rehearsal, "Fim da prévia");
    intact();
    // Van, no loan. Drop out early. The slot belongs to Jo, with no payment yet.
    handle(OK);
    handle(OK);
    check(pv::run->panel().count() == 1, "Perua ofereceu a caixa emprestada");
    handle(OK);
    handle(OK);
    select(1);
    handle(OK);
    handle(OK);
    sound.run(false);
    check(part(P::Duel) && rehearsal, "Segunda disputa");
    rehearsal->step(43000, {});
    update();
    check(screen == Results && rehearsal->result() == battle::Outcome::Loss, "Eliminação de carreira");
    handle(OK);
    check(pv::run->sequence->visit().slot() == cb::Slot::Sunday &&
              pv::run->sequence->visit().balance() == 56900, "Domingo sem pagamento");
    handle(OK);
    handle(OK);
    check(part(P::Opening) && screen == Play, "Segunda abertura");
    handle(Pause);
    pick = 3;
    handle(OK);
    check(!pv::run && screen == Tour, "Sair na pausa");
    intact();
    handle(Down);
    handle(OK);
    check(screen == Menu, "Opção de sair do capítulo 1");
}
