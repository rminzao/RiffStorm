#pragma once
#include "base.h"
void color(C c) { SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a); }
void box(float x, float y, float w, float h, C c) {
    if (w <= 0 || h <= 0)
        return;
    SDL_FRect r{x, y, w, h};
    color(c);
    SDL_RenderFillRectF(ren, &r);
}
void outline(float x, float y, float w, float h, C c) {
    SDL_FRect r{x, y, w, h};
    color(c);
    SDL_RenderDrawRectF(ren, &r);
}
bool over(int x, int y, int w, int h) { return mx >= x && mx < x + w && my >= y && my < y + h; }
void poly(const vector<SDL_FPoint> &p, C c) {
    SDL_Vertex v[128];
    int idx[384], n = (int)p.size();
    if (n < 3 || n > 128)
        return;
    for (int i = 0; i < n; i++) {
        v[i] = {p[i], c, {0, 0}};
        if (i > 1) {
            idx[3 * i - 6] = 0;
            idx[3 * i - 5] = i - 1;
            idx[3 * i - 4] = i;
        }
    }
    SDL_RenderGeometry(ren, nullptr, v, n, idx, 3 * (n - 2));
}
void stroke(float x, float y, float u, float v, float w, C c) {
    float len = hypot(u - x, v - y);
    if (len < .01f)
        return;
    float a = (v - y) * w / (2 * len), b = (x - u) * w / (2 * len);
    poly({{x + a, y + b}, {u + a, v + b}, {u - a, v - b}, {x - a, y - b}}, c);
}
void oval(float x, float y, float w, float h, C c) {
    vector<SDL_FPoint> pts;
    for (int i = 0; i < 48; i++)
        pts.push_back({x + w * cosf(i * .1308997f), y + h * sinf(i * .1308997f)});
    poly(pts, c);
}
void tape(float x, float y, float w, float h, C c = yellow) {
    poly({{x + 12, y + 3}, {x + w, y}, {x + w - 13, y + h - 2}, {x, y + h}}, c);
    unsigned q = 31337;
    for (int i = 0; i < 36; i++) {
        q = q * 1664525 + 1013904223;
        float a = (q % 1000) * .001f, b = (q >> 16) % 20;
        box(x + 11 * (1 - a) - b * .6f, y + 3 + (h - 6) * a, b + 3, 2, c);
        box(x + w - 14 * a - b * .32f - 4, y + 2 + (h - 5) * a, b, 2, c);
    }
    for (int i = 0; i < w / 4; i++) {
        q = q * 1664525 + 1013904223;
        box(x + 12 + q % int(max(1.f, w - 26)), y + 4 + ((q >> 16) % int(max(1.f, h - 8))), q % 6 + 1, 1,
            alpha(black, q % 118));
    }
}
SDL_Texture *texture(int w, int h, void *pixels, int pitch) {
    auto t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    check(t, SDL_GetError());
    SDL_UpdateTexture(t, nullptr, pixels, pitch);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}
