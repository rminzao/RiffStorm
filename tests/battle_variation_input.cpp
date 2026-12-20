#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/battle/variation_input.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Duel;
using battle::Opponent;
using battle::Side;
using battle::Variation;
using battle::VariationHit;
using battle::VariationInput;
using rhythm::Keys;
using rhythm::Session;
using Grade = rhythm::Judgement;
using Tape = std::vector<Opponent::Transition>;

Keys press(int button) {
    Keys keys{};
    keys[button] = true;
    return keys;
}

void route(VariationInput &input, Session &base, int ms, const Keys &keys) {
    check(input.step(ms, keys), "Relógio da variação");
    base.step(ms, input.baseKeys());
}

void limits(const Variation &plan, int level, bool assist) {
    const auto extra = plan.extra();
    const auto key = press(extra.l);
    const int t = extra.t, window = rhythm::hitWindow(level, assist);
    for (int gap : {-window - 1, -window, 0, window, window + 1}) {
        Session base;
        base.reset({{t - 500, 0, 0}}, level, 0, true, assist);
        base.step(t - 500, press(0));
        base.step(t - 450, {});
        VariationInput input(plan, Side::Player, base);
        route(input, base, t + gap, key);
        if (gap < 0) {
            check(!input.result() && !input.take(), "Antecipação saltou o relógio");
            input.pause();
            check(!input.step(t + 1000, {}) && input.time() == t + gap && input.awaitingRelease(),
                  "A pausa soltou o controle");
            input.resume();
            route(input, base, t, key);
        }
        route(input, base, t + window + 1, key);
        const auto hit = input.take();
        const bool missed = std::abs(gap) > window;
        const auto expected = missed     ? Grade::Passed
                              : gap == 0 ? Grade::Perfect
                              : assist   ? Grade::Assisted
                                         : Grade::Good;
        check(hit && hit->target == Side::Player && hit->stamp == t && hit->result == expected &&
                  hit->at == (missed ? t + window + 1 : t + gap) &&
                  hit->resolvedAt() == std::max(t, hit->at) &&
                  hit->penalty == (missed ? rules[level].penalty : 0),
              "Instante, ajuda ou custo incorreto na margem");
        check(!input.step(t - 1, {}) && !input.take() && input.result() == hit && base.hits == 1 &&
                  !base.mistakes,
              "Dupla contagem na sessão original");
    }
}

void ownership(const Variation &plan, int level) {
    const auto note = plan.extra();
    const auto key = press(note.l);
    const int t = note.t;
    Session base;
    // A competing attack of the same colour must be assigned to the original.
    base.reset({{t + 20, note.l, 0}}, level);
    VariationInput overlap(plan, Side::Rival, base);
    check(overlap.step(t, key) && overlap.baseKeys() == key && !base.hits && !base.mistakes,
          "A verificação da disputa alterou o mapa ativo");
    base.step(t, overlap.baseKeys());
    route(overlap, base, t + base.window() + 1, key);
    check(base.hits == 1 && !base.mistakes && overlap.result() && overlap.result()->target == Side::Rival &&
              overlap.result()->result == Grade::Passed,
          "A mesma transição acertou a nota original e a extra");

    // The original chord wins even beyond its nominal late window when
    // the first finger extended it. Only its own judge can decide that.
    const int other = (note.l + 1) % rules[level].lanes;
    Keys pair = key;
    pair[other] = true;
    Session chord;
    const int onset = t - rules[level].window - 30;
    chord.reset({{onset, note.l, 0}, {onset, other, 0}}, level);
    VariationInput grace(plan, Side::Player, chord);
    route(grace, chord, t - 40, press(other));
    route(grace, chord, t, pair);
    route(grace, chord, t + chord.window() + 1, {});
    check(chord.hits == 2 && !chord.mistakes && grace.result() && grace.result()->result == Grade::Passed,
          "A variação roubou o último dedo do acorde");

    Session unrelated;
    unrelated.reset({{t - 500, 0, 0}}, level);
    VariationInput mixed(plan, Side::Player, unrelated);
    route(mixed, unrelated, t - 500, press(0));
    route(mixed, unrelated, t - 450, {});
    route(mixed, unrelated, t, pair);
    check(mixed.baseKeys() == press(other) && unrelated.mistakes == 1 && mixed.result() &&
              mixed.result()->result == Grade::Perfect,
          "O botão adicional ocultou uma falha independente");

    Session held;
    held.reset({{plan.endMs(), note.l, 0}}, level);
    held.held = key;
    VariationInput grip(plan, Side::Player, held);
    route(grip, held, t, key);
    route(grip, held, t + held.window() + 1, key);
    check(grip.result() && grip.result()->result == Grade::Passed && !grip.awaitingRelease(),
          "Uma tecla já mantida virou acerto");

    // Repeated snapshots and a second physical press near the attack must
    // not reopen it, even when the button remains held into the response.
    Session repeated;
    repeated.reset({{t - 500, 0, 0}, {plan.endMs(), note.l, 0}}, level);
    VariationInput repeat(plan, Side::Player, repeated);
    route(repeat, repeated, t - 500, press(0));
    route(repeat, repeated, t - 460, {});
    route(repeat, repeated, t, key);
    route(repeat, repeated, t, key);
    route(repeat, repeated, t + 12, {});
    route(repeat, repeated, t + 20, key);
    route(repeat, repeated, plan.endMs(), key);
    check(repeat.awaitingRelease() && repeated.hits == 1 && !repeated.mistakes && repeat.take().has_value() &&
              !repeat.take(),
          "Repetição ou tecla presa reaproveitada");
    route(repeat, repeated, plan.endMs() + 10, {});
    route(repeat, repeated, plan.endMs() + 20, key);
    check(!repeat.awaitingRelease() && repeated.hits == 2 && !repeated.mistakes,
          "A resposta perdeu o primeiro toque");

    Session normal;
    normal.reset({note}, level);
    VariationInput blocked(plan, Side::Player, normal);
    check(blocked.block(plan.previewMs()), "Defesa não bloqueou o poder");
    route(blocked, normal, t, key);
    route(blocked, normal, plan.endMs(), {});
    check(normal.hits == 1 && !normal.mistakes && !blocked.result() && !blocked.awaitingRelease(),
          "Uma variação bloqueada assumiu a tecla da sessão");
    auto cancelled = plan;
    check(cancelled.block(cancelled.previewMs()), "Cancelamento na prévia");
    VariationInput bypass(cancelled, Side::Player, normal);
    check(bypass.step(t, key) && bypass.baseKeys() == key && !bypass.result(),
          "Uma prévia bloqueada alterou a entrada");

    Session idle;
    idle.reset({}, level);
    VariationInput silent(plan, Side::Player, idle);
    check(!silent.block(plan.start()) && silent.step(plan.endMs(), {}) && silent.result() &&
              silent.result()->at == t + idle.window() + 1 &&
              silent.result()->penalty == rules[level].penalty,
          "Erro inerte fora do prazo");
}

