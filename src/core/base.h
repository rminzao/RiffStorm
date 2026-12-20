#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <shellapi.h>
#include <SDL.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <array>
#include <string>
#include <map>
#include <cmath>
#include <algorithm>
#include <json.hpp>
#include "guitar.h"
namespace fs = std::filesystem;
using namespace std;
using J = nlohmann::json;
using C = SDL_Color;
constexpr C white{255, 241, 208, 255}, black{12, 11, 12, 255}, yellow{255, 205, 0, 255},
    cyan{0, 232, 248, 255}, dim{180, 173, 168, 255}, red{255, 66, 68, 255};
constexpr C paint[5] = {
    {36, 248, 96, 255}, {255, 44, 66, 255}, {255, 207, 8, 255}, {25, 168, 255, 255}, {255, 122, 14, 255}};
const string keyName[] = {"L2", "L1", "R1", "R2", "X"};
constexpr int levels = 5;
const string diffName[levels] = {"FÁCIL", "NORMAL", "DIFÍCIL", "EXPERT", "INSANO"};
// Keep existing filenames for earlier installations and custom charts.
const string diffFile[levels] = {"facil.json", "medio.json", "dificil.json", "especialista.json",
                                 "insano.json"};
constexpr C levelColor[levels] = {paint[0], paint[3], yellow, red, {210, 123, 255, 255}};
struct Difficulty {
    int lanes, window, perfect, scroll, penalty;
};
constexpr Difficulty rules[levels] = {{3, 155, 75, 85, 3},
                                      {4, 130, 55, 100, 4},
                                      {5, 105, 45, 115, 5},
                                      {5, 85, 35, 135, 6},
                                      {5, 65, 26, 160, 7}};