SDL_Texture *art(const wchar_t *path, int alphaFloor = 0) {
    Gdiplus::Bitmap bmp(path);
    int w = bmp.GetWidth(), h = bmp.GetHeight();
    Gdiplus::BitmapData d;
    Gdiplus::Rect r(0, 0, w, h);
    check(w && bmp.LockBits(&r, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &d) == Gdiplus::Ok,
          "Arte ausente ou danificada");
    if (alphaFloor) {
        // Alpha test on transparent sprite atlases. Preserve a narrow soft edge.
        vector<Uint32> pixels(w * h);
        for (int y = 0; y < h; y++) {
            auto row =
                reinterpret_cast<const Uint32 *>(static_cast<const Uint8 *>(d.Scan0) + y * d.Stride);
            for (int x = 0; x < w; x++) {
                int a = int(row[x] >> 24);
                Uint32 opacity = clamp((a - alphaFloor) * 255 / (245 - alphaFloor), 0, 255);
                pixels[y * w + x] = (row[x] & 0xFFFFFFu) | (opacity << 24);
            }
        }
        bmp.UnlockBits(&d);
        return texture(w, h, pixels.data(), w * 4);
    }
    auto t = texture(w, h, d.Scan0, d.Stride);
    bmp.UnlockBits(&d);
    return t;
}
void blit(SDL_Texture *t, float x = 0, float y = 0, float w = 1600, float h = 900,
          SDL_Rect *src = nullptr) {
    SDL_FRect r{x, y, w, h};
    SDL_RenderCopyF(ren, t, src, &r);
}
void glow(float x, float y, float a, float b, C c) {
    SDL_SetTextureColorMod(halo, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(halo, c.a);
    blit(halo, x - a, y - b, 2 * a, 2 * b);
}
struct Label {
    SDL_Texture *t;
    float w, h;
    Uint64 last;
};
map<tuple<string, int, bool>, Label> cache;
Label makeLabel(string s, int sz, bool heavy) {
    wstring ws = wide(s);
    int pixels = sz * 2;
    HDC dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-pixels, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE size;
    GetTextExtentPoint32W(dc, ws.data(), int(ws.size()), &size);
    int w = clamp(int(size.cx) + pixels / 2, 2, 8192), h = size.cy + 4;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    DWORD *px;
    auto bmp = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&px, nullptr, 0);
    auto ob = SelectObject(dc, bmp);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkColor(dc, 0);
    TextOutW(dc, pixels / 9, 2, ws.data(), int(ws.size()));
    GdiFlush();
    for (int i = 0; i < w * h; i++)
        px[i] = 0xffffff | ((px[i] & 255) << 24);
    auto tex = texture(w, h, px, w * 4);
    SelectObject(dc, ob);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    DeleteObject(font);
    return {tex, w * .5f, h * .5f, ticks()};
}
void txt(string s, float x, float y, int sz, C c = white, bool center = false, float maxW = 1600,
         bool heavy = true) {
    if (s.empty())
        return;
    auto key = make_tuple(s, sz, heavy);
    auto &a = cache[key];
    if (!a.t)
        a = makeLabel(s, sz, heavy);
    a.last = ticks();
    float w = min(a.w, maxW);
    SDL_SetTextureColorMod(a.t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(a.t, c.a);
    blit(a.t, x - (center ? w * .5f : 0), y - a.h / 2, w, a.h);
}
void small(string s, int x, int y, int size = 18, C c = white, bool center = false, int maxw = 1600) {
    txt(s, x, y, size, c, center, maxw, false);
}
void chip(int x, int y, int w, int h, string s, bool selected = false, int size = 25) {
    C b = selected ? yellow : (over(x, y, w, h) ? cyan : dim);
    box(x, y, w, h, selected ? yellow : C{21, 22, 24, 244});
    outline(x, y, w, h, b);
    txt(s, x + w / 2, y + h / 2, size, selected ? black : white, true, w - 12);
}
void padScan() {
    if (pad && !SDL_GameControllerGetAttached(pad)) {
        SDL_GameControllerClose(pad);
        pad = nullptr;
    }
    if (!pad)
        for (int i = 0; i < SDL_NumJoysticks(); i++)
            if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i)))
                break;
}
bool button(SDL_GameControllerButton b) { return pad && SDL_GameControllerGetButton(pad, b); }
bool down(int l) {
    static SDL_Scancode keys[] = {SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F,
                                  SDL_SCANCODE_G};
    if (SDL_GetKeyboardState(nullptr)[keys[l]])
        return true;
    if (!pad)
        return false;
    if (l == 0 || l == 3)
        return SDL_GameControllerGetAxis(pad, l ? SDL_CONTROLLER_AXIS_TRIGGERRIGHT
                                                : SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 7400;
    return button(l == 1   ? SDL_CONTROLLER_BUTTON_LEFTSHOULDER
                  : l == 2 ? SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
                           : SDL_CONTROLLER_BUTTON_A);
}
enum Action { None, Up, Down, Left, Right, OK, Back, Pause, Square, Triangle, LB, RB, Restart };
Action action(SDL_Event e) {
    if (e.type == SDL_KEYDOWN && !e.key.repeat)
        switch (e.key.keysym.sym) {
        case SDLK_UP:
            return Up;
        case SDLK_DOWN:
            return Down;
        case SDLK_LEFT:
            return Left;
        case SDLK_RIGHT:
            return Right;
        case SDLK_RETURN:
            return OK;
        case SDLK_ESCAPE:
            return Back;
        case SDLK_SPACE:
            return Pause;
        case SDLK_e:
            return Square;
        case SDLK_p:
            return Triangle;
        case SDLK_r:
            return Restart;
        }
    if (e.type == SDL_CONTROLLERBUTTONDOWN && pad &&
        e.cbutton.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)))
        switch (e.cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            return Up;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            return Down;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            return Left;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            return Right;
        case SDL_CONTROLLER_BUTTON_A:
            return OK;
        case SDL_CONTROLLER_BUTTON_B:
            return Back;
        case SDL_CONTROLLER_BUTTON_X:
            return Square;
        case SDL_CONTROLLER_BUTTON_Y:
            return Triangle;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            return LB;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            return RB;
        case SDL_CONTROLLER_BUTTON_START:
            return Pause;
        }
    return None;
}
void fullscreen() {
    SDL_SetWindowFullscreen(
        win, (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
}
void commonEvent(SDL_Event e) {
    if (e.type == SDL_MOUSEMOTION) {
        mx = e.motion.x;
        my = e.motion.y;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
        mx = e.button.x;
        my = e.button.y;
    }
    if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED)
        padScan();
    if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F11 && !e.key.repeat)
        fullscreen();
}
void present() {
    if (ticks() < expiry) {
        box(235, 809, 1130, 56, alpha(black, 245));
        small(message, 800, 837, 22, cyan, true, 1100);
    }
    if (cache.size() > 175)
        for (auto i = cache.begin(); i != cache.end();) {
            if (i->second.last + 450 < ticks()) {
                SDL_DestroyTexture(i->second.t);
                i = cache.erase(i);
            } else
                ++i;
        }
    SDL_RenderPresent(ren);
}
void shot(string name) {
    auto s = SDL_CreateRGBSurfaceWithFormat(0, 1600, 900, 32, SDL_PIXELFORMAT_ARGB8888);
    check(SDL_RenderReadPixels(ren, nullptr, s->format->format, s->pixels, s->pitch) == 0, "Captura");
    SDL_SaveBMP(s, (name + ".bmp").c_str());
    SDL_FreeSurface(s);
}
ULONG_PTR token;
void init(const char *title) {
    wchar_t exe[4096];
    GetModuleFileNameW(nullptr, exe, 4096);
    fs::current_path(fs::path(exe).parent_path());
    testing = wcsstr(GetCommandLineW(), L"--teste") != nullptr;
    Gdiplus::GdiplusStartupInput g;
    Gdiplus::GdiplusStartup(&token, &g, nullptr);
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1");
    bool smoke = wcsstr(GetCommandLineW(), L"--diagnostico") != nullptr;
    if (testing && !smoke)
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    check(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) == 0, SDL_GetError());
    SDL_Rect rect{};
    SDL_GetDisplayUsableBounds(0, &rect);
    int w = testing ? 1600 : min(1600, min(rect.w - 72, (rect.h - 85) * 16 / 9));
    w = max(800, w);
    win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, w * 9 / 16,
                           SDL_WINDOW_RESIZABLE | (testing ? SDL_WINDOW_HIDDEN : 0));
    check(win, "Falha ao abrir janela");
    ren = SDL_CreateRenderer(win, -1,
                             testing && !smoke ? SDL_RENDERER_SOFTWARE
                                               : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren)
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    check(ren, "Falha no renderizador");
    SDL_RenderSetLogicalSize(ren, 1600, 900);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    menuArt = art(L"Arte/menu.png");
    setArt = art(L"Arte/setlist.png");
    stage = art(L"Arte/palco.png");
    Uint32 pix[128 * 128];
    for (int i = 0; i < 128 * 128; i++)
        pix[i] = 0xffffff |
                 (Uint32(255 * pow(max(0., 1. - hypot(i % 128 - 63.5, i / 128 - 63.5) / 64.), 2)) << 24);
    halo = texture(128, 128, pix, 512);
    SDL_SetTextureBlendMode(halo, SDL_BLENDMODE_ADD);
    sound.init();
    padScan();
    if (smoke && testing) {
        SDL_RendererInfo info{};
        SDL_GetRendererInfo(ren, &info);
        ofstream("diagnostico.txt") << info.name << "\n"
                                    << SDL_GetCurrentAudioDriver() << "\n"
                                    << (pad ? "Controle detectado" : "Sem controle") << "\n";
        sound.gain(0);
    }
}
int program(const char *title, void (*body)()) {
    int rc = 0;
    try {
        init(title);
        body();
    } catch (exception &e) {
        rc = 1;
        if (testing)
            ofstream("erro-teste.txt") << e.what();
        else
            MessageBoxW(nullptr, wide(e.what()).c_str(), L"RiffStorm", MB_ICONERROR);
    }
    if (sound.id)
        SDL_CloseAudioDevice(sound.id);
    if (pad)
        SDL_GameControllerClose(pad);
    if (ren)
        SDL_DestroyRenderer(ren);
    if (win)
        SDL_DestroyWindow(win);
    SDL_Quit();
    if (token)
        Gdiplus::GdiplusShutdown(token);
    return rc;
}
