#pragma once
#include "palco.h"
#include "stage_fx.h"
struct Round {
    int level = 1, scroll = 100, lanes = 4;
    bool practice = false, failed = false;
    int horizon() const { return 175000 / scroll; }
    Chart notes;
    vector<int> state;
    int score = 0, combo = 0, best = 0, hits = 0, perfect = 0, power = 0, boost = -9999, hp = 55, broken = 0;
    int flash[5]{}, end[5]{}, last = -5000;
    int attack[5]{};
    bool held[5]{};
    string msg;
    C tint = white;
    int multiplier(int t) { return min(4, 1 + combo / 10) * (boost > t ? 2 : 1); }
    void reset(Chart c, int difficulty, int speed = 0, bool training = false) {
        *this = Round();
        level = difficulty;
        practice = training;
        scroll = speed ? clamp(speed, 50, 300) : rules[level].scroll;
        lanes = rules[level].lanes;
        for (auto n : c)
            lanes = max(lanes, n.l + 1);
        notes = move(c);
        state.resize(notes.size());
        for (int i = 0; i < 5; i++) {
            held[i] = down(i);
            flash[i] = end[i] = -5000;
            attack[i] = -5000;
        }
    }
    void miss(int t, string s) {
        last = t;
        tint = red;
        msg = s;
        combo = 0;
        int before = hp;
        hp = max(0, hp - rules[level].penalty);
        if (!practice && before > 20 && hp <= 20)
            sound.boo();
        if (!practice && hp == 0)
            failed = true;
        sound.mistake();
    }
    void activate(int t) {
        if (power >= 50 && t >= boost) {
            boost = t + power * 80;
            power = 0;
            sound.cheer();
        }
    }
    void press(int l, int t) {
        int j = -1, gap = rules[level].window + 1;
        for (int i = 0; i < notes.size(); i++) {
            auto n = notes[i];
            if (n.t > t + rules[level].window)
                break;
            if (!state[i] && n.l == l && abs(n.t - t) < gap) {
                j = i;
                gap = abs(n.t - t);
            }
        }
        if (j < 0) {
            if (!notes.empty() && t > notes[0].t - 175)
                miss(t, "FORA DO TEMPO");
            return;
        }
        state[j] = 1;
        hits++;
        combo++;
        sound.hit(combo);
        best = max(combo, best);
        hp = min(100, hp + 2);
        bool clean = gap <= rules[level].perfect;
        if (clean)
            perfect++;
        score += (clean ? 100 : 70) * multiplier(t);
        if (boost <= t)
            power = min(100, power + 3);
        flash[l] = last = t;
        attack[l] = t;
        end[l] = notes[j].d ? notes[j].t + notes[j].d : -5000;
        tint = clean ? yellow : cyan;
        msg = clean ? "PERFEITO!" : "BOA!";
    }
    void step(int t, array<bool, 5> keys) {
        for (int l = 0; l < 5; l++) {
            if (end[l] > -5000) {
                if (t >= end[l] - 75) {
                    score += 50 * multiplier(t);
                    end[l] = -5000;
                } else if (!keys[l]) {
                    broken++;
                    miss(t, "SEGURE!");
                    end[l] = -5000;
                } else
                    flash[l] = t;
            }
            if (keys[l] && !held[l])
                press(l, t);
            held[l] = keys[l];
        }
        for (int i = 0; i < notes.size() && notes[i].t < t - rules[level].window; i++)
            if (!state[i]) {
                state[i] = 2;
                miss(t, "PASSOU");
            }
    }
    int pct() { return notes.empty() ? 0 : 100 * (hits - broken) / int(notes.size()); }
} game;
float laneX(float lane, float y) {
    return 800 + (lane - 2) * (36 + .237f * (y - 231));
}
float noteY(float ms, int horizon) {
    float a = 1 - ms / horizon;
    return 231 + 523 * a * (.49f + .51f * a);
}
float atY(float ms) {
    return noteY(ms, game.horizon());
}
void gem(float x, float y, float r, C c) {
    glow(x, y, r * 2.2f, r * 1.4f, alpha(c, 215));
    auto cut = [&](float w, float dy, C col) {
        float h = w * .37f, b = y + dy;
        poly({{x - w, b},
              {x - w * .7f, b - h},
              {x + w * .7f, b - h},
              {x + w, b},
              {x + w * .94f, b + h * .65f},
              {x + w * .58f, b + h},
              {x - w * .58f, b + h},
              {x - w * .94f, b + h * .65f}},
             col);
    };
    cut(r, 5, black);
    cut(r, 2, c);
    cut(r * .94f, 0, shade(c, .5f));
    cut(r * .88f, -r * .07f, white);
    cut(r * .82f, -r * .07f, c);
    cut(r * .6f, -r * .1f, shade(c, .8f));
    stroke(x - r * .5f, y - r * .26f, x + r * .46f, y - r * .26f, r * .06f, white);
    glow(x - r * .26f, y - r * .13f, r * .65f, r * .43f, alpha(white, 155));
}
void highway(int t, Song &s, int visualLead = 0) {
    const int displayTime = t + visualLead;
    show::draw(t, s, t < game.boost);
    float beat = 60000.f / s.bpm;
    bool power = t < game.boost;
    float pulse = 1 - fmodf(max(0, t), beat) / beat;
    glow(360, 0, 480, 670, alpha(power ? cyan : yellow, 95 * pulse));
    glow(1260, 110, 520, 640, alpha(cyan, 115 * pulse));
    auto band = [](float a, float b, C c) {
        poly({{laneX(-.5f, a), a}, {laneX(4.5f, a), a}, {laneX(4.5f, b), b}, {laneX(-.5f, b), b}}, c);
    };
    band(231, 900, C{13, 10, 12, 246});
    for (int i = 0; i < 670; i += 3)
        box(laneX(-.5f, i + 231), i + 231, 5 * (36 + i * .237f), 2, alpha(white, 3 + i * 71 % 10));
    for (int i = 0; i < 6; i++) {
        float l = i - .5f;
        stroke(laneX(l, 231), 231, laneX(l, 900), 900, i == 0 || i == 5 ? 9 : 2, C{73, 60, 53, 200});
        if (i == 0 || i == 5)
            stroke(laneX(l, 231), 231, laneX(l, 900), 900, 3, power ? cyan : white);
    }
    for (int j = int(displayTime / beat) - 1; j <= int((displayTime + game.horizon()) / beat) + 1; j++) {
        float d = j * beat - displayTime;
        if (d > game.horizon() || d < -240)
            continue;
        band(atY(d), atY(d) + 2, alpha(white, j % 4 ? 38 : 90));
    }
    for (int l = 0; l < 5; l++) {
        stroke(laneX(l, 231), 231, laneX(l, 900), 900, 6, black);
        stroke(laneX(l, 231), 231, laneX(l, 900), 900, 2, alpha(white, 183));
    }
    for (int l = game.lanes; l < 5; l++) {
        poly({{laneX(l - .5f, 231), 231},
              {laneX(l + .5f, 231), 231},
              {laneX(l + .5f, 900), 900},
              {laneX(l - .5f, 900), 900}},
             alpha(black, 195));
    }
    band(750, 757, power ? cyan : white);
    if (power)
        for (float lane : {-.5f, 4.5f})
            fx::discharge(laneX(lane, 231), 231, laneX(lane, 890), 890, t, int(lane * 2));
    glow(800, 754, 620, 16, white);
    for (int i = int(game.notes.size()) - 1; i >= 0; i--) {
        Note n = game.notes[i];
        int d = n.t - displayTime;
        if (d > game.horizon() || d + n.d < -150)
            continue;
        C c = paint[n.l];
        float y = atY(float(d)), x = laneX(n.l, y);
        if (n.d && d + n.d > 0 && game.state[i] != 2 && (game.state[i] != 1 || game.end[n.l] > t)) {
            float b = atY(min(game.horizon(), d + n.d)), a = min(754.f, y);
            for (int k : {35, 16, 6})
                stroke(laneX(n.l, b), b, laneX(n.l, a), a, k, k == 6 ? white : alpha(c, k == 16 ? 245 : 87));
        }
        if (!game.state[i])
            gem(x, y, (36 + .237f * (y - 231)) * .31f, c);
    }
    for (int l = 0; l < 5; l++) {
        float x = laneX(l, 811);
        C c = paint[l];
        if (l >= game.lanes) {
            oval(x, 811, 62, 28, shade(dim, .24f));
            oval(x, 811, 60, 26, black);
            continue;
        }
        int age = t - game.flash[l];
        bool lit = age >= 0 && age < 245;
        glow(x, 814, 125, 79, alpha(c, lit ? 250 : 155));
        oval(x, 815, 70, 37, black);
        oval(x, 811, 68, 34, c);
        oval(x, 811, 63, 29, game.held[l] ? shade(c, .57f) : black);
        txt(pad ? keyName[l] : string(1, "ASDFG"[l]), x, 809, 37, white, true);
        int elapsed = t - game.attack[l];
        if (elapsed >= 0 && (elapsed < 320 || game.end[l] > t))
            fx::burst(laneX(l, 754), 754, l, c, elapsed, game.end[l] > t, power, t);
    }
    if (game.last <= t && t - game.last < 245 && game.tint.r == red.r && game.tint.g == red.g)
        glow(800, 757, 645, 80, alpha(red, 195 * (1 - (t - game.last) / 245.f)));
    if (game.last <= t && t - game.last < 470) {
        txt(game.msg, 802, 657, 32, black, true);
        txt(game.msg, 800, 655, 32, game.tint, true);
    }
    if (t < game.notes.front().t - 900)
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
