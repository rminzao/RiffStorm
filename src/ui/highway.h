#pragma once
#include "../rhythm/legato.h"
#include <optional>
inline constexpr float hitY = 754;
inline constexpr float skyline = 207;
float fretWidth(float y) {
    return 34 + .202f * (y - skyline);
}
float laneX(float lane, float y) {
    return 800 + (lane - 2) * fretWidth(y);
}
float noteY(float ms, int horizon) {
    float a = 1 - ms / horizon;
    return skyline + (hitY - skyline) * a * (.73f + .27f * a);
}
float atY(float ms) {
    return noteY(ms, game.horizon());
}

#include "guard_marks.h"

void gem(float x, float y, float r, C c, float visibility = 1,
         rhythm::Technique technique = rhythm::Technique::Pick) {
    auto hue = [&](C color, float intensity = 1.f) {
        return alpha(color, int(255 * intensity * visibility));
    };
    float h = r * .47f;
    oval(x, y + h * .42f, r * 1.06f, h * 1.05f, hue(black, .8f));
    glow(x, y, r * 1.8f, h * 2.4f, hue(c, .62f));
    oval(x, y + h * .22f, r, h, hue(C{51, 47, 45, 255}));
    oval(x, y, r, h, hue(white));
    oval(x, y, r * .92f, h * .9f, hue(shade(c, .41f)));
    oval(x, y - h * .09f, r * .86f, h * .76f, hue(c));
    oval(x, y - h * .15f, r * .66f, h * .54f, hue(shade(c, .78f)));
    oval(x, y - h * .24f, r * .6f, h * .37f, hue(c));
    if (technique == rhythm::Technique::Pick) {
        oval(x - r * .12f, y - h * .42f, r * .39f, h * .13f, hue(white, .86f));
    } else {
        // Keep the lane colour visible around a white centre. The chevron is
        // readable even if the controller colours are difficult to distinguish.
        float sign = technique == rhythm::Technique::Hammer ? -1.f : 1.f;
        oval(x, y - h * .12f, r * .59f, h * .6f, hue(white));
        for (float side : {-1.f, 1.f})
            stroke(x + side * r * .26f, y + h * (-.12f - .18f * sign), x, y + h * (-.12f + .2f * sign),
                   max(1.f, r * .084f), hue(black));
    }
}

string fretLabel(int physical) {
    return pad ? keyName[physical] : string(1, "ASDFG"[physical]);
}

void receptor(int lane, int t) {
    const float x = laneX(lane, hitY);
    const C c = lane < game.lanes ? paint[lane] : shade(dim, .33f);
    const int physical = game.receptorButton(lane, t);
    const bool pressed = lane < game.lanes && game.held[physical];
    const float h = pressed ? 24 : 30;
    const int age = t - game.flash[lane];
    if (lane < game.lanes)
        glow(x, hitY, 112, 68, alpha(c, age >= 0 && age < 220 ? 250 : pressed ? 200 : 90));
    oval(x, hitY + (pressed ? 3 : 7), 64, h + 1, black);
    oval(x, hitY, 64, h, C{116, 115, 120, 255});
    oval(x, hitY, 61, h - 2, black);
    oval(x, hitY, 58, h - 4, c);
    oval(x, hitY, 53, h - 8, pressed ? shade(c, .57f) : C{19, 15, 16, 255});
    if (lane < game.lanes) {
        stroke(x - 46, hitY, x + 46, hitY, 2, alpha(white, pressed ? 190 : 77));
        txt(fretLabel(physical), x, hitY + 68, 33, pressed ? c : white, true);
    }
}

void sustain(int lane, float top, float bottom, C color, int t, bool held, float bend) {
    if (top >= bottom)
        return;
    auto edge = [&](float y, float width) {
        float wave =
            held ? (2 + 9 * fabsf(bend)) * sinf(y * .065f - .018f * t) * sinf((bottom - y) * .018f) : 0;
        return laneX(lane, y) + wave + fretWidth(y) * width;
    };
    for (float a = top; a < bottom;) {
        float b = held ? min(bottom, a + 10) : bottom;
        for (float w : {.105f, .059f, .017f}) {
            C c = w < .02f ? white : w < .06f ? color : alpha(color, 77);
            poly({{edge(a, -w), a}, {edge(a, w), a}, {edge(b, w), b}, {edge(b, -w), b}}, c);
        }
        a = b;
    }
}
// A duel pick occupies a verified rest in this lane. Its lifetime comes
// from Match, so it cannot move the indexes of the recorded song.
void extraPick(const Note &n, int displayTime) {
    const int d = n.t - displayTime;
    if (d > game.horizon() || d < -300)
        return;
    const float y = atY(float(d)), x = laneX(n.l, y);
    if (y > 925)
        return;
    const float fade = clamp((y - skyline) / 55, 0.f, 1.f);
    const float width = fretWidth(y);
    glow(x, y, width * .64f, width * .32f, alpha(yellow, int(192 * fade)));
    gem(x, y, width * .323f, paint[n.l], fade);
    const float top = min(y - width * .16f - 4, hitY - 34) - 29;
    const float center = laneX(n.l, top + 14);
    const float label = clamp((top - skyline) / 25, 0.f, 1.f);
    const float w = min(width * .93f, 70.f);
    if (label > 0) {
        box(center - w * .5f, top, w, 28, alpha(yellow, int(255 * label)));
        txt("+ " + fretLabel(n.l), center, top + 14, 21, alpha(black, int(255 * label)), true, w - 4);
    }
}