Tape playAll(const Chart &notes, Note extra) {
    Tape tape;
    for (std::size_t i = 0; i < notes.size();) {
        const int t = notes[i].t;
        Keys keys{};
        int release = t + 45;
        do {
            keys[notes[i].l] = true;
            release = std::max(release, t + notes[i].d);
            ++i;
        } while (i < notes.size() && notes[i].t == t);
        tape.push_back({t, keys});
        tape.push_back({release, {}});
    }
    tape.push_back({extra.t - 30, press(extra.l)});
    tape.push_back({extra.t + 20, {}});
    std::sort(tape.begin(), tape.end(), [](auto &a, auto &b) { return a.ms < b.ms; });
    return tape;
}

struct Summary {
    VariationHit hit;
    std::vector<rhythm::HitEvent> original;
    int hp, combo, score;
    bool operator==(const Summary &) const = default;
};

Summary replay(const Chart &notes, const Variation &plan, int level, int end, int period, Side target,
               const Tape &tape) {
    Session judge;
    judge.reset(notes, level, 0, true);
    judge.observe(true);
    VariationInput input(plan, target, judge);
    std::size_t next = 0;
    Keys held{};
    std::optional<VariationHit> result;
    for (int now = 0;; now = std::min(end, now + period)) {
        while (next < tape.size() && tape[next].ms <= now) {
            const auto &edge = tape[next++];
            held = edge.keys;
            route(input, judge, edge.ms, held);
        }
        route(input, judge, now, held);
        if (const auto event = input.take()) {
            check(!result && event->target == target && event->resolvedAt() <= now,
                  "Resultado antecipado, duplicado ou de outro músico");
            result = event;
        }
        if (now == end)
            break;
    }
    check(result && next == tape.size() && judge.notes == notes && !input.awaitingRelease(),
          "Fim da resposta incompleto");
    return {*result, judge.events, judge.hp, judge.combo, judge.score};
}

void maps(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    const int end = Duel::duration(version);
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto full = song.load(level, true);
        battle::checkRehearsalChart(full, level, version);
        const auto notes = battle::roundChart(full, version);
        Opponent jo(notes, level, 2019);
        const auto originalTape = jo.replay();
        jo.judge().practice = true;
        jo.judge().observe(true);
        check(jo.advance(end), "A fita original não terminou");
        for (int index = 0; index < Duel::rounds(version); ++index) {
            const auto selected = battle::planVariation(full, level, index, version);
            check(selected.has_value(), "Plano de palhetada indisponível");
            const auto &plan = *selected;
            for (bool assist : {false, true})
                limits(plan, level, assist);
            ownership(plan, level);

            const auto tape = playAll(notes, plan.extra());
            const auto a = replay(notes, plan, level, end, 5, Side::Player, tape);
            const auto b = replay(notes, plan, level, end, 311, Side::Player, tape);
            check(a == b && a.hit.result == (level == 4 ? Grade::Good : Grade::Perfect) &&
                      a.hit.at == plan.extra().t - 30 && !a.hit.penalty &&
                      a.original.size() == notes.size() && a.combo == int(notes.size()),
                  "O jogador mudou com a cadência ou sofreu cobrança indevida");
            const auto c = replay(notes, plan, level, end, 5, Side::Rival, jo.replay());
            const auto d = replay(notes, plan, level, end, 311, Side::Rival, jo.replay());
            check(c == d && c.hit.result == Grade::Passed && c.hit.penalty == rules[level].penalty &&
                      c.original == jo.music().events && c.score == jo.music().score &&
                      c.hp == jo.music().hp && c.combo == jo.music().combo && jo.replay() == originalTape,
                  "A fita de Jô foi modificada ou recebeu uma nota que não tocou");
        }
        std::cout << diffName[level] << " " << Duel::rounds(version) << " passagens OK\n";
    }
}
} // namespace

int main(int argc, char **argv) {
    try {
        check(argc == 1 || (argc == 2 && std::string(argv[1]) == "--long"), "Opção inválida");
        maps(argc == 2 ? Arrangement::Stage : Arrangement::Rehearsal);
        std::cout << "Variation input OK\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
