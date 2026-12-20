#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::ChargeRefund;
using battle::Command;
using battle::Defense;
using battle::Duel;
using battle::Outcome;
using battle::Power;
using battle::Side;
using battle::StealStatus;
using battle::StringCue;
using battle::TransferResult;
using rhythm::Keys;
using rhythm::Session;
using Match = battle::Match<Session>;
constexpr Side player = Side::Player, rival = Side::Rival;

// Play every real group on its beat, including both hands of a chord.
void play(Match &match, const Session &human, int begin, int end) {
    auto it = std::lower_bound(human.notes.begin(), human.notes.end(), Note{begin, 0, 0});
    while (it != human.notes.end() && it->t < end) {
        const int t = it->t;
        if (t - 20 >= match.duel.time())
            match.step(t - 20, {});
        Keys keys{};
        do {
            keys[human.button(it->l, t)] = true;
            ++it;
        } while (it != human.notes.end() && it->t == t);
        match.step(t, keys);
    }
}

// Round-two seeds, followed by round four. Resolve the real defence,
// including the 2019 Insano reversal in both arrangements.
struct Seeds {
    int block, reverse, direct;
};
constexpr Seeds seeds[]{{0, 2, 2019}, {2019, 3, 31}, {2019, 0, 61}, {2019, 0, 70}, {2, 2019, 30},
                        {1, 0, 2019}, {1, 2019, 3},  {2019, 5, 4},  {2, 2019, 38}, {4, 2019, 117}};

void selector(const Chart &notes, int level, Arrangement version, bool strings, bool enabled) {
    Session human;
    human.reset(notes, level);
    Match match(human, 100, 2019, false, version, strings, enabled);
    std::vector<Power> order{Power::Shake, Power::Riff};
    if (enabled)
        order.push_back(Power::Steal);
    order.push_back(Power::Difficulty);
    if (strings)
        order.push_back(Power::String);
    order.push_back(Power::Invert);
    check(match.stealAvailable() == enabled && match.selected == Power::Shake, "Seletor inicial");
    for (auto command : {Command::Next, Command::Previous})
        for (size_t i = 1; i <= order.size(); ++i) {
            match.enqueue(0, command);
            match.step(0, {});
            const auto j = command == Command::Next ? i % order.size() : order.size() - i;
            check(match.selected == order[j], "Sequência dos poderes");
        }
    if (!enabled) {
        play(match, human, 0, 56000);
        match.selected = Power::Steal;
        match.enqueue(56000, Command::Arm);
        match.step(56000, {});
        check(match.duel.view(player).charges == 2 && match.duel.view(player).power == Power::None &&
                  !match.stealPreview().canArm() && !match.lastSteal(),
              "Roubo sem autorização do host");
    }
}

// Earn actual charges on the authored chart. Two hits out of three
// earns zero, three out of four earns one, a complete phrase earns two.
void earn(Match &match, const Session &human, int round, int wanted) {
    play(match, human, 0, Duel::introMs);
    for (int r = 0; r <= round; ++r) {
        const int base = Duel::introMs + r * Duel::roundMs;
        const int period = r < round || wanted == 0 ? 3 : wanted == 1 ? 4 : 0;
        int i = 0;
        for (auto it = std::lower_bound(human.notes.begin(), human.notes.end(), Note{base, 0, 0});
             it != human.notes.end() && it->t < base + Duel::armAt;) {
            const int t = it->t;
            ++i;
            if (!period || i % period)
                play(match, human, t, t + 1);
            else
                match.step(t, {});
            while (it != human.notes.end() && it->t == t)
                ++it;
        }
        if (r < round)
            play(match, human, base + Duel::armAt, base + Duel::roundMs);
    }
    match.step(Duel::introMs + round * Duel::roundMs + Duel::armAt, {});
    check(match.result() == Outcome::Playing && match.duel.view(player).charges == wanted,
          "Frase de carga insuficiente para o teste");
}

void pause(Match &m) {
    const auto last = m.lastSteal();
    const int before = m.duel.time();
    m.pause();
    const auto view = m.duel.view(player);
    m.enqueue(before, Command::Arm);
    m.step(before + 18000, {});
    check(m.duel.time() == before && m.duel.view(player) == view && last == m.lastSteal() &&
              !m.stealPreview().canArm(),
          "Pausa consumiu o roubo");
    m.resume();
}

