#include "partida.h"
#include "../input/focus.h"
#include "../input/duel_pause.h"
#include "../battle/match.h"
#include "../battle/rehearsal_chart.h"
#include "../ui/duel_hud.h"
#include "../ui/string_repair_cues.h"
#include "../ui/steal_preview.h"
#include "../ui/cut_cues.h"
#include "../ui/improv_cues.h"
#include "../ui/betim_count.h"
#include "../ui/stage_notice.h"
#include <memory>
#include "performance.h"
#include "calibration.h"
#include "contract_arrangement.h"
enum Screen { Menu, Setlist, Play, Paused, Results, Settings, Calibrate, Tour };
calibration::Session calibrationRun;
int videoOffset = 0;
Screen screen = Menu;
int pick = 0, sel = 0, diff = 1, volume = 75, offset = 0, setting = 0;
bool vibration = true;
bool rhythmAssist = true;
input::LaneEvents laneEvents;
bool padPage = false;
int padRow = 0;
int scrollOverride = 0;
int practiceStart = 0, practiceStop = 0;
Chart practiceNotes;
int scrollSpeed() {
    return scrollOverride ? scrollOverride : rules[diff].scroll;
}
void startPractice(int position) {
    int start = clamp(position, 0, max(0, sound.duration() - 10000));
    int end = min(sound.duration(), start + 10000);
    auto segment = rhythm::segment(practiceNotes, start, end);
    if (segment.empty()) {
        toast("Escolha um trecho com notas.");
        return;
    }
    sound.run(false);
    practiceStart = start;
    practiceStop = end;
    game.reset(move(segment), diff, scrollSpeed(), true, rhythmAssist);
    sound.seek(min(start, game.notes.front().t) - max(1300, game.horizon()));
    screen = Play;
    game.held = laneEvents.reset(pad);
    sound.run(true);
}
vector<Song> songs;
string items[] = {"JOGAR", "CARREIRA", "EDITOR DE NOTAS", "CONFIGURAÇÕES", "SAIR"};
J prefs = J::object();
void persist() {
    if (testing)
        return;
    prefs["volume"] = volume;
    prefs["atraso"] = offset;
    prefs["videoMs"] = videoOffset;
    prefs["vibrar"] = vibration;
    prefs["ajudaRitmo"] = rhythmAssist;
    for (int i = 0; i < ds::Count; ++i)
        prefs["dualsense"][ds::keys[i]] = performance::options[i];
    prefs["nivel"] = diff;
    prefs["pista"] = scrollOverride;
    saveJson("perfil.json", prefs);
}
Song &song() {
    return songs.at(sel);
}
string recordID(bool assisted) {
    return string(assisted ? "assist-v2/" : "v12/") + utf(song().dir.filename()) + "/" + diffFile[diff];
}
using BetimMatch = battle::Match<Round>;
std::unique_ptr<BetimMatch> rehearsal;
int shakeStrength = 100;
bool returnPower = true;
bool hasDuel() {
    return !songs.empty() && song().dir.filename() == L"Betim" && song().bpm == 120;
}
void loadList() {
    rehearsal.reset();
    sound.run(false);
    screen = Setlist;
    auto v = library();
    songs = move(v);
    sel = clamp(sel, 0, max(0, int(songs.size()) - 1));
}
void play(bool duelMode = false, const tour::setlist::Play *cut = nullptr) {
    performance::reset();
    auto chart = song().load(diff, duelMode || cut);
    if (duelMode)
        battle::checkRehearsalChart(chart, diff);
    check(!chart.empty(), "Abra o editor e adicione notas nesta dificuldade.");
    vector<float> stem;
    for (auto ext : {"flac", "wav", "mp3"}) {
        auto file = song().dir / ("guitarra." + string(ext));
        if (fs::is_regular_file(file)) {
            stem = decode(file.c_str());
            break;
        }
    }
    auto audio = decode(song().audio.c_str());
    const int duration = int(audio.size() / 88.2);
    check(chart.back().t < duration, "Há notas após o fim da música.");
    if (duelMode)
        check(hasDuel() && duration >= 80000 && chart.back().t < 80000,
              "O duelo requer a versão de ensaio de Betim.");
    if (cut) {
        check(!duelMode && cut->id == utf(song().dir.filename()), "Faixa diferente da contratada.");
        auto clip = tour::arrangement::prepare(*cut, chart, audio, stem);
        chart = move(clip.notes);
        audio = move(clip.mix);
        stem = move(clip.guitar);
    }
    const bool isolatedGuitar = !stem.empty();
    sound.set(move(audio), move(stem));
    rehearsal.reset();
    game.reset(move(chart), diff, scrollSpeed(), false, rhythmAssist);
    if (duelMode)
        rehearsal = std::make_unique<BetimMatch>(game, shakeStrength, 2019, returnPower,
                                                 battle::Arrangement::Rehearsal, isolatedGuitar, true, true, true);
    screen = Play;
    expiry = 0;
    game.held = laneEvents.reset(pad);
    sound.seek(min(0, game.notes[0].t - max(2000, game.horizon())));
    sound.run(true);
}
void editor() {
    sound.run(false);
    auto exe = fs::absolute("RiffStormEditor.exe");
    wstring arg = L"--nivel " + to_wstring(diff);
    if (!songs.empty())
        arg += L" --musica \"" + song().dir.filename().wstring() + L"\"";
    check((INT_PTR)ShellExecuteW(nullptr, L"open", exe.c_str(), arg.c_str(), nullptr, SW_SHOW) > 32,
          "Não foi possível abrir RiffStormEditor.exe");
}
// Show only the newest judgement when a frame spans several attacks.
// A late pause can flush inputs here before the regular update loop.
bool extraFeedback() {
    const auto hit = rehearsal->lastExtra(battle::Side::Player);
    if (!hit || hit->resolvedAt() <= game.last)
        return false;
    game.last = hit->resolvedAt();
    if (hit->penalty) {
        game.tint = red;
        game.msg = "PERDEU A EXTRA";
        sound.mistake(2);
        return false;
    }
    game.tint = hit->result == rhythm::Judgement::Perfect ? yellow : cyan;
    game.msg = hit->result == rhythm::Judgement::Perfect ? "EXTRA PERFEITA!" : "ACERTOU A EXTRA!";
    sound.hit(game.combo);
    return true;
}

void syncStringEffect() {
    // A reversal can change the recipient. Never filter the human's
    // guitar for a cue that belongs to the virtual opponent.
    sound.stringEffect(rehearsal->stringEffect().view(battle::Side::Player), offset);
}

