#include "base.h"
#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using battle::Arrangement;
using battle::Command;
using battle::Defense;
using battle::Duel;
using battle::Outcome;
using battle::Power;
using battle::Side;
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

void arm(Match &match, int base) {
    const int at = base + Duel::armAt + 500;
    match.enqueue(at, Command::Next);
    match.enqueue(at, Command::Next);
    match.enqueue(at, Command::Arm);
}

// One known replay for each outcome at every difficulty. The first five
// rows cover round two of either arrangement, the next five round four.
struct Seeds {
    int blocked, returned, played, omitted;
};
constexpr Seeds seeds[]{{0, 2, 2019, 21},   {2019, 3, 31, 151},  {2019, 0, 61, 31}, {2019, 0, 70, 101},
                        {2, 2019, 30, 523}, {1, 0, 2019, 48},    {1, 2019, 3, 328}, {2019, 5, 4, 254},
                        {2, 2019, 38, 713}, {4, 2019, 117, 1268}};
enum class Play { Block, JoHits, JoMisses, Perfect, Early, Late, TooEarly, TooLate, Skip, Knockout };

auto track(const Session &s) {
    return std::array{s.score, s.hits, s.perfect, s.assisted, s.broken, s.power};
}

void scenario(const Chart &notes, int level, Arrangement version, int round, Play mode, int frame) {
    const auto &bank = seeds[round / 2 * rhythm::levels + level];
    const int seed = mode == Play::Block      ? bank.blocked
                     : mode == Play::JoHits   ? bank.played
                     : mode == Play::JoMisses ? bank.omitted
                                              : bank.returned;
    const auto plan = battle::planVariation(notes, level, round, version).value();
    const Note extra = plan.extra();
    Session human;
    human.reset(notes, level, 0, false, true);
    Match match(human, 100, seed, false, version);
    check(match.extraAvailable() && !match.extraNote(player) && !match.extraNote(rival),
          "Opção ausente na passagem ou palhetada exibida antes do ataque");
    const int base = plan.start() - Duel::impactAt;
    arm(match, base);
    play(match, human, 0, plan.previewMs());
    match.step(plan.previewMs() - 1, {});
    auto view = match.duel.view(player);
    check(match.selected == Power::Difficulty && view.power == Power::Difficulty && view.charges == 1 &&
              view.target == rival && !match.extraNote(player) && !match.extraNote(rival),
          "Seleção, consumo de carga ou alvo durante a defesa");
    match.step(plan.previewMs(), {});
    view = match.duel.view(player);
    const bool jo = mode == Play::JoHits || mode == Play::JoMisses;
    const bool block = mode == Play::Block;
    const Side target = block ? Side::None : jo ? rival : player;
    check(view.defense == (block ? Defense::Block
                           : jo  ? Defense::None
                                 : Defense::Reverse) &&
              view.target == target && !match.extraNote(Side::None),
          "Defesa de Jô na prévia");
    if (!block)
        check(view.warning && view.startsAt - match.duel.time() == 4000 && view.endsAt == plan.endMs() &&
                  match.extraNote(target) == extra,
              "Faltou o aviso da palhetada extra");
    for (Side side : {player, rival})
        check(match.extraNote(side).has_value() == (side == target), "Nota extra no lado errado");

    play(match, human, plan.previewMs(), extra.t);
    match.step(extra.t - 250, {});
    check(!human.mistakes && !human.broken && match.result() == Outcome::Playing, "Erro anterior à variação");
    const int penalty = rhythm::rules[level].penalty;
    human.hp = mode == Play::Knockout ? penalty : 64; // expose the +2 even after a perfect run
    const Session &other = match.opponent();
    const int hp[] = {human.hp, other.hp};
    const int misses[] = {human.mistakes, other.mistakes};
    const int combo[] = {human.combo, other.combo};
    const int best[] = {human.best, other.best};
    const int attacks[] = {match.attacks(player), match.attacks(rival)};
    const int perfect[] = {match.perfectAttacks(player), match.perfectAttacks(rival)};
    const auto humanStats = track(human), joStats = track(other);
    Keys pressed{};
    pressed[extra.l] = true;
    match.pause();
    match.step(extra.t + 5000, pressed);
    check(match.duel.time() == extra.t - 250 && match.extraNote(target).has_value() == !block &&
              human.hp == hp[0] && other.hp == hp[1],
          "A pausa avançou a palhetada");
    match.resume();

    const bool hit =
        mode == Play::Perfect || mode == Play::Early || mode == Play::Late || mode == Play::JoHits;
    bool clean = mode == Play::Perfect;
    const int window = (jo ? other : human).window();
    const int expiry = extra.t + window + 1;
    int press = -1;
    if (jo) {
        battle::Opponent original(notes, level, seed);
        auto replay = battle::planVariationReplay(plan, original, seed).value();
        check((replay.state == battle::VariationPlay::Played) == hit, "Perfil de Jô inesperado");
        press = replay.press;
        clean = hit && std::abs(press - extra.t) <= rhythm::rules[level].perfect;
    } else if (mode == Play::Perfect)
        press = extra.t;
    else if (mode == Play::Early || mode == Play::TooEarly)
        press = extra.t - window - int(mode == Play::TooEarly);
    else if (mode == Play::Late || mode == Play::TooLate)
        press = extra.t + window + int(mode == Play::TooLate);
    const int due = hit ? std::max(press, extra.t) : expiry;
    Keys physical{};
    auto advance = [&](int until, Keys final) {
        for (int t = match.duel.time() + frame; t < until; t += frame)
            match.step(t, physical);
        match.step(until, final);
        physical = final;
    };
    if (!jo && press >= 0 && press < due)
        advance(press, pressed);
    if (frame == 5 && !block) {
        advance(due - 1, physical);
        check(!match.lastExtra(target) && match.extraNote(target) == extra && human.hp == hp[0] &&
                  other.hp == hp[1],
              "Julgamento da variação antes da hora");
    }
    if (!jo && press == due)
        advance(press, pressed);
    if (mode == Play::Perfect)
        match.enqueue(extra.t + 300, Command::Next); // held across a synthetic cut
    advance(extra.t + 350, physical);
    check(!match.extraNote(player) && !match.extraNote(rival), "Palhetada já julgada ainda visível");
    for (Side side : {player, rival}) {
        const int i = int(side);
        const bool earned = target == side && hit;
        const int change = target != side ? 0 : hit ? 2 : -penalty;
        const Session &s = side == player ? human : other;
        auto seen = match.lastExtra(side);
        check(seen.has_value() == (side == target), "Resultado da variação no lado errado");
        if (seen) {
            using enum rhythm::Judgement;
            auto grade = !hit ? Passed : clean ? Perfect : jo ? Good : Assisted;
            check(seen->result == grade && seen->stamp == extra.t && seen->at == (hit ? press : expiry) &&
                      seen->resolvedAt() == due,
                  "Horário ou precisão do último julgamento");
        }
        const int expectedCombo = side == target && !hit ? 0 : combo[i] + earned;
        check(s.combo == expectedCombo && s.best == std::max(best[i], expectedCombo) &&
                  s.mistakes == misses[i] + int(side == target && !hit),
              "Sequência ou erros em duplicidade");
        check((s.attack[extra.l] == due) == earned && (s.flash[extra.l] == due) == earned,
              "Efeito de ataque no instante ou lado errado");
        const int energy = s.hp;
        check(energy == std::min(100, hp[i] + change) && match.attacks(side) == attacks[i] + earned &&
                  match.perfectAttacks(side) == perfect[i] + int(earned && clean),
              "Energia, acertos ou perfeitos incorretos na variação");
    }
    check(track(human) == humanStats && track(other) == joStats && human.notes == notes &&
              other.notes == notes,
          "A variação mudou o mapa ou os pontos da faixa");
    if (mode == Play::Knockout) {
        check(human.failed && match.result() == Outcome::Loss && !match.extraAvailable() &&
                  match.duel.time() == expiry,
              "Falha não encerrou na expiração da nota");
        return;
    }
    auto last = match.lastExtra(target);
    advance(extra.t + 360, {});
    play(match, human, extra.t + 361, base + Duel::replyEnd);
    match.step(base + Duel::replyEnd, {});
    check(human.mistakes == int(target == player && !hit) && !human.broken &&
              match.result() == Outcome::Playing && match.lastExtra(target) == last,
          "O suplemento interferiu na resposta da faixa");
}

