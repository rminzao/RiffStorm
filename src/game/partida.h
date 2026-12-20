#pragma once
#include "palco.h"
#include "stage_fx.h"
#include "../rhythm/session.h"
#include "../rhythm/segment.h"

// SDL owns the input snapshot, colours and sound. The portable session only judges timed events.
struct Round : rhythm::Session {
    string msg;
    C tint = white;

    void reset(Chart c, int difficulty, int speed = 0, bool training = false, bool assist = false) {
        rhythm::Session::reset(move(c), difficulty, speed, training, assist);
        msg.clear();
        tint = white;
        for (int l = 0; l < 5; ++l)
            held[l] = down(l);
    }

    void activate(int t) {
        if (rhythm::Session::activate(t))
            sound.cheer();
    }

    void step(int t, array<bool, 5> keys) {
        const auto result = rhythm::Session::step(t, keys);
        if (result.warning)
            sound.boo();
        using enum rhythm::Judgement;
        switch (result.last) {
        case Idle:
            return;
        case Perfect:
            tint = yellow;
            msg = "PERFEITO!";
            break;
        case Good:
            tint = cyan;
            msg = "BOA!";
            break;
        case Assisted:
            tint = paint[0];
            msg = "QUASE!";
            break;
        case Wrong:
        case Dropped:
        case Passed:
            tint = red;
            msg = result.last == Wrong ? "FORA DO TEMPO" : result.last == Dropped ? "SEGURE!" : "PASSOU";
            sound.mistake(result.last == Wrong ? 0 : result.last == Dropped ? 1 : 2);
            return;
        }
        sound.hit(result.milestone ? result.milestone : combo);
    }
} game;
int introTarget() {
    return game.notes.front().t - max(2000, game.horizon());
}
bool canSkipIntro(int t) {
    return !game.practice && !game.notes.empty() && game.notes.front().t > 8000 && t < introTarget() - 250;
}
#include "../ui/highway.h"