void pauseRound(int eventAge = 0) {
    if (rehearsal) {
        // Process presses and power commands received before Options or focus loss.
        // Do not sample a replacement device after a disconnect.
        sound.run(false);
        const auto stop = input::duelPause(sound.now(), eventAge, offset, rehearsal->duel.time());
        if (stop.seek)
            sound.seek(stop.audioMs);
        laneEvents.advance(*rehearsal, stop.judgeMs, SDL_GetTicks() - eventAge, laneEvents.keyboardHeld,
                           laneEvents.padHeld);
        extraFeedback();
        syncStringEffect();
        rehearsal->pause();
    } else {
        laneEvents.advance(game, sound.now() - offset - eventAge, SDL_GetTicks() - eventAge,
                           laneEvents.keyboardHeld, laneEvents.padHeld);
        sound.run(false);
    }
    screen = Paused;
    pick = 0;
}
void openCalibration() {
    sound.run(false);
    calibrationRun = {};
    calibrationRun.horizon = 175000 / scrollSpeed();
    expiry = 0;
    screen = Calibrate;
}
void calibrationInput(Action a, int age = 0) {
    auto &c = calibrationRun;
    if (a == Back || (c.phase == calibration::Done && a == OK && ticks() >= c.nextStart)) {
        sound.run(false);
        screen = Menu;
        pick = 0;
        return;
    }
    if (a != OK && a != Pause)
        return;
    if (!c.running) {
        if (volume == 0 && !testing) {
            c.notice = "Aumente o volume em Configurações antes de iniciar.";
            return;
        }
        c.start();
    } else if (c.tap(sound.now() - age)) {
        const auto prior = prefs;
        int oldA = offset, oldV = videoOffset;
        offset = c.audio;
        videoOffset = c.video;
        try {
            persist();
        } catch (...) {
            prefs = prior;
            offset = oldA;
            videoOffset = oldV;
            c.phase = calibration::Watch;
            c.notice = "Falha ao salvar. Confira a pasta de instalação.";
        }
    }
}
#include "tour.h"
#include "../ui/betim_cues.h"
void handle(Action a, int eventAge = 0) {
    if (a == None)
        return;
    int dir = (a == Up || a == Left || a == LB) ? -1 : (a == Down || a == Right || a == RB) ? 1 : 0;
    if (screen == Tour) {
        tour::handle(a, dir);
        return;
    }
    if (screen == Menu) {
        if (dir)
            pick = (pick + 5 + dir) % 5;
        if (a == OK) {
            if (pick == 0)
                loadList();
            else if (pick == 1)
                tour::enter();
            else if (pick == 2)
                editor();
            else if (pick == 3) {
                screen = Settings;
                setting = 0;
            } else
                quit = true;
        }
    } else if (screen == Settings) {
        if (padPage) {
            if (a == Back || (a == OK && padRow == ds::Count)) {
                padPage = false;
                persist();
            } else if (a == Up || a == Down) {
                padRow = (padRow + dir + ds::Count + 1) % (ds::Count + 1);
            } else if (padRow < ds::Count && (dir || a == OK)) {
                auto &enabled = performance::options[padRow];
                enabled = dir ? dir > 0 : !enabled;
                persist();
            }
            return;
        }
        if (a == Back) {
            screen = Menu;
            persist();
            return;
        }
        if (a == Up || a == Down)
            setting = (setting + dir + 9) % 9;
        else if (dir || a == OK) {
            if (setting == 0) {
                volume = clamp(volume + dir * 5, 0, 100);
                sound.gain(volume);
            }
            if (setting == 1)
                offset = clamp(offset + dir * 5, -300, 300);
            if (setting == 2) {
                vibration = !vibration;
                if (vibration && pad)
                    SDL_GameControllerRumble(pad, 23000, 13000, 200);
            }
            if (setting == 3)
                fullscreen();
            if (setting == 4) {
                if (a == OK)
                    scrollOverride = 0;
                else if (!scrollOverride)
                    scrollOverride = clamp(rules[diff].scroll + dir * 5, 50, 300);
                else
                    scrollOverride = clamp(scrollOverride + dir * 5, 50, 300);
            }
            if (setting == 5) {
                padPage = true;
                padRow = 0;
            }
            if (setting == 6) {
                openCalibration();
            }
            if (setting == 7) {
                rhythmAssist = dir ? dir > 0 : !rhythmAssist;
                persist();
            }
            if (setting == 8) {
                screen = Menu;
                persist();
            }
        }
    } else if (screen == Setlist) {
        if (a == Back) {
            sound.run(false);
            screen = Menu;
            pick = 0;
            return;
        }
        if (a == Square) {
            editor();
            return;
        }
        if (songs.empty())
            return;
        if (a == Pause && hasDuel()) {
            play(true);
            return;
        }
        if (a == Up || a == Down) {
            sound.run(false);
            sel = (sel + int(songs.size()) + dir) % int(songs.size());
        } else if (dir) {
            diff = (diff + dir + levels) % levels;
            persist();
        } else if (a == OK)
            play();
        else if (a == Triangle) {
            if (sound.active())
                sound.run(false);
            else {
                sound.set(decode(song().audio.c_str()));
                sound.seek(min(8000, sound.duration() / 5));
                sound.run(true);
            }
        }
    } else if (screen == Play) {
        if (a == Pause || a == Back)
            pauseRound(eventAge);
        if (rehearsal && (a == Triangle || a == Left || a == Right)) {
            const auto command = a == Triangle ? battle::Command::Arm
                                 : a == Left   ? battle::Command::Previous
                                               : battle::Command::Next;
            rehearsal->enqueue(sound.now() - offset - eventAge, command);
            return;
        }
        if (game.practice && (a == Left || a == Right)) {
            startPractice(practiceStart + dir * 8000);
            return;
        }
        if (a == Restart) {
            if (tour::preview::run)
                return tour::preview::restart();
            play(bool(rehearsal));
        }
        if (a == Triangle && canSkipIntro(sound.now() - offset)) {
            sound.seek(introTarget() + offset);
            game.held = laneEvents.reset(pad);
        }
        if (a == Square)
            game.activate(sound.now() - offset);
    } else if (screen == Paused) {
        if (rehearsal && pick == 2 && (a == OK || a == Left || a == Right)) {
            shakeStrength = (shakeStrength + (a == Left ? 100 : 25)) % 125;
            rehearsal->duel.setShake(shakeStrength);
            return;
        }
        if (rehearsal && a == Triangle) {
            returnPower = !returnPower;
            rehearsal->duel.setReturn(returnPower);
            return;
        }
        if (dir)
            pick = (pick + dir + 4) % 4;
        if (a == Restart || (a == OK && pick == 1)) {
            if (tour::preview::run)
                return tour::preview::restart();
            play(bool(rehearsal));
        } else if (a == OK && pick == 2) {
            if (!game.practice) {
                practiceNotes = game.notes;
                startPractice(sound.now() - 5000);
            } else
                startPractice(practiceStart);
        } else if (a == OK && pick == 3) {
            if (tour::preview::run)
                return tour::preview::exitPreview();
            if (tour::playing)
                tour::enter();
            else
                loadList();
        } else if (a == Pause || a == Back || a == OK) {
            screen = Play;
            if (rehearsal)
                rehearsal->resume(laneEvents.reset(pad));
            else
                game.held = laneEvents.reset(pad);
            sound.run(true);
        }
    } else if (screen == Results) {
        if (tour::preview::run)
            return tour::preview::result(a);
        if (rehearsal) {
            if (a == OK || a == Restart)
                play(true);
            else if (a == Back)
                loadList();
            return;
        }
        if (tour::playing) {
            if (a == Back || a == OK || a == Restart) {
                if (a == Back && tour::pending) {
                    if (tour::discardArmed)
                        tour::leave();
                    else
                        tour::discardArmed = true;
                    return;
                }
                if (!tour::settle(true))
                    return;
                if (game.failed && a != Back)
                    play();
                else if (a == Back)
                    tour::leave();
                else
                    tour::enter();
            }
            return;
        }
        if (a == OK || a == Restart)
            play();
        if (a == Back)
            loadList();
    }
}
int first() {
    return max(0, min(sel - 2, int(songs.size()) - 5));
}
betimui::GarageTakeResult tapeResult() {
    const auto &visit = tour::preview::run;
    if (!visit || !visit->room || visit->part != tour::preview::Part::Take)
        return {};
    const auto &menu = *visit->room;
    return betimui::garageTakeResult(menu.room(), bool(pad), menu.canReview());
}