void scenario(const Chart &notes, int level, Arrangement version, int round, Defense defense, int charges,
              bool jump) {
    const auto &bank = seeds[round / 2 * rhythm::levels + level];
    const int seed = defense == Defense::None    ? bank.direct
                     : defense == Defense::Block ? bank.block
                                                 : bank.reverse;
    const int base = Duel::introMs + round * Duel::roundMs;
    const int arm = base + Duel::armAt, preview = base + Duel::previewAt, impact = base + Duel::impactAt;
    Session human;
    human.reset(notes, level);
    Match match(human, 100, seed, false, version, true, true);
    earn(match, human, round, charges);
    const auto forecast = match.stealPreview();
    check(match.duel.canReverse(rival) && !match.duel.canReverse(player) &&
              forecast.status == (charges ? StealStatus::Ready : StealStatus::NoCharge),
          "Consulta da política de devolução de Jô");
    pause(match);
    const int at = jump ? base + Duel::guardAt - 1 : arm + 500;
    match.enqueue(at, Command::Next);
    match.enqueue(at, Command::Next);
    match.enqueue(at, Command::Arm);
    match.enqueue(at, Command::Arm);
    play(match, human, arm, preview);
    match.step(preview - 1, {});
    const auto pending = match.duel.view(player);
    check(match.selected == Power::Steal && pending.charges == std::max(0, charges - 1) &&
              pending.power == (charges ? Power::Steal : Power::None) && !match.lastSteal(),
          "Custo, disparo duplicado ou resolução antes da defesa");
    if (!charges) {
        play(match, human, preview, impact + 500);
        check(!match.lastSteal() && match.duel.view(player).charges == 0, "Roubo sem carga");
        return;
    }
    match.step(preview, {});
    const auto notice = match.duel.view(player);
    check(notice.defense == defense && notice.warning == (defense != Defense::Block),
          "Defesa ou aviso divergente");
    if (notice.warning)
        check(notice.startsAt - match.duel.time() == 4000 &&
                  notice.target == (defense == Defense::Reverse ? player : rival),
              "Alvo ou antecipação do aviso");
    const auto predicted = defense == Defense::None    ? forecast.direct
                           : defense == Defense::Block ? forecast.block
                                                       : forecast.reverse;
    check(predicted && predicted->before.total[0] == notice.charges &&
              predicted->before.total[1] == match.duel.view(rival).charges,
          "Saldos anteriores ao impacto");
    play(match, human, preview, impact);
    match.step(impact - 40, {});
    auto note = std::lower_bound(notes.begin(), notes.end(), Note{impact, 0, 0});
    check(note != notes.end() && note->t == impact, "Primeira palhetada da chamada");
    Keys keys{};
    keys[note->l] = true;
    match.step(impact - 20, keys);
    match.step(impact - 1, keys);
    check(!match.lastSteal(), "Transferência adiantada por uma nota antecipada");
    const auto stats =
        std::array{human.hp, human.score, human.power, human.hits, human.combo, human.mistakes};
    pause(match);
    const int resolved = impact + (jump ? 311 : 0);
    match.step(resolved, keys);
    check(match.lastSteal() == predicted && match.duel.lastSteal() == predicted &&
              predicted->after.total[0] == match.duel.view(player).charges &&
              predicted->after.total[1] == match.duel.view(rival).charges &&
              match.duel.view(player).power == Power::None && !match.duel.view(rival).active,
          "Recibo ou saldo no impacto divergiu da previsão");
    check(stats == std::array{human.hp, human.score, human.power, human.hits, human.combo, human.mistakes} &&
              !match.extraNote(player) && match.stringEffect().view(player) == StringCue{},
          "O roubo interferiu na guitarra");
    if (defense == Defense::Reverse && charges == 1)
        check(predicted->result == TransferResult::NoFreeCharge &&
                  predicted->attackRefund == ChargeRefund::Returned &&
                  predicted->reverseRefund == ChargeRefund::Returned,
              "Cancelamento sem reembolso duplo");
    match.step(resolved, keys);
    match.step(resolved + 1, {});
    play(match, human, impact + 1, base + Duel::roundMs);
    match.step(base + Duel::roundMs, {});
    check(match.lastSteal() == predicted && match.duel.view(player).charges == predicted->after.total[0] &&
              match.duel.view(rival).charges == predicted->after.total[1] && human.notes == notes,
          "Recibo processado outra vez");
}

// A single advance crosses defence and impact. No hidden victim balance
// can appear between them or be borrowed from a later charge phrase.
void skip(Arrangement version, int round, int level, const Chart &notes) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const Side payer = round % 2 ? player : rival;
    Duel duel({level}, {level}, Duel::rounds(version));
    int prior = -1;
    for (const auto &n : notes) {
        if (n.t < base || n.t >= base + Duel::armAt || prior == n.t)
            continue;
        prior = n.t;
        check(duel.judge(payer, n.t, rhythm::Judgement::Good), "Frase do atacante");
    }
    duel.advance(base + Duel::armAt);
    const auto p = battle::previewSteal(duel, payer);
    check(p.direct && p.direct->result == TransferResult::NoFreeCharge && duel.attack(payer, Power::Steal),
          "Tentativa contra saldo vazio");
    duel.advance(duel.end() + 1);
    check(duel.lastSteal() == p.direct && duel.view(payer).charges == 2 &&
              duel.lastSteal()->at == base + Duel::impactAt,
          "Salto perdeu o custo ou o horário real");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        for (int level = 0; level < rhythm::levels; ++level) {
            const auto chart = song.load(level, true);
            battle::checkRehearsalChart(chart, level, version);
            const auto notes = battle::roundChart(chart, version);
            for (bool strings : {false, true})
                for (bool enabled : {false, true})
                    selector(notes, level, version, strings, enabled);
            for (int r = 0; r < Duel::rounds(version); ++r) {
                skip(version, r, level, notes);
                if (r % 2 == 0)
                    continue;
                scenario(notes, level, version, r, Defense::None, 0, true);
                for (int amount : {1, 2})
                    for (auto defense : {Defense::None, Defense::Block, Defense::Reverse})
                        for (bool jump : {false, true})
                            scenario(notes, level, version, r, defense, amount, jump);
                std::cout << diffName[level] << " R" << r + 1 << " OK\n";
            }
        }
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}