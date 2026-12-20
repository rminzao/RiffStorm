// Run the game's actual Round adapter, without opening a window or an audio device.
#include "partida.h"
#include "../src/battle/variation_input.h"
#include <iostream>

namespace {
using Grade = rhythm::Judgement;
using Keys = rhythm::Keys;
constexpr Keys first{true}, second{false, true}, both{true, true};
int checks = 0;

Round start(Chart notes, int level, bool assist) {
    Round r;
    // Bypass polling the controller. An empty snapshot is our initial state.
    static_cast<rhythm::Session &>(r).reset(std::move(notes), level, 0, false, assist);
    r.observe(true);
    return r;
}

void expect(const Round &r, Grade grade, const char *label, int effect = -1) {
    check(!r.events.empty() && r.events.back().result == grade && r.msg == label,
          string("Rótulo incorreto para ") + label + " em " + to_string(r.last) + " ms");
    if (effect >= 0)
        check(r.tint.r == red.r && r.tint.g == red.g && r.tint.b == red.b && sound.guitar.errorKind == effect,
              "O aviso mudou de cor ou de efeito");
    ++checks;
}

void labels(int level, bool assist) {
    const Chart single{{1000, 0, 0}};
    auto r = start(single, level, assist);
    r.step(1000, both);
    expect(r, Grade::Wrong, "ERROU!", 0);
    check(r.hits == 1 && r.perfect == 1 && r.mistakes == 1 && r.combo == 0,
          "Acerto com botão extra deve manter a nota e quebrar a sequência");
    r = start(single, level, assist);
    r.step(1000, second);
    expect(r, Grade::Wrong, "ERROU!", 0);
    r.step(1000 + r.window() + 1, {});
    check(r.mistakes == 1 && r.msg == "ERROU!" && r.last == 1000, "Penalidade repetida");

    r = start({{1000, 0, 0}, {3000, 0, 0}}, level, assist);
    r.step(1000, first);
    expect(r, Grade::Perfect, "PERFEITO!");
    r.step(1050, {});
    r.step(2000, second);
    expect(r, Grade::Wrong, "ERROU!", 0);
    check(r.events.back().note == -1, "O toque no silêncio ganhou um alvo");
    r.step(2050, {});
    r.step(3000 - r.window() - 1, first);
    expect(r, Grade::Wrong, "ERROU!", 0);
    r = start(single, level, assist);
    r.step(1000 + r.window() + 1, first);
    expect(r, Grade::Passed, "PASSOU", 2);
    check(r.mistakes == 1 && !r.hits, "Toque atrasado cobrado duas vezes");

    r = start({{1000, 0, 0}, {1000, 1, 0}}, level, assist);
    const int edge = 1000 + r.window();
    r.step(edge, first);
    if (assist)
        expect(r, Grade::Assisted, "QUASE!");
    else
        expect(r, Grade::Good, "BOA!");
    r.step(edge + rhythm::chordGraceMs, first);
    check(!r.mistakes && r.last == edge, "Acorde ainda pode ser completado");
    r.step(edge + rhythm::chordGraceMs + 1, first);
    expect(r, Grade::Passed, "PASSOU", 2);

    r = start({{1000, 0, 500}}, level, assist);
    r.step(1000, first);
    r.step(1424, {});
    expect(r, Grade::Dropped, "SEGURE!", 1);
    r = start({{1000, 0, 500}}, level, assist);
    r.step(1000 + r.window() + 1, {});
    expect(r, Grade::Passed, "PASSOU", 2);

    r = start(single, level, assist);
    r.mirror(1000, 2000, 1);
    r.step(1000, first);
    expect(r, Grade::Wrong, "ERROU!", 0);
    check(r.hp == 54, "Dano da inversão");
    Keys flipped{};
    flipped[r.button(0, 1000)] = true;
    r.step(1001, flipped);
    expect(r, Grade::Perfect, "PERFEITO!");

    const Chart phrase{{1000, 0, 0}, {1300, 1, 0, rhythm::Technique::Hammer},
                       {1600, 0, 0, rhythm::Technique::Pull}};
    for (bool correct : {false, true}) {
        r = start(phrase, level, assist);
        r.step(1000, first);
        r.step(1300, both);
        r.step(1600, correct ? first : second);
        if (correct) {
            expect(r, Grade::Perfect, "PERFEITO!");
            check(r.hits == 3 && !r.mistakes, "Ligado completo");
        } else {
            check(r.last == 1300 && !r.mistakes, "Soltura sem ataque inventou um erro");
            r.step(1600 + r.window() + 1, second);
            expect(r, Grade::Passed, "PASSOU", 2);
        }
    }
}

void extra(int level, bool assist) {
    const Chart call{{66000, 2, 0}, {level ? 66500 : 67500, 0, 0}, {68000, 1, 0}, {69500, 2, 0}};
    const auto plan = battle::planVariation(call, level, 1, battle::Arrangement::Rehearsal);
    check(plan.has_value(), "Chamada ausente");
    auto r = start(call, level, assist);
    battle::VariationInput input(*plan, battle::Side::Player, r);
    const int stamp = plan->extra().t;
    auto step = [&](int t, Keys pressed) {
        input.step(t, pressed);
        r.step(t, input.baseKeys());
    };
    for (auto note : call) {
        if (note.t >= stamp)
            break;
        Keys keys{};
        keys[note.l] = true;
        step(note.t, keys);
        step(note.t + 50, {});
    }
    step(stamp, both);
    const auto hit = input.result();
    check(hit && hit->result == Grade::Perfect && hit->resolvedAt() == r.last,
          "A extra e o botão a mais devem coincidir");
    // The separate extraFeedback in jogo.cpp only replaces strictly older labels.
    expect(r, Grade::Wrong, "ERROU!", 0);
}

void measure() {
    const auto dc = CreateCompatibleDC(nullptr);
    const auto font = CreateFontW(-64, 0, 0, 0, 400, TRUE, 0, 0, DEFAULT_CHARSET, 0, 0,
                                  ANTIALIASED_QUALITY, 0, L"Impact");
    const auto old = SelectObject(dc, font);
    check(dc && font && old, "Fonte do placar");
    for (auto label : {"ERROU!", "PASSOU", "SEGURE!", "PERFEITO!", "BOA!", "QUASE!"}) {
        const auto text = wide(label);
        SIZE size{};
        check(GetTextExtentPoint32W(dc, text.data(), int(text.size()), &size), "Medição do placar");
        // makeLabel renders at 2x. The highway centres this at (153,560) in a 278x54 box.
        for (double scale : {1., .8}) {
            const double w = (size.cx + 32) * .5 * scale, h = (size.cy + 4) * .5 * scale;
            check(w <= 256 * scale && h <= 54 * scale, "Texto do juiz excedeu a caixa");
            if (label == string("ERROU!"))
                cout << int(1600 * scale) << "px: " << w << " x " << h << '\n';
        }
    }
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
}
} // namespace

int main() {
    try {
        for (int level = 0; level < levels; ++level)
            for (bool assist : {false, true}) {
                labels(level, assist);
                extra(level, assist);
            }
        measure();
        check(!sound.id && !sound.playing && !SDL_WasInit(0), "Teste deve permanecer sem dispositivos");
        cout << checks << " judgements verified\n";
        return 0;
    } catch (const exception &error) {
        cerr << error.what() << '\n';
        return 1;
    }
}
