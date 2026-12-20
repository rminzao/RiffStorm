#pragma once
#include "partida.h"

namespace calibration {
constexpr int taps = 16, beats = 32, limit = 300;
enum Phase { Listen, Watch, Done };

struct Meter {
    array<int, taps> samples{};
    int count = 0, last = -1;
    bool record(int now, int first, int period) {
        if (count >= taps || now < first - limit)
            return false;
        int beat = (now - first + period / 2) / period;
        int delta = now - (first + beat * period);
        if (beat < 0 || beat >= beats || beat <= last || abs(delta) > limit)
            return false;
        samples[count++] = delta;
        last = beat;
        return true;
    }
    int median() const {
        auto a = samples;
        sort(a.begin(), a.end());
        return int(round((a[7] + a[8]) * .5));
    }
    bool stable() const {
        const int m = median();
        return count == taps &&
               count_if(samples.begin(), samples.end(), [m](int n) { return abs(n - m) <= 95; }) >= 11;
    }
};

struct Session {
    Phase phase = Listen;
    bool running = false;
    Meter meter;
    int audio = 0, video = 0, horizon = 1400;
    Uint64 nextStart = 0, flashUntil = 0;
    string notice;
    int first() const { return phase == Listen ? 1050 : horizon + 400; }
    int period() const { return phase == Listen ? 700 : 1100; }
    void stop(string reason) {
        sound.run(false);
        running = false;
        notice = reason;
        nextStart = ticks() + 520;
    }
    void start() {
        if (ticks() < nextStart || running || phase == Done)
            return;
        meter = {};
        notice.clear();
        int length = first() + period() * beats;
        vector<float> pcm(size_t(length) * 441 / 10 * 2);
        if (phase == Listen) {
            for (int n = 0; n < beats; n++) {
                int idx = (first() + n * period()) * 441 / 10;
                for (int k = 0; k < 3500; k++) {
                    float t = k / 44100.f;
                    float wave = .44f * expf(-58 * t) * min(1.f, k / 27.f) *
                                 (.7f * sinf(6.2831853f * 830 * t) + .3f * sinf(6.2831853f * 1245 * t));
                    pcm[(idx + k) * 2] = pcm[(idx + k) * 2 + 1] = wave;
                }
            }
        }
        sound.set(move(pcm));
        sound.run(true);
        running = true;
    }
    bool tap(int now) {
        if (!running || !meter.record(now, first(), period()))
            return false;
        flashUntil = ticks() + 105;
        if (meter.count < taps)
            return false;
        if (!meter.stable()) {
            stop("Os toques variaram muito. Repita esta etapa.");
            return false;
        }
        stop("");
        if (phase == Listen) {
            audio = meter.median();
            phase = Watch;
            meter = {};
            nextStart = ticks() + 1000;
            return false;
        }
        video = meter.median();
        phase = Done;
        return true;
    }
    void draw() const {
        blit(menuArt);
        box(0, 0, 1600, 900, alpha(black, 196));
        box(190, 55, 1220, 794, alpha(black, 229));
        tape(238, 91, 512, 76);
        txt("CALIBRAÇÃO", 271, 128, 54, black);
        small(pad ? string(SDL_GameControllerName(pad)) : "Enter ou clique esquerdo", 1080, 130, 21, cyan,
              true, 485);
        if (phase == Done) {
            txt("AJUSTES SALVOS", 800, 294, 64, yellow, true);
            small("Áudio    " + to_string(audio) + " ms                Vídeo    " + to_string(video) + " ms",
                  800, 406, 35, white, true);
            small("Os ajustes já estão valendo para as partidas.", 800, 486, 24, dim, true);
            chip(517, 607, 566, 83, "X   /   VOLTAR AO MENU", true, 35);
            return;
        }
        bool listen = phase == Listen;
        txt(listen ? "01 / 02     ÁUDIO" : "02 / 02     VÍDEO", 800, 228, 49, white, true);
        small(listen ? "Toque uma vez a cada bip. Acompanhe o ritmo pelo som."
                     : "Toque quando o centro da nota cruzar a linha branca. Esta etapa é silenciosa.",
              800, 295, 24, white, true, 1080);
        for (int i = 0; i < taps; i++)
            box(322 + i * 60, 349, 53, 10, i < meter.count ? cyan : C{69, 63, 57, 255});
        small(to_string(meter.count) + " / 16", 800, 389, 23, cyan, true);
        if (!running) {
            if (!notice.empty())
                small(notice, 800, 455, 23, yellow, true);
            else if (!listen)
                small("Etapa de áudio concluída.", 800, 455, 23, cyan, true);
            if (ticks() >= nextStart)
                chip(470, 518, 660, 96, listen ? "X   /   INICIAR OS BIPES" : "X   /   INICIAR AS NOTAS",
                     true, 39);
            small("Também funciona com Enter ou clique esquerdo.", 800, 677, 22, dim, true);
        } else if (listen) {
            oval(800, 564, 85, 85, ticks() < flashUntil ? cyan : white);
            oval(800, 564, 78, 78, black);
            txt("X", 800, 565, 86, cyan, true);
            small("Se perder um bip, continue no próximo.", 800, 718, 21, dim, true);
        } else {
            const auto at = sound.now();
            poly({{755, 428}, {845, 428}, {923, 789}, {677, 789}}, C{34, 31, 32, 255});
            for (int side : {-1, 1})
                stroke(800 + 45 * side, 428, 800 + 123 * side, 789, 3, dim);
            oval(800, 754, 64, 29, ticks() < flashUntil ? cyan : yellow);
            oval(800, 754, 58, 24, black);
            stroke(631, 754, 969, 754, 5, white);
            for (int i = 0; i < beats; i++) {
                int d = first() + i * period() - at;
                float y = noteY(float(d), horizon);
                if (d <= horizon && y >= 428 && y <= 786)
                    gem(800, y, (36 + .237f * (y - 231)) * .31f, yellow);
            }
        }
        small("Círculo ou Esc para cancelar", 800, 815, 18, dim, true);
    }
};
} // namespace calibration