void editedCall(Chart score, int level, Arrangement version, int round) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const auto added = battle::planVariation(score, level, round, version)->extra();
    score.insert(std::lower_bound(score.begin(), score.end(), added), added);
    battle::checkRehearsalChart(score, level, version);
    Session human;
    human.reset(battle::roundChart(score, version), level);
    Match match(human, 100, 2019, false, version);
    if (round == 3) {
        match.enqueue(1, Command::Next);
        match.enqueue(1, Command::Next);
        play(match, human, 0, 80000);
        check(match.extraAvailable() && match.selected == Power::Difficulty, "A edição travou a rodada 2");
        match.step(80000, {});
        check(match.selected == Power::Shake, "A rodada 4 herdou uma opção indisponível");
    }
    check(!match.extraAvailable(), "O mapa já contém a palhetada extra");
    play(match, human, round == 3 ? 80000 : 0, base + Duel::armAt);
    const int at = base + Duel::armAt;
    match.enqueue(at, Command::Next);
    match.enqueue(at, Command::Next);
    match.step(at, {});
    check(match.selected == Power::Invert, "Avanço até uma opção indisponível");
    match.enqueue(at, Command::Previous);
    match.step(at, {});
    check(match.selected == Power::Riff, "Retorno até uma opção indisponível");
    match.selected = Power::Difficulty;
    match.enqueue(at, Command::Arm);
    match.step(at, {});
    const auto view = match.duel.view(player);
    check(view.charges == 2 && view.power == Power::None, "Cobrança sem chamada compatível");
    play(match, human, at, base + Duel::replyEnd);
    check(!human.mistakes && !match.extraNote(player) && !match.extraNote(rival),
          "A edição válida impediu tocar a faixa original");
}

