#pragma once
#include "contract_keys.h"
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
    // Save only pre-show decisions. Never copy a live performance
    // token, settlement proof or a pending choice in Sabará.
    auto branch = [] {
        const auto &src = *pv::run;
        check(!src.show && !src.attempt && !src.room && !src.take, "O ensaio já está em andamento");
        pv::Run dst(src.history, src.priorSelection);
        dst.part = src.part;
        dst.cursor = src.cursor;
        dst.lastFrame = src.lastFrame;
        dst.arrival = src.arrival;
        dst.sequence = src.sequence;
        dst.soundcheck = src.soundcheck;
        dst.desk = src.desk;
        dst.travel = src.travel;
        dst.afternoon = src.afternoon;
        return dst;
    };
    auto dressingRoom = branch();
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
    check(pv::run->sequence->frame().count == sc::Count::Rest, "Nina tocou no três");
    capture("visita-contagem");
    check(show::animated, "A contagem começou sem movimento");
    const auto priorToast = expiry;
    toggleStage();
    check(!show::animated && expiry == priorToast, "F8 encobriu os botões");
    capture("visita-estatico");
    toggleStage();
    stageNotice = {};
    sound.seek(1500);
    pv::track(1500, false);
    check(pv::run->sequence->frame().count != sc::Count::Rest, "Nina não voltou no quatro");
    capture("visita-quatro");
    // Feed every real chord through both judges. No forced outcome.
    auto winDuel = [&capture](bool showChord = false) {
        for (size_t i = 0; i < game.notes.size();) {
            const int t = game.notes[i].t;
            rehearsal->step(t - 20, {});
            rhythm::Keys keys{};
            do {
                keys[game.button(game.notes[i++].l, t)] = true;
            } while (i < game.notes.size() && game.notes[i].t == t);
            if (showChord) {
                showChord = false;
                check(i == 2 && t == 2000 && keys[1] && keys[3] && game.level == 2,
                      "A abertura de Betim mudou de acorde");
                auto finger = [&](int at, rhythm::Keys held) {
                    rehearsal->step(at, held);
                    rehearsal->step(at + 20, held);
                    sound.seek(at + 20);
                    pv::track(at + 20, false);
                    check(sound.now() - offset == rehearsal->duel.time() && !videoOffset,
                          "Relógios do acorde divergentes");
                };
                auto l1 = keys;
                l1[3] = false;
                finger(t, l1);
                const auto partial = game.partialChord(rehearsal->duel.time());
                check(partial && partial->stamp == t && partial->hit == 1 && partial->total == 2 &&
                          game.msg == "PERFEITO!" && game.hits == 1,
                      "L1 ainda precisa de R2");
                capture("visita-acorde-parcial");
                finger(t + 40, keys);
                check(!game.partialChord(rehearsal->duel.time()) && game.msg == "PERFEITO!" &&
                          game.hits == 2 && game.perfect == 2 && game.combo == 2 && !game.mistakes,
                      "R2 não completou o primeiro acorde de Betim");
                capture("visita-acorde-completo");
                continue;
            }
            rehearsal->step(t, keys);
        }
        rehearsal->step(80000, {});
    };
    winDuel(true);
    sound.seek(80500);
    pv::track(80500, false);
    check(betimui::highwayCue(pv::run->sequence->sequence(), true).visible(), "Cadê o respiro da Lia?");
    {
        const auto &take = pv::run->sequence->sequence();
        const auto pose = betimui::stagePresentation(&take, show::animated);
        check(screen == Play && sound.now() == 80500 && take.frame().shot == "BET-07" &&
                  pose.lastChordMs == 500 && pose.showDuelHud && !pose.drumRest &&
                  sound.now() - game.last >= 470,
              "Respiro encoberto ou fora de hora");
        capture("visita-lia");
        toggleStage();
        check(!show::animated && betimui::stagePresentation(&take, false).lastChordMs == -1 &&
                  betimui::highwayCue(take, false) == betimui::highwayCue(take, true) && sound.now() == 80500,
              "F8 alterou o respiro");
        capture("visita-lia-estatico");
        toggleStage();
        stageNotice = {};
    }
    sound.seek(sound.duration());
    update();
    check(screen == Results && rehearsal->result() == battle::Outcome::Win, "Vitória em Betim");
    capture("visita-vitoria");
    handle(OK);
    check(screen == Tour && pv::run->sequence->frame().prompt == sc::Prompt::Saturday,
          "A vitória não abriu a escolha de sábado");
    capture("visita-horario");
    auto saturday = branch();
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
              pv::run->sequence->visit().owesJo(),
          "Acerto da abertura");
    handle(OK);
    handle(OK);
    check(part(P::Receipt) && !pv::run->sequence->finishOpening(), "Acerto duplicado");
    capture("visita-acerto");
    using Page = tour::table::Page;
    using Route = career::booking::Route;
    auto atTable = [&](Page page, int cents) {
        check(part(P::Receipt) && pv::run->desk && pv::run->desk->page() == page && pv::run->cursor == 0 &&
                  pv::run->desk->board().balance == cents &&
                  pv::run->desk->count() == pv::run->panel().count(),
              "Página, seleção ou saldo da bancada divergente");
        intact();
    };
    handle(OK);
    atTable(Page::Bench, 98900);
    capture("visita-bancada");
    handle(OK);
    handle(OK);
    atTable(Page::Pedal, 98900);
    check(pv::run->desk->focus()->block == cb::workshop::Block::Favor && pv::run->panel().count() == 1,
          "Compra liberada sem devolver o favor");
    mx = 157;
    my = 799;
    click(false);
    atTable(Page::Guitar, 98900);
    handle(Back);
    select(1);
    atTable(Page::Pool, 98900);
    capture("visita-sinuca");
    handle(OK);
    check(pv::run->panel().count() == 1, "Promessa quebrada conservou a indicação");
    handle(OK);
    atTable(Page::Offer, 98900);
    capture("visita-contrato");
    handle(OK);
    atTable(Page::Confirm, 98900);
    handle(Back);
    atTable(Page::Offer, 98900);
    check(!pv::run->desk->visit().date(), "Voltar assinou o contrato");
    handle(OK);
    handle(Down);
    handle(OK);
    atTable(Page::Closed, 98900);
    const auto date = pv::run->desk->visit().date();
    check(date && date->route() == Route::BeloHorizonte && !date->departed() && !date->receipt(),
          "Assinatura antecipou a viagem ou o cachê");
    capture("visita-aceite");
    using Trip = tour::departure::Page;
    auto travel = [&](Trip page, int cents) {
        check(part(P::Travel) && pv::run->travel && pv::run->travel->page() == page &&
                  pv::run->travel->balance() == cents && pv::run->cursor == 0 &&
                  pv::run->travel->count() == pv::run->panel().count() &&
                  !pv::run->travel->visit().date()->receipt(),
              "Viagem ou acerto antes do show");
        intact();
    };
    handle(OK);
    travel(Trip::Preview, 98900);
    handle(OK);
    travel(Trip::Confirm, 98900);
    handle(Back);
    travel(Trip::Preview, 98900);
    handle(OK);
    select(1);
    travel(Trip::Arrived, 98900);
    check(pv::run->travel->visit().date()->departed(), "Viagem por conta da casa sem partida");
    capture("visita-coxia");
    auto startSong = [&](const wchar_t *folder, int count, int duration) {
        check(part(P::Program) && pv::run->panel().count() == 2 && !pv::run->attempt,
              "Repertório ou faixa indisponível");
        handle(OK);
        sound.run(false);
        check(screen == Play && !rehearsal && part(P::ContractSong) && pv::run->attempt &&
                  song().dir.filename() == folder && int(game.notes.size()) == count &&
                  std::abs(sound.duration() - duration) <= 1 && !game.hits,
              "Mapa, áudio ou posição de contrato divergente");
        intact();
    };
    auto complete = [&] {
        contracttest::perform(game);
        sound.seek(sound.duration());
        update();
        check(screen == Results && !game.failed && game.hits == int(game.notes.size()) &&
                  !pv::run->show->hasSettlement(),
              "Resultado de show ou pagamento antecipado");
        intact();
    };
    auto pay = [&](int before, int after, bool debt) {
        handle(OK);
        check(part(P::Payment) && pv::run->show->settlement().page() == tour::settlement::Page::Review &&
                  pv::run->show->history().balance() == before && pv::run->panel().count() == 2,
              "Recebeu antes de conferir a conta");
        capture(debt ? "visita-comissao" : "visita-cache");
        select(1);
        check(pv::run->show->settlement().page() == tour::settlement::Page::Paid &&
                  pv::run->show->history().balance() == after && pv::run->cursor == 0 &&
                  pv::run->show->history().visit()->owesJo() == debt,
              "Caixa ou favor divergente depois de confirmar");
        select(1);
        check(part(P::Payment) && pv::run->show->history().balance() == after, "Acerto em dobro");
        handle(OK);
        check(part(P::Sabara) && !pv::run->review->finished() && !pv::run->review->atSummary(),
              "Faltou o reencontro após o show");
        capture(debt ? "visita-sabara" : "visita-sabara-lia");
        select(1);
        check(pv::run->review->atSummary(), "Pulo de Sabará");
        handle(Back);
        check(!pv::run->review->atSummary(), "Voltar de Sabará");
        for (int i = 0; i < 12 && !pv::run->review->atSummary(); ++i)
            handle(OK);
        check(pv::run->review->atSummary(), "Resumo de Sabará");
        const bool liaPassed = pv::run->entry.afternoon == sc::sabara::Afternoon::ExtraLia;
        const bool withAudio = liaPassed && fs::is_regular_file("Producao/Betim/baixo.flac");
        check(liaPassed == (after == 94400), "Histórico errado da passagem");
        check(pv::run->panel().count() == (withAudio ? 2 : 1) &&
                  !pv::run->passage.empty() == withAudio,
              "Passagem sem áudio ou histórico");
        if (withAudio) {
            // The device is SDL dummy. Freeze its thread while stepping the
            // actual callback manually, including the stop envelope and EOF.
            SDL_PauseAudioDevice(sound.id, 1);
            auto render = [](int frames) {
                std::vector<float> buf(frames * 2);
                sound.render(buf.data(), frames);
            };
            auto returned = [&] {
                check(part(P::Sabara) && pv::run->review->atSummary() && pv::run->cursor == 1 &&
                          pv::run->show->history().balance() == after && pv::run->panel().count() == 2,
                      "A passagem alterou a viagem");
                intact();
            };
            capture("visita-ouvir-lia");
            select(1);
            pv::tick(false);
            check(part(P::Listen) && sound.active() && sound.duration() == 6000 &&
                      pv::run->panel().title == "SÓ O BAIXO",
                  "A escuta não começou pelo baixo");
            capture("visita-baixo-lia");
            render(3 * 44100);
            check(pv::run->panel().title == "TRÊS VAZIO", "Tempo de silêncio incorreto");
            capture("visita-tres-lia");
            render(22050);
            check(pv::run->panel().title == "ENTRA A BANDA", "Tempo da guitarra incorreto");
            capture("visita-quatro-lia");
            toggleStage();
            check(!show::animated && toastTop() == 844 && pv::run->panel().title == "ENTRA A BANDA" &&
                      sound.snapshot().now == 3500 && message == "Palco estático",
                  "F8 escondeu o rodapé ou moveu a passagem de som");
            draw();
            drawToast(toastTop());
            shot("visita-baixo-estatico");
            toggleStage();
            handle(Back);
            returned();
            render(256);
            check(!sound.active(), "A parada manual não encerrou");
            handle(OK);
            render(1024);
            check(pv::interruptPassage() && !sound.active(), "A passagem continuou sem foco");
            returned();
            handle(OK);
            render(6 * 44100);
            check(!sound.active() && sound.now() == 6000, "A escuta ultrapassou a cauda");
            pv::tick(true);
            returned();
            handle(OK);
            render(6 * 44100);
            handle(OK);
            returned();
            SDL_PauseAudioDevice(sound.id, 0);
            handle(Up);
        }
        handle(OK);
        intact();
    };
    handle(OK);
    capture("visita-programa");
    // Change only the in-memory catalog of this isolated simulation.
    // A missing second song must not consume the first attempt.
    auto &second = songs.at(pv::indexOf(L"Betim"));
    const auto savedPath = second.audio;
    second.audio = "ausente.flac";
    bool missing = false;
    try {
        handle(OK);
    } catch (const std::invalid_argument &) {
        missing = true;
    }
    second.audio = savedPath;
    check(missing && screen == Tour && part(P::Program) && !pv::run->attempt &&
              pv::run->panel().count() == 1 && !pv::run->show->set().played(),
          "Repertório incompleto gerou uma tentativa");
    pv::programCard();
    startSong(L"Asfalto", 106, 36867);
    capture("visita-bh");
    complete();
    capture("visita-intervalo");
    handle(OK);
    check(pv::run->show->set().played() == 1 && pv::run->show->history().balance() == 98900,
          "Primeira faixa valeu o show todo");
    capture("visita-saideira");
    startSong(L"Betim", 67, 34200);
    const auto firstTry = pv::run->attempt;
    handle(Pause);
    pick = 1;
    handle(OK);
    sound.run(false);
    const auto old = pv::run->attempt;
    check(screen == Play && old != firstTry && old->index == 1 && pv::run->show->set().played() == 1,
          "Reinício na pausa perdeu a posição da banda");
    sound.seek(1234);
    update();
    check(game.failed && screen == Results && !pv::run->show->hasSettlement(),
          "Interrupção de áudio encerrou o contrato");
    handle(OK);
    sound.run(false);
    check(screen == Play && pv::run->attempt != old && !game.failed, "Reinício após interrupção");
    sound.seek(sound.duration());
    update();
    check(game.failed && screen == Results && pv::run->show->set().played() == 1,
          "A derrota não manteve a segunda faixa");
    capture("visita-repetir");
    handle(OK);
    sound.run(false);
    check(screen == Play && !game.failed && !game.hits && pv::run->attempt->index == 1, "Repetir em BH");
    complete();
    pay(98900, 124100, true);
    {
        using DPage = tour::sabara::dario::Page;
        using DChoice = tour::sabara::dario::Choice;
        auto meeting = [&](DPage current) {
            check(part(P::Dario) && pv::run->dario->page() == current &&
                      pv::run->show->history().balance() == 124100 &&
                      pv::run->favor->history().visit()->owesJo() && !pv::run->cursor,
                  "Dário alterou o caixa, o favor ou o cursor");
            intact();
        };
        meeting(DPage::Offer);
        capture("visita-dario");
        select(1);
        meeting(DPage::Review);
        check(pv::run->dario->review() == DChoice::Dismiss, "Revisou outra opção");
        capture("visita-dispensar");
        handle(Back);
        meeting(DPage::Offer);
        check(!pv::run->dario->choice(), "Voltar dispensou Dário");
        handle(OK);
        meeting(DPage::Review);
        select(1);
        meeting(DPage::Heard);
        check(pv::run->dario->choice() == DChoice::Listen, "Dário não fez a proposta");
        capture("visita-ouvir-dario");
        handle(OK);
    }
    check(part(P::Favor) && pv::run->favor->page() == tour::sabara::Page::Offer, "Favor de BH");
    capture("visita-encontro");
    handle(OK);
    handle(Back);
    check(!pv::run->favor->finished() && pv::run->favor->history().visit()->owesJo(),
          "Voltar pagou o favor");
    select(1);
    check(screen == Tour && !pv::run && !rehearsal, "Fim da prévia");
    intact();

    // Win with the band's own amp, give Saturday to Jo and refuse a date.
    handle(OK);
    select(0);
    select(0);
    handle(OK);
    select(0);
    handle(OK);
    handle(OK);
    sound.run(false);
    check(part(P::Duel) && rehearsal, "Disputa da promessa cumprida");
    winDuel();
    sound.seek(sound.duration());
    update();
    check(screen == Results && rehearsal->result() == battle::Outcome::Win, "Segunda vitória");
    handle(OK);
    select(0);
    handle(OK);
    select(0);
    check(pv::run->sequence->readyForOpening() && pv::run->sequence->visit().slot() == cb::Slot::Sunday,
          "A banda não cedeu o sábado");
    handle(OK);
    sound.run(false);
    check(part(P::Opening), "Faltou a abertura de domingo");
    game.hits = int(game.notes.size());
    game.state.assign(game.notes.size(), 1);
    sound.seek(sound.duration());
    update();
    handle(OK);
    atTable(Page::Receipt, 78900);
    select(0);
    select(0);
    select(0);
    atTable(Page::Pedal, 78900);
    auto budget = [&](int left, int arrival) {
        const auto card = pv::run->panel();
        check(card.context.find(betimui::money(left)) != string::npos &&
                  card.detail.find("BH " + betimui::money(left)) != string::npos &&
                  card.detail.find("Divinópolis " + betimui::money(arrival)) != string::npos,
              "A projeção da bancada incluiu cachê ou perdeu o transporte");
    };
    budget(69900, 61900);
    capture("visita-pedal");
    select(1);
    atTable(Page::Pedal, 69900);
    select(1);
    check(pv::run->desk->visit().hasPedal(), "Pedal ausente");
    handle(Back);
    select(1);
    atTable(Page::Connector, 69900);
    budget(67400, 59400);
    capture("visita-custo-cabo");
    select(1);
    atTable(Page::Connector, 67400);
    capture("visita-conector");
    handle(Back);
    handle(Back);
    handle(Back);
    atTable(Page::Receipt, 67400);
    {
        const auto recap = pv::run->panel();
        check(recap.role == "DOMINGO ÀS 16H / Caixa ao chegar " + betimui::money(56900) + " / Peças −" +
                                betimui::money(11500) &&
                  recap.speech.starts_with("Cachê pago   " + betimui::money(22000)) &&
                  recap.cash == betimui::money(67400),
              "O recibo perdeu o caixa de chegada ou descontou duas vezes as peças");
    }
    capture("visita-acerto-pecas");
    select(0);
    atTable(Page::Bench, 67400);
    select(1);
    select(1);
    select(0);
    atTable(Page::RefuseDario, 67400);
    select(1);
    atTable(Page::RefusedDario, 67400);
    capture("visita-recusa");
    auto fork = branch();
    handle(OK);
    check(pv::run->desk->command(0) == tour::table::Command::Divinopolis && pv::run->panel().count() == 1,
          "A recusa de Dário apagou a indicação de Jô");
    handle(Back);
    handle(Back);
    atTable(Page::Pool, 67400);
    select(1);
    select(0);
    atTable(Page::RefuseAll, 67400);
    select(1);
    atTable(Page::Closed, 67400);
    check(pv::run->desk->board().selected == Route::Decline, "Proposta irrecusável");
    capture("visita-garagem");
    handle(OK);
    travel(Trip::Declined, 67400);
    check(!pv::run->travel->visit().date()->departed(), "Recusa gerou viagem");
    capture("visita-fita");
    auto garage = branch();
    auto missingTape = branch();
    auto cancelTape = branch();
    handle(Back);
    check(screen == Tour && !pv::run && !rehearsal, "A recusa impediu sair");
    intact();

    {
        using tour::garage::Phase;
        auto key = [&](SDL_Keycode k) {
            focus.nextBatch();
            auto e = enter;
            e.key.keysym.sym = k;
            dispatch(e, focus);
        };
        auto button = [&](Uint8 b) {
            focus.nextBatch();
            SDL_Event e{};
            e.type = SDL_CONTROLLERBUTTONDOWN;
            e.cbutton.which = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
            e.cbutton.button = b;
            dispatch(e, focus);
        };
        auto unpaid = [&] {
            const auto &h = pv::run->room->history();
            check(!pv::run->show && !pv::run->attempt && h.balance() == 67400 &&
                      !h.visit()->date()->departed() && !h.visit()->date()->receipt(),
                  "A fita gerou cachê, viagem ou acerto");
            intact();
        };
        auto ready = [&](int rows = 2) {
            check(screen == Tour && part(P::Tape) && !pv::run->take && !sound.active() &&
                      pv::run->room->room().phase() == Phase::Ready && pv::run->panel().count() == rows &&
                      sel == pv::run->beforeTape,
                  "Falha ao voltar às versões da fita");
            unpaid();
        };
        auto recording = [&](int row) {
            check(part(P::Take) && screen == Play && !game.practice && !rehearsal &&
                      pv::run->take && pv::run->take == pv::run->room->room().current() &&
                      pv::run->take->cut == betimui::garageTapeCut(row) && !game.hits &&
                      game.notes.size() == (row ? 212u : 106u) &&
                      sound.duration() == (row ? 73333 : 36866) && sound.active(),
                  "A tomada não corresponde à versão escolhida");
            unpaid();
            return pv::run->take;
        };
        auto finish = [&](bool success) {
            sound.run(false);
            if (success)
                contracttest::perform(game);
            sound.seek(sound.duration());
            update();
            check(screen == Results && part(P::Take) && game.failed != success &&
                      pv::run->room->room().phase() == (success ? Phase::Finished : Phase::Failed) &&
                      !pv::run->room->room().current() && (!success || game.hits == int(game.notes.size())),
                  "Resultado da tomada divergente");
            unpaid();
        };
        pv::run.emplace(std::move(garage));
        key(SDLK_RETURN);
        ready();
        capture("visita-versoes");
        button(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        check(pv::run->cursor == 1, "Seleção do solo");
        capture("visita-versao-solo");
        select(0);
        auto first = recording(0);
        sound.seek(1200);
        capture("visita-curta");
        button(SDL_CONTROLLER_BUTTON_START);
        update();
        check(screen == Paused && !sound.active() && first == pv::run->room->room().current(),
              "A pausa liquidou a tomada");
        key(SDLK_RETURN);
        check(screen == Play && sound.active() && first == pv::run->take, "Retomada da fita");
        key(SDLK_r);
        check(first != recording(0), "Reinício reaproveitou a tomada antiga");
        finish(true);
        capture("visita-tomada");
        {
            // button starts a batch. The following Enter belongs to that same batch.
            const auto take = pv::run->take;
            button(SDL_CONTROLLER_BUTTON_Y);
            dispatch(enter, focus);
            check(focus.suppressed() && screen == Tour && part(P::Label) &&
                      pv::run->room->page() == tour::garage::label::Page::Review,
                  "A segunda confirmação pulou a revisão da etiqueta");
            button(SDL_CONTROLLER_BUTTON_B);
            dispatch(enter, focus);
            check(focus.suppressed() && screen == Results && part(P::Take) && pv::run->take == take &&
                      pv::run->room->canReview() && !pv::run->room->separated(),
                  "Voltar da etiqueta separou a fita ou trocou a tomada");
            focus.nextBatch();
            unpaid();
        }
        button(SDL_CONTROLLER_BUTTON_Y);
        check(part(P::Label) && screen == Tour && pv::run->cursor == 0, "Falta a etiqueta de Nina");
        capture("visita-etiqueta");
        select(1);
        check(pv::run->room->separated() == tour::garage::Cut::ShortNoLongSolo &&
                  pv::run->panel().count() == 1, "Fita errada");
        capture("visita-separada");
        key(SDLK_RETURN);
        check(screen == Results && !tapeResult().labelHit(800, 760) && !pv::run->room->canReview(),
              "Etiqueta repetida ou placar perdido");
        unpaid();
        const auto previous = pv::run->take;
        button(SDL_CONTROLLER_BUTTON_X);
        check(previous != recording(0) && !focus.suppressed(), "Quadrado bloqueou a próxima tomada");
        finish(false);
        capture("visita-tomada-falha");
        key(SDLK_p);
        check(screen == Results && !pv::run->room->canReview() &&
                  pv::run->room->separated() == tour::garage::Cut::ShortNoLongSolo,
              "Falhar apagou ou substituiu a fita anterior");
        key(SDLK_RETURN);
        ready();
        select(1);
        const auto full = recording(1);
        sound.seek(1150);
        capture("visita-solo");
        key(SDLK_SPACE);
        handle(Down);
        handle(Down);
        handle(OK);
        sound.run(false);
        update();
        check(game.practice && screen == Play && full == pv::run->room->room().current(),
              "Treinar um trecho entregou a fita");
        key(SDLK_r);
        check(full != recording(1), "Treino vinculado à tomada");
        finish(true);
        capture("visita-solo-fim");
        mx = 800;
        my = 760;
        click(false);
        check(part(P::Label) && pv::run->room->candidate() == tour::garage::Cut::LongFullSolo &&
                  pv::run->room->separated() == tour::garage::Cut::ShortNoLongSolo,
              "O clique substituiu a versão sem confirmar");
        capture("visita-substituir");
        select(1);
        check(pv::run->room->separated() == tour::garage::Cut::LongFullSolo,
              "Continuou com a curta depois de confirmar");
        capture("visita-integral");
        key(SDLK_ESCAPE);
        check(screen == Results && !pv::run->room->canReview(), "Voltar perdeu a versão confirmada");
        unpaid();
        key(SDLK_r);
        recording(1);
        sound.run(false);
        contracttest::perform(game);
        sound.seek(sound.duration() - 1);
        update();
        ready();
        key(SDLK_RETURN);
        recording(0);
        sound.run(false);
        sound.seek(1234);
        update();
        ready();
        // Keep the actual music untouched. Replace only the in-memory path.
        auto &track = songs.at(pv::indexOf(L"Asfalto"));
        const auto goodAudio = track.audio;
        track.audio = track.dir / "faixa.json";
        bool rejected = false;
        try {
            select(1);
        } catch (const std::exception &) {
            rejected = true;
        }
        check(rejected, "Tocou um arquivo inválido");
        ready();
        track.audio = goodAudio;
        select(0);
        recording(0);
        track.audio = track.dir / "ausente.flac";
        rejected = false;
        try {
            key(SDLK_r);
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        check(rejected, "Repetição reutilizou áudio ausente");
        ready(1);
        capture("visita-sem-fita");
        select(0);
        check(!pv::run && screen == Tour, "Linha de saída tentou tocar a fita ausente");
        pv::run.emplace(std::move(missingTape));
        handle(OK);
        ready(1);
        key(SDLK_ESCAPE);
        track.audio = goodAudio;
        check(!pv::run && screen == Tour, "Saída da garagem indisponível");
        pv::run.emplace(std::move(cancelTape));
        handle(OK);
        select(1);
        recording(1);
        key(SDLK_SPACE);
        handle(Up);
        handle(OK);
        check(!pv::run && screen == Tour && !sound.active(), "Cancelamento da garagem");
        intact();
    }

    // Branch from the exact same rehearsal before the second refusal.
    pv::run.emplace(std::move(fork));
    atTable(Page::RefusedDario, 67400);
    handle(OK);
    handle(OK);
    handle(OK);
    select(1);
    atTable(Page::Closed, 67400);
    handle(OK);
    travel(Trip::Preview, 67400);
    capture("visita-estrada");
    handle(OK);
    travel(Trip::Confirm, 67400);
    capture("visita-viagem");
    handle(OK);
    travel(Trip::Preview, 67400);
    handle(OK);
    select(1);
    travel(Trip::Arrived, 59400);
    select(1);
    travel(Trip::Arrived, 59400);
    check(pv::run->travel->route() == Route::Divinopolis, "Festival perdido");
    capture("visita-festival");
    handle(OK);
    using Decision = cb::festival::Choice;
    auto afternoon = [&](int rows, int cents, bool debt) {
        check(screen == Tour && part(P::Festival) && pv::run->afternoon && pv::run->cursor == 0 &&
                  pv::run->panel().count() == rows && pv::run->afternoon->count() == rows,
              "Seleção do festival");
        const auto &session = pv::run->afternoon->session();
        check(session.balance() == cents && session.visit().owesJo() == debt &&
                  !session.visit().date()->receipt() && session.visit().ninaTrustDelta() == 5,
              "Conta ou promessa alterada na passagem de som");
        intact();
    };
    afternoon(1, 59400, false);
    capture("visita-passagem");
    handle(OK);
    afternoon(2, 59400, false);
    check(pv::run->afternoon->review() == Decision::ExtraLia, "Cobrou um favor inexistente");
    check(pv::run->panel().continuation.find("abre o pedal") != string::npos,
          "Lia esqueceu o pedal da banda");
    capture("visita-lia-pedal");
    handle(Down);
    handle(OK);
    afternoon(1, 59400, false);
    check(pv::run->afternoon->session().liaEncorePossible(), "Ensaio de Lia não confirmado");
    handle(OK);
    capture("visita-entrada");
    startSong(L"Asfalto", 146, 52000);
    check(game.notes.front().t == 2000, "O refrão começou sem preparação");
    complete();
    pay(59400, 94400, false);
    {
        using CablePage = tour::sabara::cable::Page;
        using CableChoice = tour::sabara::cable::Choice;
        auto cablePage = [&](CablePage expected) {
            check(part(P::Cable) && pv::run->cable, "Faltou a conversa do cabo");
            const auto &menu = *pv::run->cable;
            check(menu.page() == expected, "Cabo esperava etapa " + to_string(int(expected)) +
                                               ", recebeu " + to_string(int(menu.page())));
            check(menu.history().balance() == 94400 &&
                      pv::run->show->history().balance() == 94400 &&
                      pv::run->panel().count() == pv::run->cable->count() &&
                      pv::run->cursor == 0 && pv::run->cable->returned() == (expected == CablePage::Returned),
                  "Conversa do cabo afetou o caixa, o menu ou a devolução");
            intact();
        };
        cablePage(CablePage::Offer);
        capture("visita-emprestar");
        select(1);
        cablePage(CablePage::Review);
        check(pv::run->cable->review() == CableChoice::Keep, "Revisão do estojo");
        capture("visita-guardar");
        handle(Back);
        cablePage(CablePage::Offer);
        check(!pv::run->cable->choice(), "Fechou sem confirmar o cabo");
        handle(OK);
        cablePage(CablePage::Review);
        check(pv::run->cable->review() == CableChoice::Lend, "Revisão do empréstimo");
        capture("visita-revisar-cabo");
        handle(OK);
        cablePage(CablePage::Offer);
        handle(OK);
        handle(Down);
        SDL_Event cross{};
        cross.type = SDL_CONTROLLERBUTTONDOWN;
        cross.cbutton.which = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
        cross.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        // New batch after leaving the tape and completing the two concerts.
        focus.nextBatch();
        dispatch(enter, focus);
        dispatch(cross, focus);
        dispatch(enter, focus);
        cablePage(CablePage::Lent);
        focus.nextBatch();
        auto repeat = enter;
        repeat.key.repeat = 1;
        dispatch(repeat, focus);
        select(1);
        cablePage(CablePage::Lent);
        check(pv::run->cable->choice() == CableChoice::Lend, "Empréstimo ausente");
        capture("visita-procurar-cabo");
        focus.nextBatch();
        dispatch(cross, focus);
        cablePage(CablePage::Returned);
        capture("visita-fita-vermelha");
        focus.nextBatch();
        handle(OK);
    }
    check(screen == Tour && !pv::run, "Fim da viagem ao festival");
    intact();

    // The same victory with the borrowed amp. Give Jo Saturday but
    // take the radio interview instead of carrying her equipment.
    pv::run.emplace(std::move(saturday));
    select(0);
    handle(OK);
    select(1);
    check(pv::run->sequence->readyForOpening(), "Faltou a abertura após a rádio");
    handle(OK);
    sound.run(false);
    check(part(P::Opening) && screen == Play, "Abertura com a caixa de Jô");
    game.hits = int(game.notes.size());
    game.state.assign(game.notes.size(), 1);
    sound.seek(sound.duration());
    update();
    handle(OK);
    handle(OK);
    atTable(Page::Receipt, 84900);
    select(1);
    handle(OK);
    handle(OK);
    handle(OK);
    select(1);
    atTable(Page::Closed, 84900);
    handle(OK);
    handle(OK);
    select(1);
    travel(Trip::Arrived, 76900);
    handle(OK);
    afternoon(2, 76900, true);
    capture("visita-conflito");
    auto clash = branch();
    select(0);
    afternoon(2, 76900, true);
    check(pv::run->afternoon->review() == Decision::HelpJo, "Revisão de Jô ausente");
    capture("visita-montagem");
    handle(Back);
    afternoon(2, 76900, true);
    select(1);
    check(pv::run->panel().continuation.find("pedal") == string::npos,
          "Lia pediu uma peça que a banda não comprou");
    capture("visita-revisao-lia");
    handle(OK);
    afternoon(2, 76900, true);
    select(0);
    select(1);
    afternoon(1, 76900, false);
    check(pv::run->afternoon->session().choice() == Decision::HelpJo &&
              !pv::run->afternoon->session().liaEncorePossible(),
          "Duas escolhas no mesmo horário");
    capture("visita-favor");
    handle(OK);
    check(part(P::Program), "Repertório após a montagem");
    handle(Back);
    check(!pv::run && screen == Tour, "Saída após a montagem");
    intact();

    pv::run.emplace(std::move(clash));
    select(1);
    select(1);
    select(1);
    afternoon(1, 76900, true);
    check(pv::run->afternoon->session().liaEncorePossible(), "A passagem não preservou o bis");
    capture("visita-baixo");
    auto lia = branch();
    auto reachSabara = [&] {
        handle(OK);
        startSong(L"Asfalto", 146, 52000);
        complete();
        handle(OK);
        check(part(P::Payment) && pv::run->show->history().balance() == 76900, "Acerto do festival");
        select(1);
        handle(OK);
        check(part(P::Sabara), "Não chegou a Sabará com Lia");
    };
    reachSabara();
    handle(Back);
    check(!pv::run && screen == Tour, "Voltar abriu a conversa com Jô");
    intact();
    pv::run.emplace(std::move(lia));
    reachSabara();
    select(1);
    check(pv::run->entry.afternoon == sc::sabara::Afternoon::ExtraLia &&
              pv::run->panel().count() == (fs::is_regular_file("Producao/Betim/baixo.flac") ? 2 : 1),
          "Dívida apagou o registro de Lia");
    handle(OK);
    check(part(P::Favor), "Jô não cobrou a ajuda após o ensaio de Lia");
    handle(OK);
    capture("visita-rever");
    select(1);
    const auto &favor = *pv::run->favor;
    check(favor.page() == tour::sabara::Page::Done && !favor.history().visit()->owesJo() &&
              favor.history().balance() == 111900 && favor.record() &&
              cb::festival::Session::resume(favor.history(), *favor.record()).liaEncorePossible(),
          "Ajuda em Sabará apagou a passagem de Lia ou o cachê");
    capture("visita-quitar");
    handle(OK);
    check(!pv::run && screen == Tour, "Saída da passagem com Lia");
    intact();
    // Keep Saturday without promising it. Only a real referral can
    // expose the ticket simulator. Trying numbers must not sell a seat.
    pv::run.emplace(std::move(dressingRoom));
    select(1);
    handle(OK);
    handle(OK);
    sound.run(false);
    check(part(P::Duel) && rehearsal, "Caminho de Beto");
    winDuel();
    sound.seek(sound.duration());
    update();
    handle(OK);
    select(1);
    handle(OK);
    select(0);
    handle(OK);
    sound.run(false);
    check(screen == Play && part(P::Opening), "Abertura antes de Sete Lagoas");
    game.hits = int(game.notes.size());
    game.state.assign(game.notes.size(), 1);
    sound.seek(sound.duration());
    update();
    handle(OK);
    handle(OK);
    atTable(Page::Receipt, 98900);
    select(1);
    handle(OK);
    handle(OK);
    atTable(Page::Offer, 98900);
    check(pv::run->desk->command(1) == tour::table::Command::Simulate, "Simulador inacessível");
    capture("visita-sete");
    const auto prior = pv::run->desk->history().events().size();
    select(1);
    auto projected = [&](int payers, int result) {
        atTable(Page::Simulation, 98900);
        const auto value = pv::run->desk->simulation().projection();
        check(value.payers == payers && value.result == result && value.balance == 98900 + result &&
                  !pv::run->desk->visit().date() && pv::run->desk->history().events().size() == prior,
              "Simulação de Sete Lagoas alterou a carreira");
    };
    projected(0, -8000);
    capture("visita-risco");
    handle(Down);
    projected(32, 0);
    capture("visita-empate");
    handle(Down);
    projected(132, 25000);
    handle(Right);
    projected(133, 25250);
    capture("visita-bilheteria");
    handle(Left);
    projected(132, 25000);
    auto adjust = [](int x) {
        mx = x;
        my = 698;
        click(true);
        click(false);
    };
    adjust(550);
    projected(133, 25250);
    adjust(752);
    projected(200, 42000);
    adjust(140);
    projected(133, 25250);
    adjust(320);
    projected(132, 25000);
    handle(Up);
    projected(32, 0);
    handle(Back);
    atTable(Page::Offer, 98900);
    select(1);
    projected(0, -8000);
    handle(OK);
    atTable(Page::Offer, 98900);
    handle(OK);
    select(1);
    atTable(Page::Closed, 98900);
    handle(OK);
    handle(OK);
    select(1);
    travel(Trip::Arrived, 90900);
    check(pv::run->travel->route() == Route::SeteLagoas, "Chegada à cidade errada");
    {
        const auto gate = pv::run->panel();
        check(gate.title == "PORTARIA PENDENTE" && gate.role.find("LIMITE DE 200") != string::npos &&
                  gate.role.find("PÚBLICO A CONFERIR") != string::npos && gate.count() == 1 &&
                  gate.buttons[0].text == "SAIR DO ENSAIO" && !pv::run->show &&
                  !pv::run->travel->visit().date()->receipt(),
              "A projeção autorizou uma venda ou um show em Sete");
    }
    capture("visita-portaria");
    handle(OK);
    check(!pv::run && screen == Tour, "Saída de Sete Lagoas");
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
              pv::run->sequence->visit().balance() == 56900,
          "Domingo sem pagamento");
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