void click(bool move) {
    if (screen == Tour) {
        tour::click(move);
        return;
    }
    if (screen == Menu) {
        for (int i = 0; i < 5; i++)
            if (over(36, 340 + 82 * i, 510, 76)) {
                pick = i;
                if (!move)
                    handle(OK);
                return;
            }
    } else if (screen == Paused) {
        for (int i = 0; i < 4; i++)
            if (over(570, 405 + i * 88, 460, 76)) {
                pick = i;
                if (!move)
                    handle(OK);
                return;
            }
    } else if (!move && screen == Settings) {
        if (padPage) {
            for (int i = 0; i <= ds::Count; ++i)
                if (over(236, 218 + i * 51, 1109, 47)) {
                    padRow = i;
                    handle(OK);
                    return;
                }
            return;
        }
        for (int i = 0; i < 9; i++)
            if (over(238, 235 + i * 44, 1109, 42)) {
                setting = i;
                handle(i >= 5 ? OK : mx < 905 ? Left : Right);
                return;
            }
    } else if (!move && screen == Setlist) {
        if (hasDuel() && over(895, 576, 551, 68))
            handle(Pause);
        else if (my >= 790)
            handle(mx < 365 ? OK : mx < 840 ? Square : mx < 1220 ? Triangle : Back);
        else if (my >= 650 && mx >= 853)
            handle(mx < 1170 ? Left : Right);
        else if (mx < 850 && my >= 166 && my < 716) {
            int j = first() + (my - 166) / 110;
            if (j < songs.size()) {
                sel = j;
                sound.run(false);
            }
        }
    } else if (!move && screen == Results) {
        if (over(417, 660, 365, 72))
            handle(OK);
        else if (over(818, 660, 365, 72))
            handle(Back);
        else if (tapeResult().labelHit(mx, my))
            handle(Triangle);
    }
}
// Render the newly opened career question before accepting another
// confirmation. Never suppress the first note after entering Play.
void dispatch(const SDL_Event &e, input::Focus &focus) {
    if (focus.suppressed())
        return;
    const auto active = screen;
    const bool visit = tour::preview::run.has_value();
    const bool pressed = e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT;
    if (pressed || e.type == SDL_MOUSEMOTION)
        click(e.type == SDL_MOUSEMOTION);
    const auto command = action(e);
    handle(command, input::age(SDL_GetTicks(), e.common.timestamp));
    if ((active == Play && screen == Paused) ||
        (visit && ((active == Results && screen == Tour) || (active == Tour && screen == Results))) ||
        (screen == Tour && (visit || tour::preview::run) && (pressed || command == OK || command == Back)))
        focus.ignoreBatch = true;
}