void bothCalls(const Chart &notes) {
    Session human;
    human.reset(notes, 4);
    Match match(human, 100, 2019, false, Arrangement::Stage);
    arm(match, 48000);
    match.enqueue(120500, Command::Arm);
    int from = 0;
    for (int base : {48000, 112000}) {
        play(match, human, from, base + 19500);
        const auto extra = match.extraNote(player);
        check(extra && extra->t == base + 19500, "Devolução do Insano ausente");
        match.step(extra->t - 10, {});
        Keys pick{};
        pick[extra->l] = true;
        match.step(extra->t, pick);
        from = extra->t + 1;
    }
    play(match, human, from, match.duel.end());
    match.step(152000, {});
    check(!match.extraAvailable() && !match.extraNote(player) && !match.extraNote(rival) &&
              match.result() != Outcome::Playing && !human.mistakes &&
              match.lastExtra(player)->stamp == 131500,
          "Estado residual no fim da quarta rodada");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        for (int level = 0; level < rhythm::levels; ++level) {
            const Chart score = song.load(level, true);
            battle::checkRehearsalChart(score, level, version);
            const Chart notes = battle::roundChart(score, version);
            for (int round = 1; round < Duel::rounds(version); round += 2) {
                editedCall(score, level, version, round);
                for (auto mode : {Play::Block, Play::JoHits, Play::JoMisses, Play::Perfect, Play::Early,
                                  Play::Late, Play::TooEarly, Play::TooLate, Play::Skip, Play::Knockout})
                    for (int frame : {5, 311})
                        scenario(notes, level, version, round, mode, frame);
                std::cout << diffName[level] << " R" << round + 1 << " OK\n";
            }
            if (level == 4 && version == Arrangement::Stage)
                bothCalls(notes);
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
