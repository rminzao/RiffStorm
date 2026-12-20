#include "../src/battle/improv_attempt.h"
#include <iostream>
#include <stdexcept>

namespace {
using namespace battle;
using J = rhythm::Judgement;
constexpr auto shortVersion = Arrangement::Rehearsal;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void incompatible(const rhythm::Chart &notes) {
    const auto supports = [](const rhythm::Chart &score) {
        return planImprov(score, 0, 0, shortVersion).has_value();
    };
    check(!supports({}) && !planImprov(notes, -1, 0, shortVersion) &&
              !planImprov(notes, 0, 2, shortVersion) && !planImprov(notes, 0, 0, Arrangement::Stage),
          "Mapa errado habilitou Improviso");
    for (int index : {0, 1, 2, 4, 5, 6, 7}) {
        auto copy = notes;
        copy.erase(copy.begin() + index);
        check(!supports(copy), "Faltou corte ou ataque da resposta");
    }
    for (int index : {4, 5, 6, 7}) {
        auto copy = notes;
        copy[index].technique = rhythm::Technique::Hammer;
        check(!supports(copy), "Ligado não previsto");
        copy[index] = notes[index];
        copy[index].d = 120;
        check(!supports(copy), "Cauda não prevista");
        copy[index] = notes[index];
        copy[index].l = 3;
        check(!supports(copy), "Botão ausente no Fácil");
    }
    auto edit = notes;
    edit[5].t = 38500;
    check(!supports(edit), "Aceitou a entrada de outra dificuldade");
    edit = notes;
    edit[3].t = 37700;
    check(!supports(edit), "Aceitou sobreposição na entrada");
    edit = notes;
    edit.insert(edit.begin() + 5, rhythm::Note{38000, 2, 0});
    check(!supports(edit), "Um acorde virou duas oportunidades");
}

void interruption(const ImprovWindow &p) {
    ImprovAttempt cut(p);
    const CutResolution receipt{p.defender, 26500, CutCost::Release};
    check(!cut.cut({p.owner, 26500, CutCost::Release}) && !cut.cut({p.defender, 26499, CutCost::Release}) &&
              !cut.cut({p.defender, p.cutExpiresAt, CutCost::Release}),
          "Corte impossível ou auto-interrupção");
    cut.pause();
    check(!cut.cut(receipt) && !cut.advance(p.endMs, 60) && cut.time() == p.armAt && cut.paused(),
          "A pausa avançou o relógio");
    cut.resume();
    check(cut.cut(receipt) && !cut.cut(receipt) && cut.state() == ImprovState::Interrupted &&
              !cut.advance(p.endMs, 60) && !cut.cancel(),
          "Corte não definitivo");
    ImprovAttempt spent(p);
    check(spent.cut({p.defender, p.cutExpiresAt, CutCost::Spend}) && !spent.cut(receipt) &&
              spent.state() == ImprovState::Active,
          "Uma falha de corte não pode interromper");
    check(spent.cancel() && !spent.cancel() && !spent.advance(p.endMs, 60) &&
              spent.state() == ImprovState::Cancelled,
          "Cancelamento reabriu a tentativa");
    ImprovAttempt late(p);
    check(!late.advance(p.previewAt, 55) && !late.cut(receipt), "Corte após fechamento da defesa");
}

void timing(const ImprovWindow &p) {
    ImprovAttempt attempt(p);
    const int first = p.notes.front().t;
    const GroupResult correct{p.owner, first, first, J::Perfect, false};
    const std::array batch{GroupResult{p.defender, first, first, J::Perfect, false},
                           GroupResult{p.owner, first, first - 1, J::Good, false},
                           GroupResult{p.owner, -1, first, J::Wrong, false}, correct, correct};
    check(!attempt.advance(first - 1, 60, batch) && !attempt.hits(), "Acerto antes do tempo");
    check(!attempt.advance(first, 60, batch) && !attempt.advance(first, 60, batch) && attempt.hits() == 1 &&
              attempt.results()[1] == J::Idle,
          "Duas leituras do mesmo ataque");
    attempt.pause();
    check(!attempt.advance(p.endMs, 60) && attempt.time() == first && !attempt.misses(), "Expirou em pausa");
    attempt.resume();
    const int expires = p.notes[1].t + p.window + 1;
    const std::array stale{GroupResult{p.owner, p.notes[1].t, expires, J::Good, false}};
    check(!attempt.advance(expires, 60, stale) && attempt.misses() == 1 &&
              attempt.results()[1] == J::Passed && !attempt.advance(first, 60) && attempt.time() == expires,
          "Prazo ou relógio inválido");
    check(!attempt.advance(p.endMs + 500, 60) && attempt.misses() == 3 &&
              attempt.state() == ImprovState::Closed,
          "A ausência de duas entradas não expirou");

    const std::array occupied{GroupResult{p.defender, first, first, J::Perfect, true}};
    ImprovAttempt riff(p);
    check(!riff.advance(first, 65, occupied) && riff.state() == ImprovState::Cancelled,
          "Sobreposição com o bônus do Desafio de riff");
}

void recovery(const ImprovWindow &p) {
    for (int hits = 0; hits <= 4; ++hits) {
        for (int hp : {0, 1, 55, 94, 98, 100}) {
            ImprovAttempt attempt(p);
            std::array<GroupResult, 4> batch{};
            for (int i = 0; i < 4; ++i) {
                const int t = p.notes[i].t;
                batch[i] = {p.owner, t, t, i < hits ? J::Perfect : J::Wrong, false};
            }
            check(!attempt.advance(p.endMs - 1, 55, batch), "Bônus antes do fim da frase");
            auto out = attempt.advance(p.endMs, hp);
            check(out.has_value() == (hp > 0 && hits >= 3) && !attempt.advance(p.endMs + 1, 55, batch) &&
                      attempt.state() == (hp > 0 ? ImprovState::Closed : ImprovState::Cancelled),
                  "Pagamento repetido ou ressurreição");
            if (out) {
                const int bonus = hits == 4 ? 10 : 6;
                check(*out == ImprovRecovery{p.owner, p.endMs, hits, bonus, std::min(bonus, 100 - hp)},
                      "Bônus não respeitou o teto");
            }
        }
    }
}
} // namespace

int main() {
    try {
        const rhythm::Chart notes{{26000, 0, 0}, {26500, 1, 0}, {27500, 2, 0}, {37500, 0, 0}, {38000, 0, 0},
                                  {39500, 1, 0}, {40000, 2, 0}, {41500, 0, 0}, {42000, 0, 0}};
        const auto p = planImprov(notes, 0, 0, shortVersion);
        check(p && p->owner == Side::Rival && p->defender == Side::Player, "Dono da recuperação");
        incompatible(notes);
        interruption(*p);
        timing(*p);
        recovery(*p);
        std::cout << "Improv attempt OK\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
