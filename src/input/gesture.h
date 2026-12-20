#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ds {
struct Motion {
    float roll = 0, pitch = 0, neutral = 0, speed = 0;
    bool armed = false, ready = false, raised = false;
    int calibrated = 0, held = 0;

    bool read(float x, float y, float z, float gx, float gz, int ms) {
        float g = std::sqrt(x * x + y * y + z * z);
        if (ms < 0 || ms > 160 || g < 6.f || g > 14.f) {
            held = 0;
            return false;
        }
        float a = std::atan2(-x, std::hypot(y, z)) * 57.29578f;
        float p = std::atan2(z, y) * 57.29578f;
        float dt = ms * .001f;
        float weight = std::exp(-dt / .07f);
        speed = std::hypot(gx, gz);
        if (!ready) {
            if (std::abs(a) > 25 || speed > 1.5f) {
                calibrated = 0;
                return false;
            }
            neutral = calibrated == 0 ? p : .85f * neutral + .15f * p;
            roll = a;
            pitch = neutral;
            calibrated += ms;
            if (calibrated >= 330)
                ready = armed = true;
            return false;
        }
        roll = weight * (roll - gz * dt * 57.29578f) + (1 - weight) * a;
        pitch = weight * (pitch + gx * dt * 57.29578f) + (1 - weight) * p;
        if (std::abs(roll) < 15)
            armed = true;
        if (armed && roll >= 45)
            held += ms;
        else
            held = 0;
        if (held < 150)
            return false;
        armed = false;
        held = 0;
        return true;
    }
    float bend() const {
        if (!ready)
            return 0;
        float delta = pitch - neutral;
        return std::copysign(std::clamp((std::abs(delta) - 6) / 24, 0.f, 1.f), delta);
    }
};

struct Show {
    int points = 0, last = -5000, tiltTime = 0;
    bool moving = false;
    bool update(int t, int ms, bool lifted, float speed, bool sustaining, float bend, int recentHit,
                int beatMs, bool voice) {
        bool swing = speed > 2.2f && !moving;
        if (speed > 2.2f)
            moving = true;
        if (speed < .85f)
            moving = false;
        tiltTime = sustaining && std::abs(bend) > .34f ? tiltTime + ms : 0;
        if (t < 0 || t - last < 950 || recentHit < 0 || t - recentHit > 620)
            return false;
        bool rhythmic = swing && (t - recentHit < 175 || std::abs(t - recentHit - beatMs) < 115);
        if (!(lifted || voice || rhythmic || tiltTime >= 260))
            return false;
        points += lifted ? 250 : voice ? 200 : 125;
        last = t;
        tiltTime = 0;
        return true;
    }
};

inline float heartbeat(int t, int hp) {
    if (hp > 22 || hp <= 0 || t < 0)
        return 0;
    int phase = t % (405 + hp * 13);
    return phase < 58 ? 1.f : (phase > 115 && phase < 164 ? .54f : 0.f);
}
} // namespace ds
