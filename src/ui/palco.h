#pragma once
#include "ui.h"

// Each cel has its own anatomy. Select poses by song position, not render frame count.
// The kick drum, bridge and belt line act as registration points between exposures.
namespace show {
struct Pose {
    int lead, bass, drums;
};
struct Textures {
    SDL_Texture *back, *front, *lead, *bass, *drums;
};
Textures artSet{};
bool animated = true;
void loadStage() {
    artSet = {art(L"Arte/cena.png"), art(L"Arte/publico.png"), art(L"Arte/voz.png", 214),
              art(L"Arte/baixo.png", 50), art(L"Arte/bateria.png", 42)};
}

Pose choreography(float beats, bool countIn, bool finale, bool drumRest = false) {
    // Four cels per beat. Phrase variants include guitar upstrokes, half-time
    // nods, cymbal crashes on the downbeat and a fill before the next phrase.
    static constexpr int solo[][16] = {{1, 2, 3, 2, 1, 0, 7, 0, 1, 2, 3, 4, 3, 2, 1, 0},
                                       {1, 2, 3, 4, 3, 2, 1, 2, 3, 4, 3, 2, 5, 6, 7, 0},
                                       {1, 0, 7, 0, 1, 2, 1, 0, 1, 2, 3, 2, 1, 5, 6, 7},
                                       {1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 2, 1, 0, 6, 7}};
    static constexpr int low[][16] = {{2, 3, 4, 3, 2, 1, 6, 7, 0, 1, 2, 3, 4, 3, 5, 1},
                                      {2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 4, 3, 2, 1, 6, 7},
                                      {6, 1, 5, 2, 3, 4, 3, 2, 1, 6, 7, 0, 1, 2, 5, 1},
                                      {2, 3, 5, 1, 2, 3, 4, 3, 5, 1, 6, 7, 0, 1, 5, 1}};
    static constexpr int kit[][16] = {{4, 2, 1, 0, 1, 5, 2, 3, 2, 5, 1, 0, 1, 5, 2, 3},
                                      {2, 5, 1, 0, 1, 5, 2, 3, 4, 2, 1, 0, 1, 5, 2, 3},
                                      {7, 5, 1, 0, 1, 2, 3, 2, 5, 2, 1, 0, 1, 5, 2, 3},
                                      {4, 2, 1, 0, 1, 5, 2, 3, 2, 1, 5, 3, 2, 5, 1, 6}};
    int tick = int(floor(max(0.f, beats) * 4 + .03f)), bar = tick / 16;
    int i = tick % 16;
    if (countIn)
        return {i < 8 ? 2 : 1, i < 8 ? 1 : 6, i % 4 == 3 ? 0 : 1};
    if (finale)
        return {7, 7, 7};
    // Cell 6 has both sticks raised. Hold it only while the host signals
    // a rest, leaving the other performers on their original beat.
    constexpr int sticksUp = 6;
    return {solo[bar % 4][i], low[(bar + 1) % 4][i], drumRest ? sticksUp : kit[bar % 4][i]};
}
void cel(SDL_Texture *tex, int index, float x, float y, float size) {
    int column = index % 4, row = index / 4;
    SDL_Rect source{column * 1774 / 4, row * 887 / 2, 443, 443};
    blit(tex, x, y, size, size, &source);
}
void cone(float source, float hit, float radius, C light, int strength) {
    // Tapered, feathered pools of light in the stage haze.
    for (int i = 1; i <= 7; i++) {
        float w = radius * i / 7;
        SDL_Vertex v[4] = {{{source - 6, 0}, alpha(light, strength / 6), {}},
                           {{source + 6, 0}, alpha(light, strength / 6), {}},
                           {{hit + w, 690}, alpha(light, 0), {}},
                           {{hit - w, 690}, alpha(light, 0), {}}};
        int idx[] = {0, 1, 2, 0, 2, 3};
        SDL_RenderGeometry(ren, nullptr, v, 4, idx, 6);
    }
    glow(source, 20, 122, 116, alpha(light, strength + 60));
    glow(hit, 574, 195, 112, alpha(light, strength / 2));
}
float rms(int t) {
    int last = clamp(int(t * 44.1), 0, int(sound.data.size() / 2));
    float sum = 0;
    for (int i = max(0, last - 4410); i < last; i += 22) {
        float v = sound.data[2 * i];
        sum += v * v;
    }
    return min(1.f, sqrtf(sum / 201.f) * 2.8f);
}
void mic() {
    stroke(444, 259, 523, 696, 12, black);
    stroke(440, 259, 519, 696, 2, dim);
    stroke(453, 250, 467, 312, 4, black);
    stroke(467, 312, 471, 405, 3, black);
    stroke(471, 405, 498, 532, 3, black);
    stroke(410, 235, 461, 253, 16, black);
    stroke(411, 230, 458, 247, 2, dim);
    oval(444, 256, 9, 10, black);
    oval(451, 252, 4, 4, dim);
    oval(407, 234, 15, 15, black);
    oval(406, 233, 13, 13, shade(dim, .49f));
    for (int i = -3; i <= 3; i++)
        stroke(398, 230 + i * 3, 415, 236 + i * 3, 1, black);
    stroke(401, 222, 411, 225, 2, white);
    stroke(418, 225, 410, 246, 3, shade(dim, .9f));
}
void draw(int t, const Song &song, bool power, bool drumRest = false, int lastChordMs = -1) {
    if (!animated) {
        blit(stage);
        return;
    }
    float b = max(0, t) * song.bpm / 60000.f;
    bool demo = song.dir.filename() == L"Asfalto" && song.bpm == 144;
    Pose p = choreography(b, demo && b < 8, demo && b >= 168.5f, drumRest);
    float time = t * .001f, phase = b - floorf(b), pulse = expf(-phase * 5);
    float loud = rms(t);
    float heat = .27f + .73f * loud;
    float wave = sinf(b * .39269908f), rise = cosf(b * 3.14159265f);
    C gold{255, 147, 49, 255};
    C hot = power ? C{85, 166, 255, 255} : gold;
    blit(artSet.back);
    cone(463, 200 + 422 * wave, 176, hot, 65 + heat * 42);
    cone(1014, 1220 + 382 * cosf(b * .39269908f), 151, cyan, 65 + heat * 48);
    cone(1215, 1044 + 362 * sinf(b * .237f), 115, hot, 42 + heat * 55);
    glow(793, 216, 355, 202, alpha(cyan, 45 + power * 73));
    cel(artSet.drums, p.drums, 611, 22, 378);
    glow(816, 378, 262, 87, alpha(hot, 75 * pulse * heat));
    // The musicians are in front of the backlights, behind the microphone and pit.
    float leadY = 140 + heat * 3 * rise;
    if (lastChordMs >= 0) {
        // Finish the downstroke once. Cell 3 rests the hand at the bridge.
        // At 120 BPM the vertical beat crosses neutral at 250 ms.
        p.lead = lastChordMs < 125 ? 1 : lastChordMs < 250 ? 2 : 3;
        if (lastChordMs >= 250)
            leadY = 140;
    }
    cel(artSet.lead, p.lead, 72, leadY, 545);
    cel(artSet.bass, p.bass, 1053, 126 - heat * 3 * rise, 531);
    mic();
    glow(131, 457, 212, 326, alpha(hot, 42 + 43 * pulse * heat));
    glow(1490, 432, 266, 288, alpha(cyan, 43 + 57 * pulse * heat));
    for (int i = 0; i < 46; i++) {
        float v = fmodf(2800 + i * 271.f + time * (19 + i % 29), 640.f) / 640.f;
        float x = 800 + 763 * sinf(i * 6.365f) + 21 * sinf(time * .9f + i);
        float size = 3 + i % 6;
        glow(x, 642 - 640 * v, size, size, alpha(i % 3 ? hot : cyan, 146 * sinf(v * 3.14159f) * heat));
    }
    float jump = heat * (8 + 7 * power) * (1.f + rise);
    blit(artSet.front, -25 + 7 * wave, 13 - jump, 1650, 947);
}
} // namespace show
