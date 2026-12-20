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
#include "../rhythm/legato.h"
namespace fs = std::filesystem;
using namespace std;
using J = nlohmann::json;
using C = SDL_Color;
constexpr C white{255, 241, 208, 255}, black{12, 11, 12, 255}, yellow{255, 205, 0, 255},
    cyan{0, 232, 248, 255}, dim{180, 173, 168, 255}, red{255, 66, 68, 255};
constexpr C paint[5] = {
    {36, 248, 96, 255}, {255, 44, 66, 255}, {255, 207, 8, 255}, {25, 168, 255, 255}, {255, 122, 14, 255}};
const string keyName[] = {"L2", "L1", "R1", "R2", "X"};
using rhythm::Chart;
using rhythm::Difficulty;
using rhythm::levels;
using rhythm::Note;
using rhythm::rules;
const string diffName[levels] = {"FÁCIL", "NORMAL", "DIFÍCIL", "EXPERT", "INSANO"};
// Keep existing filenames for earlier installations and custom charts.
const string diffFile[levels] = {"facil.json", "medio.json", "dificil.json", "especialista.json",
                                 "insano.json"};
constexpr C levelColor[levels] = {paint[0], paint[3], yellow, red, {210, 123, 255, 255}};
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
    Chart load(int diff, bool requireExact = false) const {
        if (requireExact)
            check(fs::is_regular_file(dir / diffFile[diff]),
                  "Falta o mapa original deste nível para o duelo.");
        if (diff == 4 && !fs::exists(dir / diffFile[4]))
            return extendedExpert(load(3));
        Chart v;
        auto j = readJson(dir / diffFile[diff]);
        check(j.is_array() && j.size() < 50000, "Mapa inválido");
        for (const auto &a : j) {
            check(a.is_array() && (a.size() == 3 || a.size() == 4), "Formato de nota inválido.");
            if (requireExact) {
                for (const auto &value : a)
                    check(value.is_number_integer() && value >= 0 && value <= 900000,
                          "O mapa de duelo precisa de números inteiros válidos.");
            }
            Note n{a.at(0), a.at(1), a.at(2)};
            if (a.size() == 4) {
                check(a[3].is_number_integer() && (a[3] == 0 || a[3] == 1 || a[3] == 2),
                      "Técnica de guitarra desconhecida.");
                n.technique = static_cast<rhythm::Technique>(a[3].get<int>());
            }
            if (n.l >= 0 && n.l < 5 && n.t >= 0 && n.t < 900000 && n.d >= 0 && n.d <= 900000)
                v.push_back(n);
            else if (requireExact)
                throw std::invalid_argument("Nota fora do intervalo do duelo.");
        }
        sort(v.begin(), v.end());
        const int corrected = rhythm::normalizeTechniques(v);
        check(!requireExact || !corrected, "Revise os ligados deste mapa antes do duelo.");
        return v;
    }
    void save(int diff, Chart v) const {
        sort(v.begin(), v.end());
        J j = J::array();
        for (auto n : v) {
            J row = J::array({n.t, n.l, n.d});
            if (n.technique != rhythm::Technique::Pick)
                row.push_back(int(n.technique));
            j.push_back(std::move(row));
        }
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
        guitar.hit(combo);
    }
    void presence(int combo, bool activePower) {
        Lock l(id);
        guitar.presence(combo, activePower);
    }
    void stringEffect(const battle::StringCue &playerCue, int offsetMs) {
        Lock l(id);
        if (!guitar.samples.empty())
            guitar.tone.set(battle::Side::Player, playerCue, offsetMs);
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
    int loopA = 0, loopB = 0, crowdFrames = 0;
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
        float *const output = dst;
        const int requested = frames;
        if (lia.left)
            frames = min(frames, lia.left);
        for (int i = 0; i < frames; i++) {
            if (loopB > loopA && pos >= loopB)
                pos = loopA;
            if (pos >= data.size() / 2)
                playing = false;
            int k = (int)pos;
            if (playing) {
                guitar.tick();
                // A single position for both channels. When paused neither
                // the warm-up nor the 10 ms recovery may advance.
                if (!guitar.samples.empty())
                    guitar.tone.tick(pos);
            }
            float fx = playing ? guitar.audience() + guitar.errorSound() : 0.f;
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

        // Only the recalled soundcheck owns this envelope. Never scale
        // another song, update the saved volume or edit the source PCM.
        if (lia.left) {
            const float span = float(max(1, lia.length - 1));
            for (int i = 0; i < frames; ++i) {
                const float factor = float(--lia.left) / span;
                output[2 * i] *= factor;
                output[2 * i + 1] *= factor;
            }
            if (!lia.left) {
                playing = false;
                fill(dst, output + 2 * requested, 0.f);
            }
        }
        if (lia.owns && pos >= data.size() / 2)
            playing = false;
    }
    void set(vector<float> buf, vector<float> stem = {}) {
        replaceAudio(std::move(buf), std::move(stem), false);
    }
    void playLia(vector<float> clip) {
        check(clip.size() == 2 * 264600, "A passagem de Lia precisa de seis segundos estéreo.");
        replaceAudio(std::move(clip), {}, true);
    }
    // On focus loss request immediate silence, even after the panel has
    // closed. Already submitted device frames cannot be recalled.
    bool stopLia(bool immediate = false) {
        Lock l(id);
        if (!lia.owns || !playing)
            return false;
        if (immediate) {
            lia.left = 0;
            playing = false;
        } else if (!lia.left) {
            lia.left = lia.length = clamp(int(data.size() / 2) - int(pos), 0, 256);
            if (!lia.left)
                playing = false;
        }
        return true;
    }

  private:
    struct {
        bool owns = false;
        int length = 0, left = 0;
    } lia;

    void replaceAudio(vector<float> buf, vector<float> stem, bool preview) {
        if (!stem.empty() && stem.size() != buf.size()) {
            check(abs(int(stem.size()) - int(buf.size())) <= 8820, "Duração da guitarra incompatível.");
            stem.resize(buf.size());
        }
        Lock l(id);
        data.swap(buf);
        guitar.samples.swap(stem);
        guitar.reset();
        pos = 0;
        lia = {preview, 0, 0};
        playing = preview;
        crowdFrames = loopA = loopB = 0;
        speed = 1;
    }

  public:
    int duration() const { return (int)(data.size() / 88.2); }
    struct Snapshot {
        int now, duration;
        bool active;

        bool interrupted() const { return !active && now + 1 < duration; }
    };

    // A callback can finish the track while the game processes input.
    // Advance the chart and test for completion using the same audio frame.
    Snapshot snapshot() {
        Lock l(id);
        return {int(round(pos / 44.1)), duration(), playing};
    }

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
        // Resuming a game cannot restart a dismissed recollection.
        if (!lia.owns)
            playing = b;
        else if (!b) {
            lia.left = 0;
            playing = false;
        }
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
    void mistake(int kind = 0) {
        Lock l(id);
        guitar.mistake(kind);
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