void highway(int t, Song &s, int visualLead = 0, float bend = 0, std::optional<Note> extra = std::nullopt,
             bool drumRest = false, int lastChordMs = -1,
             const std::optional<battle::GuardPreview> &guard = std::nullopt) {
    const int displayTime = t + visualLead;
    show::draw(t, s, t < game.boost, drumRest, lastChordMs);
    float beat = 60000.f / s.bpm;
    bool power = t < game.boost;
    float pulse = 1 - fmodf(max(0, t), beat) / beat;
    glow(360, 0, 480, 670, alpha(power ? cyan : yellow, 95 * pulse));
    glow(1260, 110, 520, 640, alpha(cyan, 115 * pulse));
    auto band = [](float a, float b, C c) {
        poly({{laneX(-.5f, a), a}, {laneX(4.5f, a), a}, {laneX(4.5f, b), b}, {laneX(-.5f, b), b}}, c);
    };
    band(skyline, 900, C{27, 17, 17, 248});
    for (int i = 1; i < 153; ++i) {
        const float l = -.5f + i * (5.f / 153);
        stroke(laneX(l, skyline), skyline, laneX(l, 900), 900, .5f + (i * 13 % 5),
               i % 3 ? alpha(black, 23 + i % 57) : C{155, 103, 75, 31});
    }
    for (int i = 0; i < 6; i++) {
        float l = i - .5f;
        bool edge = i == 0 || i == 5;
        stroke(laneX(l, skyline), skyline, laneX(l, 900), 900, edge ? 13 : 2, C{73, 60, 53, 200});
        if (edge) {
            if (game.combo >= 30)
                stroke(laneX(l, skyline), skyline, laneX(l, 900), 900, 21, alpha(power ? cyan : yellow, 78));
            stroke(laneX(l, skyline), skyline, laneX(l, 900), 900, 4,
                   power              ? cyan
                   : game.combo >= 30 ? yellow
                                      : dim);
        }
    }
    for (int j = int(displayTime / beat) - 1; j <= int((displayTime + game.horizon()) / beat) + 1; j++) {
        float d = j * beat - displayTime;
        if (d > game.horizon() || d < -240)
            continue;
        band(atY(d), atY(d) + 2, alpha(white, j % 4 ? 38 : 90));
    }
    for (int l = 0; l < 5; l++) {
        stroke(laneX(l, skyline), skyline, laneX(l, 900), 900, 6, black);
        stroke(laneX(l, skyline), skyline, laneX(l, 900), 900, 2, alpha(white, 116));
    }
    for (int l = game.lanes; l < 5; l++) {
        poly({{laneX(l - .5f, skyline), skyline},
              {laneX(l + .5f, skyline), skyline},
              {laneX(l + .5f, 900), 900},
              {laneX(l - .5f, 900), 900}},
             alpha(black, 195));
    }
    band(hitY - 2, hitY + 2, power ? cyan : white);
    if (power)
        for (float lane : {-.5f, 4.5f})
            fx::discharge(laneX(lane, skyline), skyline, laneX(lane, 890), 890, t, int(lane * 2));
    glow(800, hitY, 490, 14, alpha(white, 150));
    for (int l = 0; l < 5; ++l)
        receptor(l, t);
    for (int i = int(game.notes.size()) - 1; i >= 0; i--) {
        Note n = game.notes[i];
        if (extra && n.t < extra->t) {
            extraPick(*extra, displayTime);
            extra.reset();
        }
        int d = n.t - displayTime;
        if (d > game.horizon() || d + n.d < -300)
            continue;
        C c = paint[n.l];
        float y = atY(float(d)), x = laneX(n.l, y);
        if (n.d && d + n.d > 0 && game.state[i] != 2 && (game.state[i] != 1 || game.end[n.l] > t)) {
            bool held = game.state[i] == 1;
            sustain(n.l, atY(min(game.horizon(), d + n.d)), held ? hitY : min(hitY, y), c, t, held, bend);
        }
        if (y <= 925 && game.state[i] != 1) {
            const float fade = clamp((y - skyline) / 55, 0.f, 1.f);
            const bool missed = game.state[i] == 2;
            gem(x, y, fretWidth(y) * .323f, missed ? shade(c, .32f) : c, missed ? fade * .45f : fade,
                n.technique);
            // Place the physical label just above the head, clear of its legato chevron.
            const int physical = game.button(n.l, n.t);
            if (guard && !missed && physical == n.l)
                showduel::drawGuardMark(*guard, n, y);
            if (physical != n.l && !missed && y < hitY + 32 && fade > 0) {
                const float width = fretWidth(y);
                const int size = width < 58 ? 14 : width < 96 ? 17 : 21;
                const float h = size * 1.5f, w = min(width * .84f, size * 2.f);
                // Keep the badge clear of the 30 px receptor even on a late hit.
                const float top = min(y - width * .16f - 3, hitY - 34) - h;
                const float center = laneX(n.l, top + h / 2);
                const float labelFade = clamp((top - skyline) / 25, 0.f, 1.f);
                box(center - w / 2, top, w, h, alpha(black, int(232 * labelFade)));
                txt(fretLabel(physical), center, top + h / 2, size, alpha(white, int(255 * labelFade)), true,
                    w);
            }
        }
    }
    if (extra)
        extraPick(*extra, displayTime);
    for (int l = 0; l < game.lanes; l++) {
        int elapsed = t - game.attack[l];
        if (elapsed >= 0 && (elapsed < 320 || game.end[l] > t))
            fx::burst(laneX(l, hitY), hitY, l, paint[l], elapsed, game.end[l] > t, power, t);
    }
    if (game.last <= t && t - game.last < 245 && game.tint.r == red.r && game.tint.g == red.g)
        glow(800, 757, 645, 80, alpha(red, 195 * (1 - (t - game.last) / 245.f)));
    if (game.last <= t && t - game.last < 470) {
        box(14, 533, 278, 54, alpha(black, 215));
        txt(game.msg, 153, 560, 32, game.tint, true, 256);
    }
    if (canSkipIntro(t)) {
        box(555, 424, 490, 73, alpha(black, 224));
        txt(pad ? "TRIÂNGULO   PULAR INTRO" : "P   PULAR INTRO", 800, 460, 34, yellow, true);
    } else if (t < game.notes.front().t - 900)
        txt("PREPARE-SE", 800, 460, 48, yellow, true);
    tape(24, 14, 323, 54);
    txt(upper(s.artist), 43, 41, 38, black, false, 281);
    box(18, 76, 428, 80, alpha(black, 198));
    txt(upper(s.title), 29, 98, 30, white, false, 406);
    box(38, 136, 242, 5, dim);
    box(38, 136, 242.f * t / sound.duration(), 5, cyan);
    small(fmt(t) + " / " + fmt(sound.duration()), 295, 137, 16);
    box(18, 159, 286, 42, alpha(black, 215));
    txt(diffName[game.level], 29, 179, 26, levelColor[game.level]);
    small(scrollLabel(game.scroll), 242, 179, 19, white, true);
    SDL_Rect logo{0, 0, 345, 150};
    blit(setArt, 1272, 12, 310, 135, &logo);
    box(10, 622, 286, 252, alpha(black, 222));
    tape(16, 608, 215, 51);
    txt("PONTUAÇÃO", 39, 633, 32, black);
    txt(to_string(game.score), 30, 708, 78, white, false, 250);
    tape(30, 766, 123, 80, power ? cyan : yellow);
    txt(to_string(game.multiplier(t)) + "x", 88, 806, 59, black, true);
    txt(to_string(game.combo), 222, 788, 41, white, true);
    small("COMBO", 222, 830, 16, dim, true);
    float ax = 1440, ay = 717;
    oval(ax, ay, 143, 143, black);
    oval(ax, ay, 139, 139, dim);
    oval(ax, ay, 135, 135, black);
    for (int j = 0; j < 40; j++) {
        float a = 3.14159f + j * .08055f;
        stroke(ax + 88 * cos(a), ay + 88 * sin(a), ax + 124 * cos(a), ay + 124 * sin(a), 7,
               j < 13   ? red
               : j < 25 ? yellow
                        : paint[0]);
    }
    float ang = 3.14159f + game.hp * .031416f;
    stroke(ax, ay, ax + 112 * cos(ang), ay + 112 * sin(ang), 6, white);
    oval(ax, ay, 11, 11, yellow);
    box(1294, 733, 291, 144, black);
    txt("DESEMPENHO", 1440, 753, 27, white, true);
    tape(1300, 779, 145, 40);
    txt("PODER", 1324, 798, 27, black);
    small(pad ? "Quadrado" : "Tecla E", 1511, 800, 17, power ? cyan : white, true);
    outline(1310, 831, 258, 26, white);
    box(1315, 836, 248 * (power ? (game.boost - t) / 8000.f : game.power / 100.f), 16, cyan);
    if (power || game.power >= 50)
        glow(1440, 843, 185, 43, alpha(cyan, 175));
}
