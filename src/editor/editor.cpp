#include "partida.h"
#include "importar.h"
#include "analysis.h"
#include "technique.h"
input::LaneEvents previewInput;
vector<Song> songs;
int current = 0, diff = 1, sel = -1, speed = 100;
Chart notes, original;
vector<Chart> undoStack, redoStack;
vector<float> peaks;
bool solo = false, loopOn = false, trying = false, scrub = false;
int loopA, loopB, viewMs = 3600, origin = 0, drag = 0, grab = 0, returnAt, stopAt;
const int X = 175, W = 1080, Y = 418, H = 68;
Song &song() {
    return songs.at(current);
}
int toX(int ms) {
    return X + int(double(ms - origin) * W / viewMs);
}
int toMs(int x) {
    return origin + (x - X) * viewMs / W;
}
int width(Note n) {
    return max(24, n.d * W / viewMs);
}
void centerAt(int ms) {
    origin = clamp(ms - viewMs / 2, 0, max(0, sound.duration() - viewMs));
}
void locate(int ms) {
    sound.seek(ms);
    centerAt(sound.now());
}
void wave() {
    peaks.assign(sound.duration() + 2, 0);
    for (int i = 0; i < sound.data.size() / 2; i++) {
        auto &v = peaks[int(i / 44.1)];
        v = max(v, abs(sound.data[i * 2]));
    }
}
void restoreLoop() {
    sound.loop(loopOn ? loopA : 0, loopOn ? loopB : 0);
}
void load(int i, int d) {
    auto c = songs[i].load(d);
    if (i != current || sound.data.empty() || solo) {
        sound.set(decode(songs[i].audio.c_str()));
        wave();
    }
    current = i;
    diff = d;
    solo = false;
    notes = original = c;
    undoStack.clear();
    redoStack.clear();
    sel = -1;
    loopOn = false;
    restoreLoop();
    sound.run(false);
    sound.rate(speed * .01);
    locate(c.empty() ? 0 : c[0].t);
    drag = 0;
}
void save() {
    auto v = notes;
    sort(v.begin(), v.end());
    int ends[5] = {-1, -1, -1, -1, -1};
    for (auto n : v) {
        if (n.t < ends[n.l] || n.t >= sound.duration() || n.t + n.d > sound.duration()) {
            locate(n.t);
            throw runtime_error("Verifique a sobreposição ou a duração da nota em " + fmt(n.t, true));
        }
        ends[n.l] = n.t + max(n.d, 1);
    }
    auto validated = v;
    rhythm::normalizeTechniques(validated);
    for (int i = 0; i < int(v.size()); ++i) {
        if (v[i].technique != validated[i].technique) {
            locate(v[i].t);
            sel = int(find(notes.begin(), notes.end(), v[i]) - notes.begin());
            throw runtime_error("Ligado inválido em " + fmt(v[i].t, true) + ". Use H para remover a marca.");
        }
    }
    auto path = song().dir / diffFile[diff];
    auto bak = path;
    bak += L".bak";
    if (fs::exists(path))
        fs::copy_file(path, bak, fs::copy_options::overwrite_existing);
    song().save(diff, notes);
    original = notes;
    toast("Mapa salvo. Abra a faixa no jogo para tocar a nova versão.");
}
bool canLeave() {
    sound.run(false);
    if (original == notes)
        return true;
    int rc = MessageBoxW(nullptr, L"Salvar as alterações antes de sair deste mapa?", L"RiffStorm Editor",
                         MB_YESNOCANCEL | MB_ICONQUESTION);
    if (rc == IDYES)
        save();
    return rc == IDYES || rc == IDNO;
}
void push() {
    if (undoStack.size() >= 64)
        undoStack.erase(undoStack.begin());
    undoStack.push_back(notes);
    redoStack.clear();
}
void toggleTechnique() {
    if (sel < 0)
        return;
    using rhythm::Technique;
    auto &currentTechnique = notes[sel].technique;
    auto next = currentTechnique == Technique::Pick ? editor::suggested(notes, sel) : Technique::Pick;
    if (next == currentTechnique) {
        toast("Marque uma subida ou volta curta entre notas simples, sem sustentações.");
        return;
    }
    push();
    currentTechnique = next;
    toast(next == Technique::Hammer ? "Hammer-on   /   Aperte a próxima cor mantendo a anterior."
          : next == Technique::Pull ? "Pull-off   /   Solte a cor mais alta no tempo da nota."
                                    : "Toque comum restaurado.");
}
void history(bool redo) {
    auto &a = redo ? redoStack : undoStack;
    auto &b = redo ? undoStack : redoStack;
    if (a.empty())
        return;
    b.push_back(notes);
    notes = move(a.back());
    a.pop_back();
    sel = -1;
    drag = 0;
}
void removeNote() {
    if (sel < 0)
        return;
    push();
    notes.erase(notes.begin() + sel);
    sel = -1;
    drag = 0;
}
void shift(int delta, bool length = false) {
    if (sel < 0)
        return;
    push();
    auto &n = notes[sel];
    if (length)
        n.d = clamp(n.d + delta, 0, sound.duration() - n.t);
    else
        n.t = clamp(n.t + delta, 0, max(0, sound.duration() - max(n.d, 1)));
    if (toX(n.t) < X || toX(n.t) > X + W)
        locate(n.t);
}
void toggle() {
    if (sound.now() >= sound.duration())
        locate(0);
    if (loopOn && (sound.now() >= loopB || sound.now() < loopA))
        locate(loopA);
    sound.run(!sound.active());
}
void repeatPart() {
    loopOn = !loopOn;
    loopA = origin;
    loopB = min(sound.duration(), origin + viewMs);
    restoreLoop();
    if (loopOn)
        sound.seek(loopA);
}
void changeSpeed() {
    speed = speed == 25 ? 100 : speed - 25;
    sound.rate(speed * .01);
}
fs::path stemPath() {
    for (auto ext : {"flac", "wav", "mp3"}) {
        auto path = song().dir / ("guitarra." + string(ext));
        if (fs::exists(path))
            return path;
    }
    return {};
}
void regenerate() {
    sound.run(false);
    if (MessageBoxW(
            nullptr,
            L"Gerar um novo mapa para esta dificuldade a partir da guitarra? Use Desfazer para reverter.",
            L"RiffStorm Editor", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    auto v = suggest(sound.data)[diff];
    check(!v.empty(), "Nenhuma nota detectada.");
    push();
    notes = move(v);
    sel = -1;
    locate(notes[0].t);
    toast("Sugestão pronta. Revise e salve quando quiser.");
}
void switchStem() {
    int t = sound.now();
    auto path = stemPath();
    if (!solo && !fs::exists(path)) {
        toast("Sem guitarra isolada. Use o botão + GUITARRA para anexar um áudio sincronizado.", 4000);
        return;
    }
    auto data = decode((solo ? song().audio : path).c_str());
    check(abs(int(data.size() / 88.2) - sound.duration()) <= 100,
          "A guitarra precisa ter a mesma duração da faixa.");
    data.resize(sound.data.size());
    sound.set(move(data));
    solo = !solo;
    wave();
    sound.seek(t);
    sound.rate(speed * .01);
    restoreLoop();
}
void attachStem() {
    sound.run(false);
    auto path = chooseFile();
    if (path.empty())
        return;
    auto data = decode(path.c_str());
    check(abs(int(data.size() / 88.2) - sound.duration()) <= 100,
          "A guitarra precisa ter a mesma duração da faixa.");
    auto dest = song().dir / (L"guitarra" + path.extension().wstring());
    check(stemPath().empty(), "Já existe uma guitarra nesta pasta.");
    fs::copy_file(path, dest);
    switchStem();
}
void preview() {
    returnAt = sound.now();
    stopAt = min(sound.duration(), origin + viewMs);
    auto sorted = notes;
    sort(sorted.begin(), sorted.end());
    rhythm::normalizeTechniques(sorted);
    auto v = rhythm::segment(sorted, origin, stopAt);
    if (v.empty()) {
        toast("Nenhuma nota no trecho visível.");
        return;
    }
    const int pickup = min(origin, v.front().t);
    game.reset(move(v), diff, 0, true);
    game.held = previewInput.reset(pad);
    trying = true;
    sound.loop();
    sound.seek(pickup - max(1750, game.horizon()));
    sound.run(true);
}
void stopPreview() {
    sound.run(false);
    trying = false;
    restoreLoop();
    sound.seek(returnAt);
    toast("Teste   /   " + to_string(game.hits) + " de " + to_string(game.notes.size()) + " notas");
}
void importSong(fs::path p = {}) {
    if (!songs.empty() && !canLeave())
        return;
    if (p.empty())
        p = chooseFile();
    if (p.empty())
        return;
    sound.run(false);
    const bool ai = analysis::available() && !(SDL_GetModState() & KMOD_SHIFT);
    auto dir = ai ? analysis::import(p) : importFile(p);
    auto v = library();
    int i = 0;
    while (i < v.size() && v[i].dir != dir)
        i++;
    check(i < v.size(), "Falha ao abrir música importada");
    songs = move(v);
    current = -1;
    load(i, diff);
    toast(ai ? "Guitarra isolada e cinco mapas prontos para revisão."
             : "Mapa rápido pela mixagem. Use IA/Instalar.cmd para separar a guitarra.",
          4500);
}
void zoom(int dir) {
    viewMs = clamp(int(viewMs * (dir > 0 ? .75 : 1.33333)), 600, 20000);
    centerAt(sound.now());
}
void click(int button) {
    if (over(1005, 24, 228, 64)) {
        importSong();
        return;
    }
    if (songs.empty())
        return;
    if (over(1274, 18, 305, 80)) {
        save();
        return;
    }
    if (over(17, 103, 61, 59) || over(782, 103, 61, 59)) {
        int k = mx < 100 ? -1 : 1;
        if (canLeave())
            load((current + int(songs.size()) + k) % int(songs.size()), diff);
        return;
    }
    if (over(860, 103, 260, 59)) {
        if (canLeave())
            load(current, (diff + 1) % levels);
        return;
    }
    if (over(1134, 103, 205, 59)) {
        history(false);
        return;
    }
    if (over(1353, 103, 224, 59)) {
        history(true);
        return;
    }
    if (my >= 175 && my < 246) {
        if (mx < 147)
            locate(0);
        else if (mx < 296)
            toggle();
        else if (mx < 416)
            sound.run(false);
        else if (mx < 613)
            repeatPart();
        else if (mx >= 1040 && mx < 1310)
            changeSpeed();
        else if (mx >= 1310)
            zoom(mx > 1440 ? 1 : -1);
        return;
    }
    if (over(X, 253, W, 36)) {
        scrub = true;
        locate((mx - X) * sound.duration() / W);
        return;
    }
    if (over(X, 289, W, 129)) {
        sound.seek(toMs(mx));
        return;
    }
    if (over(X, Y, W, 5 * H)) {
        sound.run(false);
        int lane = (my - Y) / H;
        sel = -1;
        for (int i = int(notes.size()) - 1; i >= 0; i--) {
            auto n = notes[i];
            int x = toX(n.t);
            if (n.l == lane && mx >= x - 3 && mx < x + width(n) + 4) {
                sel = i;
                break;
            }
        }
        if (button == SDL_BUTTON_RIGHT) {
            removeNote();
            return;
        }
        push();
        if (sel < 0) {
            int t = clamp(toMs(mx), 0, sound.duration() - 1);
            notes.push_back({t, lane, 0});
            sel = int(notes.size()) - 1;
            drag = 1;
            grab = 0;
        } else {
            auto n = notes[sel];
            drag = mx > toX(n.t) + width(n) - 9 ? 2 : 1;
            grab = toMs(mx) - n.t;
        }
        return;
    }
    if (over(1283, 421, 296, 62)) {
        shift(mx < 1431 ? -1 : 1);
        return;
    }
    if (over(1283, 565, 296, 62)) {
        shift(mx < 1431 ? -10 : 10, true);
        return;
    }
    if (over(1288, 645, 269, 44)) {
        toggleTechnique();
        return;
    }
    if (over(1288, 699, 269, 44)) {
        removeNote();
        return;
    }
    if (my >= 781 && my < 850) {
        if (mx < 398)
            switchStem();
        else if (mx < 690) {
            if (solo)
                regenerate();
            else if (stemPath().empty())
                attachStem();
            else if (!notes.empty()) {
                sound.run(false);
                int t = sound.now(), gap = INT_MAX;
                for (int i = 0; i < notes.size(); i++) {
                    int d = notes[i].t - t;
                    if (d <= 0)
                        d += sound.duration();
                    if (d < gap) {
                        gap = d;
                        sel = i;
                    }
                }
                if (sel >= 0)
                    locate(notes[sel].t);
            }
        } else if (mx < 1123)
            repeatPart();
        else
            preview();
    }
}
void motion() {
    if (scrub) {
        locate((mx - X) * sound.duration() / W);
        return;
    }
    if (!drag || sel < 0)
        return;
    auto &n = notes[sel];
    if (drag == 2)
        n.d = clamp(toMs(mx) - n.t, 0, sound.duration() - n.t);
    else {
        n.t = clamp(toMs(mx) - grab, 0, max(0, sound.duration() - max(1, n.d)));
        n.l = clamp((my - Y) / H, 0, 4);
    }
}
void key(SDL_KeyboardEvent e) {
    auto k = e.keysym.sym;
    bool ctrl = e.keysym.mod & KMOD_CTRL;
    int step = e.keysym.mod & KMOD_SHIFT ? 10 : 1;
    if (ctrl && k == SDLK_o) {
        importSong();
        return;
    }
    if (songs.empty())
        return;
    if (k == SDLK_SPACE && !e.repeat)
        toggle();
    if (k == SDLK_h && !ctrl && !e.repeat)
        toggleTechnique();
    if (k == SDLK_DELETE)
        removeNote();
    if (ctrl && k == SDLK_s)
        save();
    if (ctrl && k == SDLK_z)
        history(false);
    if (ctrl && k == SDLK_y)
        history(true);
    if (k == SDLK_ESCAPE) {
        sel = -1;
        drag = 0;
    }
    if (k == SDLK_LEFT || k == SDLK_RIGHT) {
        int d = k == SDLK_LEFT ? -1 : 1;
        if (sel >= 0)
            shift(d * step, ctrl);
        else
            locate(sound.now() + d * 100 * step);
    }
    if (k == SDLK_HOME)
        locate(0);
    if (k == SDLK_t && !ctrl)
        preview();
    if (k == SDLK_l)
        repeatPart();
    if (k == SDLK_g && !ctrl)
        switchStem();
    if (k == SDLK_PAGEUP || k == SDLK_PAGEDOWN)
        locate(sound.now() + (k == SDLK_PAGEUP ? -1 : 1) * viewMs * 3 / 4);
}
void draw() {
    color(black);
    SDL_RenderClear(ren);
    if (trying) {
        highway(sound.now(), song());
        small("TESTE    /    Esc para voltar", 800, 55, 20, white, true);
        return;
    }
    blit(menuArt);
    box(0, 0, 1600, 900, alpha(black, 240));
    SDL_Rect logo{0, 0, 345, 150};
    blit(setArt, 0, 0, 230, 99, &logo);
    txt("EDITOR DE NOTAS", 260, 53, 60);
    static const bool hasAI = analysis::available();
    chip(1005, 24, 228, 64, hasAI ? "+ IMPORTAR IA" : "+ IMPORTAR", false, 29);
    if (songs.empty()) {
        txt("IMPORTE UMA FAIXA PARA COMEÇAR", 800, 450, 55, yellow, true);
        return;
    }
    tape(1274, 18, 305, 80);
    txt(notes == original ? "SALVAR" : "SALVAR  *", 1427, 56, 49, black, true);
    chip(17, 103, 61, 59, "<");
    tape(86, 103, 692, 59);
    txt(upper(song().artist + "  /  " + song().title), 110, 132, 34, black, false, 642);
    chip(782, 103, 61, 59, ">");
    chip(860, 103, 260, 59, diffName[diff] + "  >");
    box(860, 157, 260, 5, levelColor[diff]);
    chip(1134, 103, 205, 59, "DESFAZER");
    chip(1353, 103, 224, 59, "REFAZER");
    int t = sound.now();
    if (sound.active() && (t >= origin + viewMs * 9 / 10 || t < origin) &&
        (!loopOn || t < origin || t > origin + viewMs))
        centerAt(t);
    chip(17, 180, 118, 61, "|<<");
    chip(148, 180, 134, 61, "", sound.active());
    poly({{206, 192}, {206, 229}, {236, 210}}, sound.active() ? black : cyan);
    chip(297, 180, 102, 61, "II", false, 35);
    chip(416, 180, 180, 61, "LOOP", loopOn);
    txt(fmt(t, true), 763, 209, 47, white, true);
    small("/   " + fmt(sound.duration()), 914, 211, 20, dim);
    chip(1043, 180, 257, 61, "VELOCIDADE    " + to_string(speed) + "%");
    chip(1315, 180, 119, 61, "-");
    chip(1447, 180, 130, 61, "+");
    box(15, 255, 1241, 504, C{13, 15, 17, 255});
    outline(15, 255, 1241, 504, alpha(dim, 125));
    small("FAIXA", 84, 272, 15, dim, true);
    box(X, 268, W, 6, shade(dim, .36f));
    box(X + W * origin / sound.duration(), 265, max(4, W * min(viewMs, sound.duration()) / sound.duration()),
        12, cyan);
    box(X + W * t / sound.duration() - 2, 259, 4, 23, white);
    txt(solo ? "GUITARRA" : "MIXAGEM", 86, 363, 24, white, true);
    for (int l = 0; l < 5; l++) {
        int y = Y + l * H;
        box(16, y, 1239, 1, shade(dim, .44f));
        oval(86, y + 34, 30, 27, paint[l]);
        oval(86, y + 34, 26, 23, black);
        txt(keyName[l], 86, y + 34, 25, white, true);
    }
    SDL_Rect clip{X, 290, W, Y + H * 5 - 290};
    SDL_RenderSetClipRect(ren, &clip);
    int division = viewMs < 1400    ? 125
                   : viewMs < 3100  ? 250
                   : viewMs < 6500  ? 500
                   : viewMs < 13000 ? 1000
                                    : 2000;
    for (int a = (origin / division) * division; a < origin + viewMs; a += division) {
        int x = toX(a);
        box(x, 320, 1, 440, alpha(cyan, 100));
        small(fmt(a, true), x, 304, 16, white, true);
        for (int k = 1; k < 10; k++)
            box(toX(a + division * k / 10), 326, 1, 8, dim);
    }
    for (int x = X; x < X + W; x++) {
        int a = toMs(x), b = toMs(x + 1);
        float amp = 0;
        for (int k = a; k < max(a + 1, b) && k < peaks.size(); k++)
            amp = max(amp, peaks[k]);
        float h = 1 + amp * 40;
        box(x, 373 - h, 1, 2 * h, cyan);
    }
    for (int i = 0; i < notes.size(); i++) {
        auto n = notes[i];
        int x = toX(n.t), y = Y + n.l * H + 24, w = width(n);
        if (x > X + W || x + w < X)
            continue;
        box(x, y, w, 21, paint[n.l]);
        box(x + 3, y + 2, w - 6, 2, alpha(white, 110));
        if (n.technique != rhythm::Technique::Pick) {
            oval(x + 12, y + 10, 8, 8, white);
            txt(n.technique == rhythm::Technique::Hammer ? "H" : "P", x + 12, y + 10, 15, black, true);
        }
        if (i == sel) {
            outline(x - 4, y - 4, w + 8, 29, white);
            outline(x - 5, y - 5, w + 10, 31, white);
            box(x - 6, y + 4, 8, 13, white);
            box(x + w - (n.d ? 6 : 2), y + 4, n.d ? 8 : 4, 13, white);
        }
    }
    int cursor = toX(t);
    box(cursor - 1, 323, 3, 438, white);
    poly({{float(cursor - 10), 320}, {float(cursor + 10), 320}, {float(cursor), 335}}, white);
    SDL_RenderSetClipRect(ren, nullptr);
    box(1270, 255, 309, 504, black);
    outline(1270, 255, 309, 504, dim);
    txt("NOTA SELECIONADA", 1423, 296, 29, yellow, true);
    box(1287, 327, 274, 4, cyan);
    if (sel >= 0) {
        auto n = notes[sel];
        txt("INÍCIO", 1289, 380, 23);
        small(fmt(n.t, true), 1405, 380, 25, white);
        chip(1288, 422, 130, 60, "- 1 ms");
        chip(1431, 422, 126, 60, "+ 1 ms");
        txt("DURAÇÃO", 1289, 530, 23);
        small(to_string(n.d) + " ms", 1425, 530, 23);
        chip(1288, 568, 130, 60, "- 10 ms");
        chip(1431, 568, 126, 60, "+ 10 ms");
        chip(1288, 645, 269, 44, editor::buttonLabel(n.technique), n.technique != rhythm::Technique::Pick,
             24);
        chip(1288, 699, 269, 44, "EXCLUIR NOTA", false, 24);
    } else {
        small("Clique para criar.", 1422, 404, 21, white, true);
        small("Arraste para mover.", 1422, 456, 21, white, true);
        small("Puxe a borda direita", 1422, 510, 21, white, true);
        small("para prolongar.", 1422, 543, 21, white, true);
        small("Botão direito exclui.", 1422, 600, 21, white, true);
        small("H   /   Marcar ligado", 1422, 643, 20, cyan, true);
        txt(to_string(notes.size()) + " NOTAS", 1423, 696, 27, cyan, true);
    }
    chip(17, 781, 366, 65, solo ? "OUVIR MIXAGEM" : "OUVIR GUITARRA", solo, 31);
    chip(398, 781, 273, 65,
         solo                 ? "GERAR NOTAS"
         : stemPath().empty() ? "+ GUITARRA"
                              : "PRÓXIMA NOTA",
         false, 26);
    chip(690, 781, 416, 65, "REPETIR TRECHO", loopOn, 31);
    chip(1123, 781, 454, 65, "TESTAR TRECHO", false, 31);
    small("Espaço   tocar / pausar       •       Roda   zoom       •       PgUp / PgDn   navegar       • "
          "      Setas   1 ms       •       Ctrl + S   salvar",
          800, 874, 18, dim, true);
}
void test() {
    ofstream report("teste-editor.txt");
    for (int i = 0; i < songs.size(); ++i) {
        auto name = songs[i].dir.filename();
        if (name != L"Asfalto" && name != L"Pitty")
            continue;
        for (int d = 0; d < levels; ++d) {
            load(i, d);
            check(!notes.empty(), "Mapa vazio");
            if (d == 4) {
                draw();
                shot("editor-" + utf(name.wstring()));
            }
            preview();
            check(trying && game.level == d && game.practice, "Prévia do nível");
            stopPreview();
            report << utf(name.wstring()) << " " << diffName[d] << " " << notes.size() << " OK\n";
        }
    }
    load(0, 1);
    expiry = 0;
    sel = 0;
    draw();
    shot("editor");
    auto n = notes[0];
    shift(1);
    check(notes[0].t == n.t + 1, "Ajuste");
    history(false);
    check(notes[0] == n, "Desfazer");
    history(true);
    check(notes[0].t == n.t + 1, "Refazer");
    history(false);
    switchStem();
    check(solo, "Guitarra");
    switchStem();
    int x = toX(n.t) + 4;
    mx = x;
    my = Y + n.l * H + 25;
    click(SDL_BUTTON_LEFT);
    mx += 10;
    motion();
    drag = 0;
    check(notes[0].t > n.t, "Arraste");
    history(false);
    check(notes[0] == n, "Histórico");
    repeatPart();
    sound.seek(loopB - 5);
    sound.run(true);
    SDL_Delay(90);
    check(sound.now() < loopB, "Repetição");
    sound.run(false);
    repeatPart();
    sound.seek(n.t);
    changeSpeed();
    check(speed == 75, "Velocidade");
    preview();
    check(trying, "Teste");
    stopPreview();
    auto originalSong = song();
    auto folder = importFile(originalSong.audio);
    songs = library();
    int i = 0;
    while (songs.at(i).dir != folder)
        i++;
    current = -1;
    for (int d = 0; d < levels; d++) {
        load(i, d);
        check(!notes.empty(), "Mapa ausente");
        for (auto n : notes)
            check(n.l < rules[d].lanes, "Cor inválida");
    }
    load(i, 1);
    check(notes.size() > 10, "Sugestão de notas");
    report << "Importou " << notes.size() << " notas\n";
    sel = 0;
    shift(1);
    save();
    check(song().load(diff) == notes, "Reabertura");
    // Only the temporary imported chart in this test's disposable library is modified.
    using rhythm::Technique;
    notes = {{1000, 1, 0}, {1200, 2, 0}, {1400, 3, 0}, {1600, 2, 0}, {1800, 1, 0}};
    for (int index = 1; index < 5; ++index) {
        sel = index;
        SDL_KeyboardEvent keyboard{};
        keyboard.keysym.sym = SDLK_h;
        key(keyboard);
        check(notes[index].technique == (index < 3 ? Technique::Hammer : Technique::Pull),
              "Sentido do ligado");
    }
    history(false);
    check(notes.back().technique == Technique::Pick, "Desfazer ligado");
    history(true);
    sel = 3;
    locate(1000);
    draw();
    shot("editor-ligados");
    save();
    check(song().load(diff) == notes, "Persistência de ligados");
    auto raw = readJson(song().dir / diffFile[diff]);
    check(raw[0].size() == 3 && raw[1][3] == 1 && raw[4][3] == 2, "Compatibilidade de triplas");
    preview();
    sound.run(false);
    sound.seek(950);
    draw();
    shot("teste-ligados");
    stopPreview();
    origin = 1200;
    preview();
    check(game.notes == notes && sound.now() < 0, "Início da frase no pré-teste");
    stopPreview();
    origin = 0;
    sel = 1;
    shift(20, true);
    bool blocked = false;
    try {
        save();
    } catch (const exception &) {
        blocked = true;
    }
    check(blocked && song().load(diff) == original, "Proteger ligado inválido");
    check(editor::suggested({{1000, 0, 0}, {1200, 2, 0, Technique::Hammer}, {1400, 1, 0}}, 2) ==
              Technique::Pick,
          "Não sugerir a soltura de uma cor que não está sob o dedo");
    check(editor::suggested({{1350, 1, 0}, {1000, 0, 0}}, 0) == Technique::Hammer,
          "Posição após arrastar a nota");
    report << "Ligados OK\n";
    report << "OK\n";
}
void run() {
    show::loadStage();
    songs = library();
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int j = 1; j < argc - 1; j++) {
        if (wstring(argv[j]) == L"--nivel")
            diff = clamp(_wtoi(argv[j + 1]), 0, levels - 1);
        if (wstring(argv[j]) == L"--musica")
            for (int i = 0; i < songs.size(); i++)
                if (songs[i].dir.filename() == argv[j + 1])
                    current = i;
    }
    LocalFree(argv);
    if (!songs.empty())
        load(current, diff);
    if (testing) {
        test();
        return;
    }
    while (!quit) {
        SDL_Event e;
        try {
            while (SDL_PollEvent(&e)) {
                commonEvent(e);
                if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.sym == SDLK_F8) {
                    show::animated = !show::animated;
                    toast(show::animated ? "Palco animado" : "Palco estático");
                }
                if (e.type == SDL_QUIT) {
                    if (canLeave())
                        quit = true;
                    continue;
                }
                if (trying) {
                    previewInput.push(e,
                                      pad ? SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)) : -1);
                    if (action(e) == Back || action(e) == Pause ||
                        (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) ||
                        e.type == SDL_CONTROLLERDEVICEREMOVED)
                        stopPreview();
                    continue;
                }
                if (e.type == SDL_MOUSEBUTTONDOWN)
                    click(e.button.button);
                if (e.type == SDL_MOUSEBUTTONUP) {
                    drag = 0;
                    scrub = false;
                }
                if (e.type == SDL_MOUSEMOTION)
                    motion();
                if (e.type == SDL_MOUSEWHEEL)
                    zoom(e.wheel.y);
                if (e.type == SDL_KEYDOWN)
                    key(e.key);
                if (e.type == SDL_DROPFILE) {
                    auto p = fs::path(wide(e.drop.file));
                    SDL_free(e.drop.file);
                    importSong(p);
                }
            }
            if (trying) {
                previewInput.advance(game, sound.now(), SDL_GetTicks(), input::keyboard(),
                                     input::controller(pad), speed);
                if (sound.now() >= stopAt || !sound.active())
                    stopPreview();
            }
        } catch (exception &e) {
            toast(e.what(), 4200);
        }
        draw();
        present();
        SDL_Delay(5);
    }
}
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    return program("RiffStorm  /  Editor de Notas", run);
}