string scrollLabel(int percent) {
    return to_string(percent / 100) + "," + (percent % 100 < 10 ? "0" : "") + to_string(percent % 100) + "x";
}
C alpha(C c, int a) {
    c.a = Uint8(clamp(a, 0, 255));
    return c;
}
C shade(C c, float f) {
    return {Uint8(c.r * f), Uint8(c.g * f), Uint8(c.b * f), c.a};
}
wstring wide(string s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), -1, 0, 0);
    wstring a(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), -1, a.data(), n);
    if (n)
        a.pop_back();
    return a;
}
string utf(wstring s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), -1, 0, 0, 0, 0);
    string a(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), -1, a.data(), n, 0, 0);
    if (n)
        a.pop_back();
    return a;
}
string upper(string s) {
    auto w = wide(s);
    CharUpperBuffW(w.data(), w.size());
    return utf(w);
}
string fmt(int t, bool fine = false) {
    char b[48];
    t = max(0, t);
    sprintf(b, fine ? "%02d:%02d.%03d" : "%02d:%02d", t / 60000, t / 1000 % 60, t % 1000);
    return b;
}
void check(bool b, string s) {
    if (!b)
        throw runtime_error(s);
}
J readJson(fs::path f) {
    ifstream in(f);
    J j;
    in >> j;
    return j;
}
void saveJson(fs::path f, const J &j) {
    auto tmp = f;
    tmp += L".tmp";
    ofstream out(tmp);
    out << j.dump(1);
    out.close();
    check(bool(out) &&
              MoveFileExW(tmp.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH),
          "Não foi possível salvar. Extraia a pasta em um local gravável.");
}
struct Note {
    int t, l, d;
    auto operator<=>(const Note &) const = default;
};
using Chart = vector<Note>;
// Pick shapes with two hands and at most three simultaneous buttons.
void chord(Chart &v, int t, int lane, int size) {
    constexpr int second[5] = {2, 3, 4, 1, 1}, third[5] = {4, 4, 0, 0, 2};
    v.push_back({t, lane, 0});
    if (size >= 2)
        v.push_back({t, second[lane], 0});
    if (size == 3)
        v.push_back({t, third[lane], 0});
}
Chart extendedExpert(const Chart &expert) {
    Chart out = expert;
    int serial = 0;
    for (size_t i = 0; i < expert.size(); i++) {
        auto n = expert[i];
        if (n.d || (i && expert[i - 1].t == n.t) || (i + 1 < expert.size() && expert[i + 1].t == n.t))
            continue;
        if (++serial % 3 != 0)
            continue;
        Chart group;
        chord(group, n.t, n.l, serial % 12 == 0 ? 3 : 2);
        for (auto extra : group)
            if (extra.l != n.l) {
                bool free = true;
                for (auto prev : expert) {
                    if (prev.t > n.t)
                        break;
                    if (prev.l == extra.l && prev.t + prev.d + 90 > n.t) {
                        free = false;
                        break;
                    }
                }
                if (free)
                    out.push_back(extra);
            }
    }
    sort(out.begin(), out.end());
    return out;
}
struct Song {
    fs::path dir, audio;
    string title, artist;
    int bpm = 120;
    Chart load(int diff) const {
        if (diff == 4 && !fs::exists(dir / diffFile[4]))
            return extendedExpert(load(3));
        Chart v;
        auto j = readJson(dir / diffFile[diff]);
        check(j.is_array() && j.size() < 50000, "Mapa inválido");
        for (const auto &a : j) {
            Note n{a.at(0), a.at(1), a.at(2)};
            if (n.l >= 0 && n.l < 5 && n.t >= 0 && n.t < 900000 && n.d >= 0 && n.d <= 900000)
                v.push_back(n);
        }
        sort(v.begin(), v.end());
        return v;
    }
    void save(int diff, Chart v) const {
        sort(v.begin(), v.end());
        J j = J::array();
        for (auto n : v)
            j.push_back({n.t, n.l, n.d});
        saveJson(dir / diffFile[diff], j);
    }
};
vector<Song> library() {
    vector<Song> v;
    fs::create_directories("Musicas");
    for (auto &p : fs::directory_iterator("Musicas"))
        try {
            if (!p.is_directory())
                continue;
            auto j = readJson(p.path() / "faixa.json");
            auto name = fs::path(wide(j.at("audio").get<string>()));
            if (name != name.filename() || !fs::is_regular_file(p.path() / name))
                continue;
            v.push_back({p.path(), p.path() / name, j.at("titulo"), j.at("artista"),
                         clamp(j.value("bpm", 120), 40, 300)});
        } catch (...) {
        }
    sort(v.begin(), v.end(), [](auto &a, auto &b) { return a.title < b.title; });
    return v;
}
vector<float> decode(const wchar_t *path);
struct Sound {
    GuitarBus guitar;
    void hit(int combo) {
        Lock l(id);
        guitar.duck = 0;
        if (combo > 0 && combo % 40 == 0)
            guitar.cheer = 39690;
    }
    void cheer() {
        Lock l(id);
        guitar.cheer = 39690;
    }
    void whammy(float amount) {
        Lock l(id);
        guitar.bend = exp2f(clamp(amount, -1.f, 1.f) * 2.f / 12.f) - 1.f;
    }
    SDL_AudioDeviceID id = 0;
    vector<float> data;
    double pos = 0, speed = 1;
    bool playing = false;
    float volume = .76f;
    int loopA = 0, loopB = 0, effect = 0, crowdFrames = 0;
    void boo() {
        Lock l(id);
        crowdFrames = 44100;
    }
    struct Lock {
        SDL_AudioDeviceID id;
        Lock(SDL_AudioDeviceID i) : id(i) { SDL_LockAudioDevice(i); }
        ~Lock() { SDL_UnlockAudioDevice(id); }
    };
    void init() {
        SDL_AudioSpec w{};
        w.freq = 44100;
        w.format = AUDIO_F32SYS;
        w.channels = 2;
        w.samples = 256;
        w.userdata = this;
        w.callback = [](void *p, Uint8 *buf, int len) { ((Sound *)p)->render((float *)buf, len / 8); };
        id = SDL_OpenAudioDevice(nullptr, 0, &w, nullptr, 0);
        check(id, string("Confira a saída de áudio do Windows. ") + SDL_GetError());
        SDL_PauseAudioDevice(id, 0);
    }
    void render(float *dst, int frames) {
        for (int i = 0; i < frames; i++) {
            if (loopB > loopA && pos >= loopB)
                pos = loopA;
            if (pos >= data.size() / 2)
                playing = false;
            int k = (int)pos;
            if (playing)
                guitar.tick();
            float fx = playing ? guitar.audience() : 0.f;
            if (effect > 0) {
                float time = 1 - effect / 6500.f;
                float a = time * (126.f - 52.f * time);
                fx += .077f * (sin(a) + .42f * sin(2.09f * a) + .34f * sin(5.11f * a)) * (1 - time);
            }
            if (effect > 0)
                --effect;
            if (crowdFrames > 0) {
                // Short, detuned descending crowd vowel. No additional audio files.
                float t = (44100 - crowdFrames) / 44100.f;
                float y = 0;
                for (int j = 0; j < 12; j++) {
                    float phase = 6.283185f * ((154 + 4.7f * j) * t - 18 * t * t) + j * 2.39f;
                    y += sinf(phase) + .48f * sinf(2 * phase) + .28f * sinf(3 * phase);
                }
                fx += .022f * y * min(1.f, t * 9) * (1 - t * t);
                --crowdFrames;
            }
            for (int c = 0; c < 2; c++) {
                float v = 0;
                if (playing && pos >= 0) {
                    v = data[2 * k + c];
                    if (2 * k + 3 < data.size())
                        v += float(pos - k) * (data[2 * k + 2 + c] - v);
                    v = guitar.mix(v, pos, c);
                }
                *dst++ = clamp((v + fx) * volume, -1.f, 1.f);
            }
            if (playing)
                pos += speed;
        }
    }
    void set(vector<float> buf, vector<float> stem = {}) {
        if (!stem.empty() && stem.size() != buf.size()) {
            check(abs(int(stem.size()) - int(buf.size())) <= 8820, "Duração da guitarra incompatível.");
            stem.resize(buf.size());
        }
        Lock l(id);
        data.swap(buf);
        guitar.samples.swap(stem);
        guitar.reset();
        pos = 0;
        playing = false;
        crowdFrames = effect = loopA = loopB = 0;
        speed = 1;
    }
    int duration() const { return (int)(data.size() / 88.2); }
    int now() {
        Lock l(id);
        return (int)round(pos / 44.1);
    }
    bool active() {
        Lock l(id);
        return playing;
    }
    void run(bool b) {
        Lock l(id);
        playing = b;
    }
    void seek(int ms) {
        Lock l(id);
        pos = clamp(ms, -5000, duration()) * 44.1;
        guitar.reset();
    }
    void rate(double s) {
        Lock l(id);
        speed = s;
    }
    void gain(int value) {
        Lock l(id);
        volume = value / 100.f;
    }
    void mistake() {
        Lock l(id);
        effect = 6500;
        guitar.duck = 17640;
    }
    void loop(int a = 0, int b = 0) {
        Lock l(id);
        loopA = int(a * 44.1);
        loopB = int(b * 44.1);
    }
} sound;
SDL_Renderer *ren;
SDL_Window *win;
SDL_Texture *menuArt, *setArt, *stage, *halo;
SDL_GameController *pad = nullptr;
bool testing = false, quit = false;
int mx = 0, my = 0;
Uint64 ticks() {
    return SDL_GetTicks64();
}
string message;
Uint64 expiry = 0;
void toast(string s, int ms = 2300) {
    message = s;
    expiry = ticks() + ms;
}
#undef small
