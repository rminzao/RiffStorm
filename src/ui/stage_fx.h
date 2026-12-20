#pragma once
#include "ui.h"

namespace fx {
constexpr float tau = 6.28318531f;

// Each burst is evaluated from the hit timestamp. It remains stable under frame skips.
void burst(float x, float y, int lane, C color, int ms, bool sustain, bool power, int clock) {
    const float u = clamp(ms / 320.f, 0.f, 1.f);
    const float fade = 1 - u;
    const C fire = power ? cyan : C{255, 115, 16, 255};
    const C core = power ? white : yellow;
    const float pulse = sustain ? .66f + .13f * sinf(clock * .032f) : fade;
    if (pulse > 0) {
        glow(x, y - 22, 124, 115, alpha(color, 213 * pulse));
        for (int j = -2; j <= 2; ++j) {
            float a = x + j * 11, wobble = sinf(clock * .029f + j * 13 + lane) * 9;
            float h = (154 - abs(j) * 38 + 12 * cosf(clock * .041f + j * 5)) * pulse;
            glow(a + wobble * .45f, y - .42f * h, 45, 1.3f * h, alpha(fire, 202 * pulse));
            poly({{a - 14, y},
                  {a - 8 + wobble, y - h * .53f},
                  {a - wobble, y - h},
                  {a + 12, y - h * .28f},
                  {a + 14, y}},
                 alpha(fire, 176 * pulse));
            poly({{a - 7, y}, {a + wobble, y - h * .65f}, {a + 9, y}}, alpha(core, 240 * pulse));
        }
        glow(x, y - 7, 82, 46, alpha(white, 255 * pulse));
    }
    if (fade <= 0)
        return;
    for (int j = 0; j < 18; ++j) {
        float a = (j * .618034f + lane * .2f) * tau;
        float vx = cosf(a) * (49 + (j * 43) % 70), vy = 105 + (j * 67) % 206;
        float px = x + vx * u, py = y - vy * u + u * u * 143;
        stroke(px, py, px - vx * .045f, py + (vy - 286 * u) * .047f, 2.5f,
               alpha(j % 2 ? core : white, 245 * fade));
        glow(px, py, 9, 12, alpha(fire, 208 * fade));
    }
    for (int i = 0; i < 20; i++) {
        float a = i * tau / 20, b = (i + 1) * tau / 20, r = 31 + u * 83;
        stroke(x + r * cosf(a), y + .33f * r * sinf(a), x + r * cosf(b), y + .33f * r * sinf(b),
               4 * fade + .5f, alpha(core, 217 * fade));
    }
}
void discharge(float x1, float y1, float x2, float y2, int clock, int seed) {
    float x = x1, y = y1;
    for (int n = 1; n <= 21; ++n) {
        float u = n / 21.f;
        float px =
            x1 + (x2 - x1) * u + sin((clock / 65 + seed * 23 + n * 143) * 1.73f) * 16 * sinf(u * 3.14159f);
        float py = y1 + (y2 - y1) * u;
        stroke(x, y, px, py, 10, alpha(cyan, 83));
        stroke(x, y, px, py, 2.3f, alpha(white, 232));
        x = px;
        y = py;
    }
}
} // namespace fx