void title() {
    blit(menuArt);
    for (int i = 0; i < 5; i++) {
        int y = 340 + 82 * i;
        if (pick == i)
            tape(36, y, 505, 76);
        txt(items[i], 69, y + 39, 53, i == pick ? black : white, false, 444);
    }
    box(30, 778, 601, 92, alpha(black, 209));
    small(pad ? string("Conectado   /   ") + SDL_GameControllerName(pad)
              : "Teclado   /   Conecte o DualSense por USB ou Bluetooth",
          53, 802, 19, cyan, false, 562);
    txt(pad ? "X   SELECIONAR      DIRECIONAL   NAVEGAR" : "ENTER   SELECIONAR      SETAS   NAVEGAR", 49, 841,
        25, white);
}
void settings() {
    blit(menuArt);
    box(0, 0, 1600, 900, alpha(black, 165));
    box(205, 60, 1190, 784, alpha(black, 236));
    tape(240, 93, 504, 80);
    if (padPage) {
        txt("DUALSENSE", 265, 130, 54, black);
        small(ds::dual(pad) ? "Controle PS5 conectado" : "Conecte o DualSense diretamente ao Windows", 790,
              132, 21, cyan, false, 540);
        const char *label[] = {"LUZ RGB",
                               "INCLINAR PARA ATIVAR",
                               "GATILHOS ADAPTATIVOS",
                               "RESPOSTA TÁTIL USB",
                               "MICROFONE DO CONTROLE",
                               "LEDS DE JOGADOR",
                               "MODO SHOWMAN",
                               "ALAVANCA DE DISTORÇÃO",
                               "BATIMENTO CARDÍACO",
                               "VOLTAR"};
        const char *hint[] = {
            "A luz acompanha o combo, a energia baixa e o poder.",
            "Comece nivelado. Eleve o lado esquerdo a 45° por 150 ms com ao menos meia barra.",
            "Resistência leve em L2 e R2 durante notas sustentadas.",
            "Requer vibração e saída USB de quatro canais. Sem ela, usa vibração comum.",
            "Só mede volume local durante a partida. Sem gravação. Faça barulho para animar a plateia.",
            "Até cinco luzes indicam a carga de poder.",
            "Mova o controle no ritmo dos acertos. Pontuação de palco separada da precisão.",
            "Incline para frente ou para trás ao segurar notas. Requer guitarra isolada.",
            "Pulso duplo quando o desempenho estiver baixo. Requer vibração.",
            "Voltar às configurações gerais."};
        for (int i = 0; i <= ds::Count; i++) {
            int y = 218 + i * 51;
            if (padRow == i)
                tape(236, y, 1109, 42);
            C c = padRow == i ? black : white;
            txt(label[i], 265, y + 24, 29, c);
            if (i < ds::Count)
                txt(performance::options[i] ? "<   LIGADO   >" : "<   DESLIGADO   >", 1125, y + 24, 27,
                    padRow == i ? black : (performance::options[i] ? cyan : dim), true);
        }
        small(hint[padRow], 800, 760, 20, white, true, 1060);
        small("Direcional   /   Escolher e ajustar      •      X   /   Alternar      •      Círculo   /   "
              "Voltar",
              800, 801, 18, dim, true, 1050);
        return;
    }
    txt("CONFIGURAÇÕES", 265, 130, 54, black);
    small(pad ? string("Controle   /   ") + SDL_GameControllerName(pad)
              : "Conecte o DualSense via USB de dados ou Bluetooth",
          245, 209, 23, cyan);
    string names[] = {
        "VOLUME",    "ATRASO DO ÁUDIO",        "VIBRAÇÃO",       "TELA CHEIA", "VELOCIDADE DA PISTA",
        "DUALSENSE", "CALIBRAR ÁUDIO E VÍDEO", "AJUDA DE RITMO", "VOLTAR"};
    string vals[] = {to_string(volume) + " %",
                     to_string(offset) + " ms",
                     vibration ? "LIGADA" : "DESLIGADA",
                     "F11",
                     scrollOverride ? scrollLabel(scrollOverride) : "AUTO",
                     "AJUSTAR",
                     "INICIAR",
                     rhythmAssist ? "LIGADA" : "DESLIGADA",
                     ""};
    for (int i = 0; i < 9; i++) {
        int y = 235 + 44 * i;
        if (i == setting)
            tape(236, y, 1109, 42);
        C c = i == setting ? black : white;
        txt(names[i], 265, y + 25, 32, c);
        if (i != 8)
            txt("<     " + vals[i] + "     >", 955, y + 25, 31, c, true);
    }
    small(setting == 7 ? "QUASE aceita até 45 ms extras, vale 40 pontos e mantém o combo. Recordes separados."
          : setting == 4
              ? "Esquerda e direita ajustam a pista. X ou Enter restaura o automático. O áudio mantém o "
                "ritmo."
              : "Teste os botões abaixo. Se você ouve a música depois das notas, aumente o atraso.",
          800, 659, 20, white, true);
    for (int i = 0; i < 5; i++) {
        int x = 460 + 170 * i;
        oval(x, 731, 58, 35, paint[i]);
        if (!down(i))
            oval(x, 731, 54, 31, black);
        txt(keyName[i], x, 731, 29, down(i) ? black : white, true);
        small(string(1, "ASDFG"[i]), x, 795, 20, dim, true);
    }
}
void albumCover(const Song &track) {
    static fs::path last;
    static SDL_Texture *cover = nullptr;
    if (track.dir != last) {
        if (cover)
            SDL_DestroyTexture(cover);
        cover = nullptr;
        last = track.dir;
        const auto file = last / "capa.png";
        std::error_code err;
        if (fs::is_regular_file(file, err)) {
            try {
                cover = art(file.c_str());
            } catch (const std::exception &) {
                // Optional cover. Leave the built-in sleeve visible if this PNG is unreadable.
            }
        }
    }
    if (cover) {
        box(895, 80, 532, 490, black);
        blit(cover, 922, 86, 478, 478);
        outline(921, 85, 480, 480, white);
    }
}
void setlist() {
    blit(setArt);
    box(42, 145, 807, 610, C{18, 16, 16, 255});
    if (songs.empty())
        txt("IMPORTE SUA MÚSICA NO EDITOR", 440, 410, 37, white, true);
    int f = first();
    for (int i = f; i < min(f + 5, int(songs.size())); i++) {
        int y = 166 + (i - f) * 110;
        if (i == sel)
            tape(56, y, 775, 102);
        else
            box(65, y, 750, 101, C{36, 32, 31, 255});
        C c = sel == i ? black : white;
        txt((i < 9 ? "0" : "") + to_string(i + 1), 80, y + 48, 37, c);
        txt(upper(songs[i].title), 172, y + 35, 45, c, false, 626);
        small(upper(songs[i].artist), 185, y + 78, 19, c, false, 600);
    }
    if (!songs.empty()) {
        albumCover(song());
        small(to_string(sel + 1) + " / " + to_string(songs.size()) + "     •     " + to_string(song().bpm) +
                  " BPM",
              86, 730, 19, dim);
        small("NORMAL   " + to_string(prefs.value(recordID(false), 0)), 363, 730, 18,
              rhythmAssist ? dim : cyan, false, 212);
        small("COM AJUDA   " + to_string(prefs.value(recordID(true), 0)), 589, 730, 18,
              rhythmAssist ? cyan : dim, false, 234);
    }
    if (hasDuel()) {
        tape(895, 576, 551, 68);
        txt(pad ? "OPTIONS    DUELO COM JÔ" : "ESPAÇO    DUELO COM JÔ", 1170, 610, 35, black, true, 495);
    }
    box(895, 656, 551, 111, black);
    chip(918, 678, 80, 65, pad ? "L1" : "<", false, 34);
    chip(1344, 678, 80, 65, pad ? "R1" : ">", false, 34);
    txt(diffName[diff], 1172, 692, 38, levelColor[diff], true, 326);
    small(to_string(rules[diff].lanes) + " cores    /    " + scrollLabel(scrollSpeed()) + "    /    ±" +
              to_string(rhythm::hitWindow(diff, rhythmAssist)) + " ms",
          1172, 737, 17, white, true, 330);
    box(0, 781, 1600, 119, black);
    string lab[] = {"JOGAR", "EDITAR NOTAS", sound.active() ? "PARAR" : "PRÉVIA", "VOLTAR"};
    string k[] = {"ENTER", "E", "P", "ESC"};
    int x[] = {70, 422, 882, 1255};
    C col[] = {paint[3], {255, 99, 198, 255}, paint[0], red};
    for (int i = 0; i < 4; i++) {
        int a = x[i];
        if (pad) {
            oval(a, 841, 28, 28, col[i]);
            oval(a, 841, 24, 24, black);
            if (i == 0) {
                stroke(a - 12, 829, a + 12, 853, 4, col[i]);
                stroke(a - 12, 853, a + 12, 829, 4, col[i]);
            }
            if (i == 1)
                outline(a - 13, 828, 26, 26, col[i]);
            if (i == 2) {
                stroke(a - 15, 852, a, 825, 3, col[i]);
                stroke(a + 15, 852, a, 825, 3, col[i]);
                stroke(a + 15, 852, a - 15, 852, 3, col[i]);
            }
            if (i == 3) {
                oval(a, 841, 15, 15, col[i]);
                oval(a, 841, 12, 12, black);
            }
        } else
            small(k[i], a, 841, 22, col[i], true);
        txt(lab[i], a + 44, 841, 38);
    }
}
show::StageNotice stageNotice;
int toastTop() {
    // The visit panels have a back and confirm legend centred on y=805.
    return screen == Tour && tour::preview::run ? 844 : 809;
}

void toggleStage() {
    show::animated = !show::animated;
    if (screen == Play || screen == Paused)
        stageNotice.announce(show::animated, ticks(), game.generation());
    else
        toast(show::animated ? "Palco animado" : "Palco estático");
}

void draw() {
    color(black);
    SDL_RenderClear(ren);
    if (screen == Menu)
        title();
    if (screen == Tour)
        tour::draw();
    if (screen == Settings)
        settings();
    if (screen == Calibrate)
        calibrationRun.draw();
    if (screen == Setlist)
        setlist();
    const auto &careerVisit = tour::preview::run;
    const auto *careerTake = rehearsal && careerVisit && careerVisit->part == tour::preview::Part::Duel &&
                               careerVisit->sequence
                           ? &careerVisit->sequence->sequence()
                           : nullptr;
    const auto countView = betimui::stagePresentation(careerTake, show::animated);
    if (screen == Play || screen == Paused)
        highway(sound.now() - offset, song(), videoOffset, performance::whammyAmount,
                rehearsal ? rehearsal->extraNote(battle::Side::Player) : std::nullopt, countView.drumRest,
                countView.lastChordMs, screen == Play && rehearsal ? rehearsal->guardMarks() : std::nullopt);
    if (screen == Play && rehearsal) {
        // Let Nina count in. The central shield covers her sticks until the fourth beat.
        const auto *cut = rehearsal->cutAttempt();
        if (countView.showDuelHud)
            showduel::drawDuelHud(rehearsal->duel, rehearsal->selected, game.hp, rehearsal->opponent().hp,
                                  returnPower, rehearsal->extraAvailable(), rehearsal->stringAvailable(),
                                  rehearsal->stealAvailable(), cut && cut->state() == battle::CutState::Reserved,
                                  rehearsal->improvAvailable(), rehearsal->riffCall(),
                                  rehearsal->guardLost(), rehearsal->riffResponse());
        if (cut)
            showduel::drawCutCue(showduel::cutCue(
                *cut, rehearsal->duel, true, 0, bool(pad), rehearsal->improvAttempt() != nullptr,
                rehearsal->cutPending()));
        if (const auto *phrase = rehearsal->improvAttempt())
            showduel::drawImprovCue(
                showduel::improvCue(*phrase, rehearsal->duel.time(), rehearsal->lastImprov()));
        // A receipt replaces the offer only on the downbeat. Neither
        // the HUD nor a paused frame is allowed to settle the transfer.
        if (rehearsal->stealAvailable()) {
            const auto &duel = rehearsal->duel;
            const auto receipt = showduel::stealCue(rehearsal->lastSteal(), duel);
            const bool selected = rehearsal->selected == battle::Power::Steal;
            showduel::drawStealCue(receipt.visible() ? receipt : showduel::stealPreviewCue(duel, selected));
        }
        // The last repair stays visible briefly after the duel clears
        // its active target. Only the affected side has a visible cue.
        for (auto side : {battle::Side::Player, battle::Side::Rival}) {
            const auto status =
                showduel::stringRepairCue(rehearsal->stringEffect(), side, rehearsal->duel.time());
            if (status.visible())
                showduel::drawStringRepairCue(status);
        }
    }
    if (screen == Play && tour::preview::run && tour::preview::run->part == tour::preview::Part::Take) {
        const auto &visit = *tour::preview::run;
        betimui::drawGarageRecording(
            betimui::garageRecording(visit.room->room(), visit.take, game, sound.snapshot(), false));
    }
    if (screen == Play && rehearsal && tour::preview::run) {
        const auto &sequence = tour::preview::run->sequence->sequence();
        const int ms = sound.now() - offset;
        if (ms >= 0 && ms < tour::preview::sc::Sequence::trackEnd)
            betimui::drawCue(betimui::highwayCue(sequence, show::animated));
    }
    if (screen == Play && performance::options[ds::Showman] && pad && !game.practice) {
        const auto &s = performance::show;
        bool fresh = sound.now() - offset - s.last < 800;
        box(18, 207, 285, 46, alpha(black, 215));
        small("PALCO   +" + to_string(s.points), 35, 230, 21, fresh ? yellow : cyan);
    }
    if (screen == Play && performance::audio.mic)
        small("MIC", 244, 230, 15, paint[0]);
    if (screen == Play && game.practice) {
        box(510, 22, 580, 80, alpha(black, 216));
        txt("TREINO   " + fmt(practiceStart) + "  -  " + fmt(practiceStop), 800, 46, 28, yellow, true);
        small("Esquerda / direita    trocar trecho     •     Sem recorde", 800, 80, 17, white, true);
    }
    if (screen == Paused) {
        box(0, 0, 1600, 900, alpha(black, 185));
        txt("PAUSA", 800, 291, 97, yellow, true);
        string opts[] = {"CONTINUAR", game.practice ? "JOGAR FAIXA INTEIRA" : "REINICIAR",
                         game.practice ? "REPETIR TRECHO" : "TREINAR TRECHO",
                         tour::playing || tour::preview::run ? "VOLTAR À CARREIRA" : "VOLTAR À SETLIST"};
        if (rehearsal) {
            opts[2] = "TREMOR    < " + to_string(shakeStrength) + "% >";
            small(string(pad ? "Triângulo" : "P") + "    /    " +
                      (returnPower ? "Devolução automática" : "Só bloqueio") +
                      "      •      Setas para escolher o poder durante a rodada",
                  800, 370, 21, white, true, 1100);
        } else
            small("Treino repete 10 segundos sem eliminação ou recorde.", 800, 370, 21, white, true);
        for (int i = 0; i < 4; i++)
            chip(570, 405 + i * 88, 460, 76, opts[i], pick == i, 35);
    }
    if (screen == Play || screen == Paused)
        stageNotice.draw(ticks(), game.generation());
    if (screen == Results) {
        blit(stage);
        box(0, 0, 1600, 900, alpha(black, 148));
        if (rehearsal) {
            showduel::drawDuelResult(
                rehearsal->result() == battle::Outcome::Win, rehearsal->result() == battle::Outcome::Tie,
                game.hp, rehearsal->opponent().hp, rehearsal->attacks(battle::Side::Player),
                rehearsal->attacks(battle::Side::Rival), rehearsal->perfectAttacks(battle::Side::Player),
                rehearsal->perfectAttacks(battle::Side::Rival), tour::preview::run.has_value(),
                game.failed || rehearsal->opponent().failed);
            return;
        }
        box(358, 97, 884, 690, alpha(black, 236));
        tape(489, 140, 622, 85);
        const auto take = tapeResult();
        txt(game.failed ? (take.visible() ? "FIM DO ENSAIO" : "FIM DE SHOW") : upper(song().title),
            800, 181, 56, black, true, 558);
        txt(diffName[diff] + "   /   " + to_string(game.hits) + " DE " + to_string(game.notes.size()) +
                " NOTAS",
            800, 268, 30, white, true);
        txt(to_string(game.score), 800, 371, 111, white, true);
        if (take.visible())
            small(take.line, 800, 618, 22, yellow, true, 820);
        else if (tour::preview::run && tour::preview::run->show)
            small(betimui::contractResult(tour::preview::run->show->set(), game.failed), 800, 618, 22,
                  yellow, true, 820);
        else if (tour::preview::run)
            small(game.failed ? "Sem cachê. O horário da abertura continua reservado."
                              : "Show concluído. Confira o acerto do ensaio.",
                  800, 618, 22, yellow, true);
        else if (tour::playing)
            small(tour::discardArmed
                      ? "O cachê ainda não foi salvo. Volte de novo para sair sem este resultado."
                  : tour::offerRestore
                      ? "Arquivo ausente. Restaurar a cópia desta etapa e gravar o resultado?"
                  : tour::pending ? "Erro ao salvar. Confirme para tentar de novo."
                                  : "Cachê   R$ " + to_string(game.failed ? 0 : tour::band.lastPay) +
                                        "     /     Caixa   R$ " + to_string(tour::band.cash),
                  800, 618, 22, yellow, true);
        else if (performance::show.points)
            small("SHOWMAN   +" + to_string(performance::show.points) + "   /   Pontos de palco", 800, 618,
                  22, cyan, true);
        if (game.failed)
            txt(tour::preview::run && game.hp > 0 ? "ÁUDIO INTERROMPIDO" : "DESEMPENHO ZERADO",
                800, 485, 42, red, true);
        else
            for (int i = 0; i < 5; i++) {
                float x = 600 + i * 100;
                C c = game.pct() >= array<int, 5>{20, 45, 65, 85, 95}[i] ? yellow : shade(white, .22f);
                for (int k = 0; k < 5; k++) {
                    float a = 1.256637f * k - 1.5708f;
                    poly({{x + 37 * cos(a), 485 + 37 * sin(a)},
                          {x + 16 * cos(a + .77f), 485 + 16 * sin(a + .77f)},
                          {x + 16 * cos(a - .77f), 485 + 16 * sin(a - .77f)},
                          {x, 485}},
                         c);
                }
                oval(x, 485, 13, 13, c);
            }
        small("Acerto   " + to_string(game.pct()) + "%        Perfeitas   " + to_string(game.perfect) +
                  "        Maior combo   " + to_string(game.best),
              800, 576, 26, cyan, true);
        if (take.visible()) {
            chip(417, 660, 365, 72, take.primary, true, 29);
            chip(818, 660, 365, 72, take.secondary, false, 27);
            take.drawLabel(chip);
            return;
        }
        if (tour::preview::run) {
            chip(417, 660, 365, 72, string(pad ? "X    " : "ENTER    ") +
                                         (game.failed ? "TENTAR DE NOVO" : "CONTINUAR"), true, 29);
            chip(818, 660, 365, 72, pad ? "CÍRCULO    SAIR DO ENSAIO" : "ESC    SAIR DO ENSAIO", false, 27);
            return;
        }
        if (tour::playing) {
            chip(417, 660, 365, 72,
                 string(pad ? "X    " : "ENTER    ") + (tour::offerRestore             ? "RESTAURAR"
                                                        : tour::pending || game.failed ? "TENTAR DE NOVO"
                                                                                       : "CONTINUAR"),
                 true, 29);
            chip(818, 660, 365, 72,
                 string(pad ? "CÍRCULO    " : "ESC    ") + (tour::discardArmed ? "SAIR SEM SALVAR" : "MENU"),
                 false, 30);
            return;
        }
        chip(417, 660, 365, 72, pad ? "X    TOCAR DE NOVO" : "ENTER    TOCAR DE NOVO", true, 30);
        chip(818, 660, 365, 72, pad ? "CÍRCULO    SETLIST" : "ESC    SETLIST", false, 30);
    }
}
void update() {
    if (screen == Calibrate && calibrationRun.running && !sound.active())
        calibrationRun.stop("Faltaram alguns toques. Inicie a etapa novamente.");
    if (screen != Play) {
        performance::stop();
        return;
    }
    const auto audio = sound.snapshot();
    const int t = audio.now - offset;
    int before = game.hits;
    bool extraHit = false;
    if (rehearsal) {
        laneEvents.advance(*rehearsal, t, SDL_GetTicks(), input::keyboard(), input::controller(pad));
        extraHit = extraFeedback();
        syncStringEffect();
    } else
        laneEvents.advance(game, t, SDL_GetTicks(), input::keyboard(), input::controller(pad));
    performance::update(t, before, song().bpm, vibration, extraHit);
    sound.presence(game.combo, game.boost > t);
    if (rehearsal) {
        if (tour::preview::run && audio.interrupted() &&
            !game.failed && !rehearsal->opponent().failed) {
            pauseRound();
            toast("Áudio interrompido. Retome ou reinicie o duelo.");
            return;
        }
        if (!audio.active)
            rehearsal->step(rehearsal->duel.end(), game.held);
        const bool finished = rehearsal->result() != battle::Outcome::Playing &&
                              (game.failed || rehearsal->opponent().failed || !audio.active);
        if (tour::preview::run)
            tour::preview::track(t, finished);
        if (finished) {
            sound.run(false);
            if (game.failed)
                sound.boo();
            screen = Results;
        }
        return;
    }
    if (game.practice) {
        if (t >= practiceStop || !audio.active)
            startPractice(practiceStart);
        return;
    }
    if (tour::preview::run && tour::preview::run->part == tour::preview::Part::Take) {
        if (game.failed || !audio.active)
            tour::preview::finishTake(audio);
        return;
    }
    if (game.failed) {
        sound.run(false);
        sound.boo();
        screen = Results;
        tour::result();
        return;
    }
    if (!audio.active) {
        screen = Results;
        if (tour::preview::run) {
            if (audio.interrupted()) {
                game.failed = true;
                return;
            }
            if (tour::preview::run->part == tour::preview::Part::ContractSong)
                return; // Commit the attempt only when the player confirms the result.
            check(tour::preview::run->sequence->finishOpening(), "A abertura não pôde ser confirmada.");
            return;
        }
        tour::result();
        prefs[recordID(game.assist)] = max(game.score, prefs.value(recordID(game.assist), 0));
        persist();
    }
}
#ifdef RIFF_DUEL_TEST
#include "duel_smoke.h"
#include "visit_smoke.h"
#endif
void test() {
    ofstream report("teste-jogo.txt");
    if (pad) {
        SDL_GameControllerClose(pad);
        pad = nullptr;
    }
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    int device = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                           SDL_CONTROLLER_BUTTON_MAX, 0);
    check(device >= 0, "Conexão virtual");
    pad = SDL_GameControllerOpen(device);
    check(pad, "Leitura do controle virtual");
    auto joy = SDL_GameControllerGetJoystick(pad);
    auto input = [&](int lane) {
        SDL_JoystickSetVirtualAxis(joy, SDL_CONTROLLER_AXIS_TRIGGERLEFT, lane == 0 ? 32767 : -32768);
        SDL_JoystickSetVirtualAxis(joy, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, lane == 3 ? 32767 : -32768);
        SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, lane == 1);
        SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, lane == 2);
        SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_A, lane == 4);
        SDL_JoystickUpdate();
    };
    for (int lane = -1; lane < 5; lane++) {
        input(lane);
        for (int i = 0; i < 5; i++)
            check(down(i) == (lane == i), "Mapeamento virtual " + keyName[i]);
    }
    input(-1);
    report << "L2 L1 R1 R2 X OK\n";
#ifdef RIFF_DUEL_TEST
    if (wcsstr(GetCommandLineW(), L"--teste-visita")) {
        testVisit();
        report << "Visita OK\n";
        return;
    }
    if (wcsstr(GetCommandLineW(), L"--teste-duelo")) {
        testDuel();
        report << "Duelo OK\n";
        return;
    }
#endif
    int used[3] = {};
    for (int tick = 0; tick < 64; tick++) {
        auto frame = show::choreography(.25f * tick, false, false);
        used[0] |= 1 << frame.lead;
        used[1] |= 1 << frame.bass;
        used[2] |= 1 << frame.drums;
    }
    check(used[0] == 255 && used[1] == 255 && used[2] == 255, "Quadros da banda");
    report << "Banda: 24 poses OK\n";
    draw();
    shot("menu");
    handle(OK);
    draw();
    shot("set");
    for (sel = 0; sel < songs.size(); sel++) {
        auto name = song().dir.filename();
        if (name != L"Asfalto" && name != L"Pitty" && name != L"Sunshine")
            continue;
        report << utf(name.wstring()) << "\n";
        screen = Setlist;
        diff = 0;
        handle(LB);
        check(diff == 4, "Insano");
        draw();
        shot("set-" + utf(name.wstring()));
        handle(RB);
        check(diff == 0, "Volta");
        for (diff = 0; diff < levels; diff++) {
            play();
            sound.run(false);
            auto &v = game.notes;
            check(game.lanes == rules[diff].lanes && game.scroll == rules[diff].scroll, "Perfil do nível");
            check(sound.speed == 1.0, "Áudio alterado");
            int cursor = 0;
            array<int, 5> release{};
            for (int t = 0; t < sound.duration(); t += 10) {
                while (cursor < v.size() && v[cursor].t <= t) {
                    auto n = v[cursor++];
                    release[n.l] = n.t + max(50, n.d);
                }
                array<bool, 5> buttons{};
                for (int i = 0; i < 5; i++)
                    buttons[i] = release[i] > t;
                game.step(t, buttons);
                if (game.power == 100)
                    game.activate(t);
                if (diff == 4 && t == (name == L"Sunshine" ? 153920 : sel == 0 ? 34540 : 67430)) {
                    sound.seek(t);
                    draw();
                    shot("insano-" + utf(name.wstring()));
                }
                if (diff == 2 && t == 34540) {
                    sound.seek(t);
                    draw();
                    shot("jogo");
                }
            }
            check(game.hits == v.size() && game.perfect == v.size() && game.pct() == 100 &&
                      game.best == v.size(),
                  "Notas");
            if (diff == 2) {
                screen = Results;
                draw();
                shot("resultado");
            }
            report << diff << " " << game.hits << " acertos\n";
        }
    }
    sel = 0;
    diff = 4;
    game.reset({{1000, 0, 0}}, diff);
    game.step(934, {true, false, false, false, false});
    check(!game.hits, "Janela antecipada");
    game.reset({{1000, 0, 0}}, diff);
    game.step(1065, {true, false, false, false, false});
    check(game.hits == 1, "Janela tardia");
    play();
    sound.seek(15500);
    pauseRound();
    draw();
    shot("pause");
    pick = 2;
    handle(OK);
    check(game.practice && screen == Play, "Treino");
    int position = practiceStart;
    draw();
    shot("treino");
    sound.seek(practiceStop);
    update();
    check(game.practice && sound.now() < position, "Loop");
    handle(Right);
    check(practiceStart > position, "Avanço");
    handle(Restart);
    check(!game.practice, "Sair do treino");
    sound.seek(20000);
    update();
    check(screen == Results && game.failed, "Derrota");
    draw();
    shot("derrota");
    report << "Janela, treino, derrota OK\n";
    diff = 2;
    play();
    SDL_Delay(120);
    check(sound.now() > 0, "Callback");
    sound.run(false);
    auto n = game.notes.front();
    input(n.l);
    game.step(n.t, {down(0), down(1), down(2), down(3), down(4)});
    check(game.hits == 1, "Acerto de controle");
    input(-1);
    game.step(n.t + 25, {});
    check(game.broken == 1, "Sustentada solta");
    game.step(n.t + 1400, {});
    check(game.combo == 0 && game.hp < 55, "Erro");
    pauseRound();
    handle(Pause);
    check(sound.active(), "Pausa");
    pauseRound();
    auto frozen = sound.now();
    draw();
    SDL_Delay(50);
    check(sound.now() == frozen, "Pausa no palco");
    show::animated = false;
    draw();
    show::animated = true;
    handle(Pause);
    game.practice = false;
    game.failed = false;
    game.hp = 100;
    game.state.assign(game.notes.size(), 1);
    sound.seek(sound.duration());
    SDL_Delay(120);
    update();
    check(screen == Results, "Fim");
    SDL_JoystickDetachVirtual(device);
    padScan();
    check(!pad || SDL_GameControllerGetAttached(pad), "Desconexão");
    screen = Settings;
    setting = 4;
    handle(Right);
    check(scrollOverride == 120, "Velocidade manual");
    handle(OK);
    check(scrollOverride == 0, "Velocidade automática");
    draw();
    shot("config");
    setting = 7;
    handle(Left);
    check(!rhythmAssist && recordID(false) != recordID(true), "Desligar ajuda");
    handle(OK);
    check(rhythmAssist, "Ajuda de ritmo");
    setting = 5;
    handle(OK);
    check(padPage, "Página DualSense");
    padRow = ds::Mic;
    draw();
    shot("dualsense");
    handle(Back);
    check(!padPage, "Retorno DualSense");
    setting = 6;
    handle(OK);
    check(screen == Calibrate && !calibrationRun.running, "Abrir calibração");
    draw();
    shot("calibracao");
    for (int pass = 0; pass < 2; pass++) {
        auto &c = calibrationRun;
        c.nextStart = 0;
        calibrationInput(OK);
        check(c.running && !c.tap(0), "Pré-contagem");
        if (pass) {
            sound.seek(c.first() - 155);
            draw();
            shot("calibracao-video");
        }
        for (int i = 0; i < 16; i++) {
            int error = i == 2 ? 240 : pass ? -15 : 43;
            int time = c.first() + c.period() * i + error;
            bool done = c.tap(time);
            check(done == (pass == 1 && i == 15), "Conclusão de etapa");
            check(!c.tap(time + 12), "Toque duplicado");
        }
    }
    check(calibrationRun.audio == 43 && calibrationRun.video == -15, "Medianas");
    check(noteY(0, calibrationRun.horizon) == 754, "Alvo");
    for (int speed = 50; speed <= 300; speed += 5) {
        int horizon = 175000 / speed;
        check(noteY(0, horizon) == hitY && noteY(float(horizon), horizon) == skyline, "Alinhamento da pista");
        for (int ms = 1; ms <= horizon; ++ms)
            check(noteY(float(ms), horizon) < noteY(float(ms - 1), horizon), "Movimento da pista");
    }
    game.reset({{48465, 0, 0}}, 4);
    check(canSkipIntro(0) && !canSkipIntro(introTarget()) && introTarget() == 46465, "Pular intro");
    screen = Menu;
    pick = 1;
    handle(OK);
    check(screen == Tour && tour::band.stage == career::Stage::Decision, "Carreira");
    draw();
    shot("garagem");
    handle(OK);
    check(tour::band.chemistry == 65 && tour::band.stage == career::Stage::Garage, "Ensaio");
    handle(OK);
    check(tour::playing && screen == Play, "Iniciar garagem");
    pauseRound();
    pick = 3;
    handle(OK);
    check(screen == Tour && !tour::playing && !tour::band.cash, "Sair do show");
    handle(OK);
    sound.run(false);
    game.failed = true;
    update();
    check(screen == Results && !tour::band.cash, "Derrota sem pagamento");
    handle(OK);
    for (int gig = 0; gig < 2; ++gig) {
        sound.run(false);
        game.hits = int(game.notes.size());
        game.state.assign(game.notes.size(), 1);
        sound.seek(sound.duration());
        update();
        check(screen == Results && !tour::pending && !game.failed, "Fechar show");
        handle(OK);
        if (gig == 0) {
            check(tour::band.cash == 200 && tour::band.stage == career::Stage::Club, "Cachê");
            draw();
            shot("bar");
            handle(Down);
            handle(OK);
            check(tour::band.cash == 50 && tour::band.guitar == 2, "Captador");
            handle(Back);
            handle(OK);
            check(tour::band.cash == 50 && tour::band.guitar == 2, "Retomar");
            handle(OK);
        }
    }
    check(screen == Tour && tour::band.stage == career::Stage::Complete && tour::band.cash == 675,
          "Fim de capítulo");
    draw();
    shot("capitulo");
    handle(Triangle);
    check(tour::profile == 1 && !fs::exists(tour::savePath()) && tour::band.cash == 0, "Vaga nova");
    handle(Down);
    handle(OK);
    check(tour::band.choice == career::Choice::Promote, "Escolha da segunda banda");
    check(tour::profiles().hasBackup(1), "Cópia de segurança da segunda banda");
    // Move just the disposable fixture out of the way to exercise explicit recovery.
    check(testing && tour::savePath().parent_path().parent_path() == fs::path("Teste"), "Pasta de teste");
    fs::rename(tour::savePath(), tour::savePath().parent_path() / "copia-teste.sqlite3");
    tour::enter();
    check(tour::recovery && !fs::exists(tour::savePath()), "Recuperação opcional");
    check(tour::band.chemistry == 45 && tour::band.reputation == 12, "Prévia da cópia");
    draw();
    shot("recuperacao");
    handle(OK);
    check(!tour::recovery && tour::band.choice == career::Choice::Promote, "Retomar segunda banda");
    // A missing primary must never be recreated empty, even between play and payout.
    auto completeShow = [] {
        sound.run(false);
        game.hits = int(game.notes.size());
        game.state.assign(game.notes.size(), 1);
        sound.seek(sound.duration());
        update();
    };
    handle(OK);
    check(screen == Play, "Show da segunda banda");
    fs::rename(tour::savePath(), tour::savePath().parent_path() / "durante-show.sqlite3");
    completeShow();
    check(screen == Results && tour::pending && tour::offerRestore && !fs::exists(tour::savePath()),
          "Recuperação durante o show");
    handle(OK);
    check(screen == Tour && !tour::pending && tour::band.cash == 225, "Cachê após restaurar");
    check(tour::settle() && tour::profiles().load(1).cash == 225, "Cachê único");
    // Simulate a persistent storage failure in this disposable database.
    career::sqlite::Database(tour::savePath())
        .exec(
            "CREATE TRIGGER reject_show AFTER INSERT ON career_event BEGIN SELECT RAISE(FAIL,'teste'); END");
    handle(OK);
    completeShow();
    check(tour::pending && tour::profiles().load(1).cash == 225, "Resultado não gravado");
    handle(Back);
    check(screen == Results && tour::discardArmed, "Aviso de descarte");
    handle(OK);
    check(tour::pending && !tour::discardArmed, "Nova tentativa de gravação");
    handle(Back);
    handle(Back);
    check(screen == Menu && !tour::pending && tour::profiles().load(1).cash == 225, "Saída segura");
    career::sqlite::Database(tour::savePath()).exec("DROP TRIGGER reject_show");
    tour::enter();
    handle(Triangle);
    check(tour::profile == 2 && !fs::exists(tour::savePath()), "Terceira vaga");
    handle(Triangle);
    check(tour::profile == 0 && tour::band.cash == 675, "Isolamento das bandas");
    if (tour::preview::available())
        handle(Down);
    handle(OK);
    check(screen == Menu, "Voltar");
    report << "Carreira OK\n";
    report << "Calibração OK\n";
    report << "OK\n";
}
void run() {
    show::loadStage();
    if (!testing && fs::exists("perfil.json"))
        try {
            prefs = readJson("perfil.json");
            diff = clamp(prefs.value("nivel", 1), 0, levels - 1);
            scrollOverride = prefs.value("pista", 0);
            if (scrollOverride < 50 || scrollOverride > 300)
                scrollOverride = 0;
            volume = clamp(prefs.value("volume", 75), 0, 100);
            offset = clamp(prefs.value("atraso", 0), -300, 300);
            videoOffset = clamp(prefs.value("videoMs", 0), -300, 300);
            vibration = prefs.value("vibrar", true);
            rhythmAssist = prefs.value("ajudaRitmo", true);
            if (prefs.contains("dualsense") && prefs["dualsense"].is_object())
                for (int i = 0; i < ds::Count; ++i)
                    performance::options[i] = prefs["dualsense"].value(ds::keys[i], ds::defaults[i]);
        } catch (...) {
            prefs = J::object();
        }
    sound.gain(testing ? 0 : volume);
    songs = library();
    if (testing) {
        test();
        return;
    }
    if (wcsstr(GetCommandLineW(), L"--calibrar"))
        openCalibration();
    input::Focus focus;
    while (!quit) {
        focus.nextBatch();
        auto start = ticks();
        SDL_Event e;
        try {
            while (SDL_PollEvent(&e)) {
                const SDL_JoystickID prior =
                    pad ? SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) : -1;
                const bool interrupted = focus.interrupted(e, prior);
                if (e.type == SDL_CONTROLLERDEVICEREMOVED)
                    performance::stop();
                if (focus.dispatchCommon(e))
                    commonEvent(e);
                if (e.type == SDL_QUIT)
                    quit = true;
                if (interrupted && screen == Play) {
                    pauseRound(input::age(SDL_GetTicks(), e.common.timestamp));
                    focus.ignoreBatch = true;
                } else if (interrupted && screen == Tour && tour::preview::interruptPassage()) {
                    focus.ignoreBatch = true;
                } else if (interrupted && screen == Calibrate && calibrationRun.running) {
                    calibrationRun.stop("Etapa pausada. Inicie novamente quando estiver pronto.");
                    focus.ignoreBatch = true;
                }
                if (focus.suppressed())
                    continue;
                if (screen == Play)
                    laneEvents.push(e, prior);
                if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_F8)
                    toggleStage();
                if (screen == Calibrate) {
                    if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)
                        calibrationInput(OK, input::age(SDL_GetTicks(), e.common.timestamp));
                    else
                        calibrationInput(action(e), input::age(SDL_GetTicks(), e.common.timestamp));
                    continue;
                }
                if (screen == Setlist && e.type == SDL_WINDOWEVENT &&
                    e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
                    loadList();
                dispatch(e, focus);
            }
            if (!quit && screen == Tour && tour::preview::run)
                tour::preview::tick(!focus.suppressed());
            if (!quit)
                update();
            if (screen != Play || quit)
                performance::stop();
        } catch (exception &err) {
            toast(err.what(), 4500);
        }
        draw();
        present(toastTop());
        if (ticks() - start < 4)
            SDL_Delay(4);
    }
}
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return program("RiffStorm  /  Rock Brasil", []() {
        struct Shutdown {
            ~Shutdown() { performance::stop(); }
        } shutdown;
        run();
    });
}
