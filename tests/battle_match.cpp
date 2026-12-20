#include "base.h"
#include "../src/battle/match.h"
#include <iostream>

namespace {
using battle::Command;
using battle::Defense;
using battle::Outcome;
using battle::Phase;
using battle::Power;
using battle::Side;
using rhythm::Session;
using Match = battle::Match<Session>;
constexpr Side player = Side::Player, rival = Side::Rival;
constexpr std::uint32_t rehearsalSeed = 2019;

// Re-play the grid itself. Read the physical buttons at each attack so a
// reversed inversion in round two is also played with the proper fingering.
void play(Match &match, const Session &human, int begin, int end) {
    auto it = std::lower_bound(human.notes.begin(), human.notes.end(), Note{begin, 0, 0});
    while (it != human.notes.end() && it->t < end) {
        const int t = it->t;
        if (t - 20 >= match.duel.time())
            match.step(t - 20, {});
        rhythm::Keys keys{};
        do {
            keys[human.button(it->l, t)] = true;
            ++it;
        } while (it != human.notes.end() && it->t == t);
        match.step(t, keys);
        check(human.events.empty() && match.opponent().events.empty(), "Eventos sem consumir");
    }
}

void loss(Session &human, const Chart &notes, int level) {
    human.reset(notes, level);
    Match match(human, 100, rehearsalSeed);
    // Stay outside the early window of the first scored attack.
    match.step(15750, {});
    check(human.hp == 55 && match.opponent().hp == 55 && !human.failed, "A passagem alterou a energia");
    for (int t = 16000; t < 80000 && match.result() == Outcome::Playing; t += 311)
        match.step(t, {});
    const auto at = match.duel.time();
    const auto failed = match.duel.view(player);
    check(at < 80000 && human.failed && failed.phase == Phase::Failed && failed.failed == player &&
              match.result() == Outcome::Loss,
          "Derrota antecipada sem resultado");
    const auto power = match.selected;
    const int hits = match.opponent().hits;
    match.enqueue(at, Command::Previous);
    match.enqueue(at, Command::Arm);
    match.step(80000, {true});
    check(match.selected == power && match.duel.time() == at && match.duel.view(player) == failed &&
              match.result() == Outcome::Loss && match.opponent().hits == hits,
          "A partida continuou depois da derrota");
}

void pauseBeforeAttack(Match &match, const Session &human) {
    match.step(23950, {});
    match.enqueue(24000, Command::Next);
    match.pause();
    const auto before = match.duel.view(player);
    const int hp = human.hp, playerHits = human.hits, rivalHits = match.opponent().hits;
    match.enqueue(24000, Command::Next);
    match.step(62000, {true});
    check(before.paused && before == match.duel.view(player) && match.duel.time() == 23950 &&
              human.hp == hp && human.hits == playerHits && match.opponent().hits == rivalHits,
          "A pausa avançou o duelo");
    match.resume();
    match.step(24000, {});
    check(match.duel.time() == 24000 && !match.duel.view(player).paused && match.selected == Power::Shake,
          "Comando antigo reapareceu na retomada");
}

void verifyButtons(const Match &match, const Session &human, int start, bool inverted) {
    for (int t : {start - 1, start, start + 3999, start + 4000}) {
        const auto layout = match.duel.mapping(player, t);
        const bool active = inverted && t >= start && t < start + 4000;
        check(layout.inverted == active, "Duração da inversão");
        for (int lane = 0; lane < human.lanes; ++lane) {
            const int physical = active ? human.lanes - 1 - lane : lane;
            check(human.button(lane, t) == physical && layout.button[lane] == physical,
                  "Botão divergente entre a pista e o julgamento");
        }
    }
}

void rematch(Session &human, const Chart &notes, int level, bool defend) {
    human.reset(notes, level);
    Match match(human, 100, rehearsalSeed);
    check(!human.failed && human.hp == 55 && !human.hits && !human.mistakes && !human.combo &&
              !match.opponent().hits && match.result() == Outcome::Playing && !match.duel.time() &&
              !match.duel.view(player).charges && match.selected == Power::Shake,
          "A revanche herdou estado da partida anterior");
    play(match, human, 0, 24000);
    pauseBeforeAttack(match, human);
    const auto attack = match.duel.view(player);
    check(attack.power == Power::Invert && attack.target == player && attack.warning && attack.charges == 2 &&
              match.duel.view(rival).charges == 1,
          "Jô não gastou uma das duas cargas aos 24 s");
    play(match, human, 24000, defend ? 30000 : 27500);
    match.step(30000, {});
    const auto preview = match.duel.view(player);
    check(preview.warning && preview.startsAt == 34000 && preview.target == (defend ? rival : player) &&
              preview.defense == (defend ? Defense::Reverse : Defense::None),
          "Defesa ou alvo incorreto antes do impacto");
    verifyButtons(match, human, 34000, !defend);
    play(match, human, 30000, 34000);
    if (!defend) {
        const int hp = human.hp;
        match.step(34000 + human.window() + 1, {});
        check(hp - human.hp == (rules[level].penalty + 1) / 2 && human.mistakes == 4,
              "Falha invertida sem desconto na penalidade");
    }
    play(match, human, defend ? 34000 : 34001, 56000);
    match.step(55999, {});
    // A stale arm must not spend the first-round reserve. One charge is
    // consumed at the new boundary, even when the button bounces.
    match.enqueue(55999, Command::Arm);
    match.enqueue(56000, defend ? Command::Previous : Command::Next);
    match.enqueue(56000, Command::Arm);
    match.enqueue(56000, Command::Arm);
    match.step(56000, {});
    const auto armed = match.duel.view(player);
    check(armed.target == rival && armed.charges == 1 &&
              armed.power == (defend ? Power::Invert : Power::Riff),
          "Comando fora da janela ou cobrança duplicada");
    play(match, human, 56000, 62000);
    match.step(62000, {});
    constexpr Defense expected[]{Defense::None, Defense::Block, Defense::Block, Defense::Block,
                                 Defense::Reverse};
    check(match.duel.view(player).defense == expected[level], "Resposta de Jô divergente do replay");
    verifyButtons(match, human, 66000, defend && expected[level] == Defense::Reverse);
    play(match, human, 62000, 80000);
    match.step(82000, {}); // Tail of the recording is outside the duel.
    check(match.duel.time() == 80000 && match.duel.view(player).phase == Phase::Finished &&
              match.result() == Outcome::Win && !human.failed && !match.opponent().failed,
          "O duelo não encerrou com vitória aos 80 s");
    check(human.hits == int(notes.size()) - (defend ? 0 : 4) && !human.broken &&
              human.mistakes == (defend ? 0 : 4),
          "Ataque perdido ou repetido na revanche");
}

void finishByPerformance(const Chart &notes, int level, bool playToEnd) {
    Session human;
    human.reset(notes, level);
    Match match(human, 100, rehearsalSeed, false);
    battle::Opponent copy(notes, level, rehearsalSeed);
    // With automatic reversal off, the same performance blocks the attack.
    // Omitting the last two bars then loses on performance, without a knockout.
    for (const auto &input : copy.replay()) {
        if (!playToEnd && input.ms >= 75900)
            break;
        match.step(input.ms, input.keys);
    }
    match.step(80000, {});
    check(!human.failed && !match.opponent().failed && match.duel.view(player).phase == Phase::Finished,
          "A disputa por desempenho virou uma derrota antecipada");
    check(match.result() == (playToEnd ? Outcome::Tie : Outcome::Loss), "Desempate por desempenho incorreto");
}

void pauseAtLastArm(const Chart &notes, int level, bool onTime) {
    Session human;
    human.reset(notes, level);
    Match match(human, 100, rehearsalSeed);
    play(match, human, 0, 57999);
    match.enqueue(57999, Command::Previous);
    // The host drains the last pending selection before freezing the clock.
    match.step(57999, {});
    const auto ready = match.duel.view(player);
    check(ready.phase == Phase::Arm && ready.charges == 2 && match.selected == Power::Invert,
          "A última escolha antes da pausa não foi processada");
    match.pause();
    match.enqueue(57999, Command::Arm);
    match.step(60000, {});
    check(match.duel.time() == 57999 && match.duel.view(player).paused, "A janela expirou na pausa");
    match.resume();
    match.step(57999, {});
    check(match.duel.view(player) == ready && match.selected == Power::Invert,
          "A retomada gastou uma carga sem confirmação");
    if (!onTime) {
        match.enqueue(58000, Command::Arm);
        match.enqueue(58001, Command::Arm);
        match.step(58001, {});
        const auto late = match.duel.view(player);
        check(late.phase == Phase::Guard && late.power == Power::None && late.charges == 2,
              "A confirmação em 58 s ou depois gastou carga");
        return;
    }
    match.enqueue(57999, Command::Arm);
    match.step(57999, {});
    const auto armed = match.duel.view(player);
    check(armed.target == rival && armed.power == Power::Invert && armed.charges == 1,
          "A confirmação no último milissegundo falhou");
    if (level != 0)
        return;
    play(match, human, 58000, 62000);
    match.step(62000, {});
    const auto preview = match.duel.view(rival);
    const auto &jo = match.opponent();
    check(preview.target == rival && preview.defense == Defense::None && preview.warning &&
              jo.button(0, 65999) == 0 && jo.button(0, 66000) == 2 && jo.button(0, 69999) == 2 &&
              jo.button(0, 70000) == 0 && human.button(0, 68000) == 0,
          "A inversão do Fácil atingiu o lado errado");
    // Seed 2019 hits the middle lane at 67529, then presses the old left
    // button at 68092. The wrong button and expiry share one reduced penalty.
    play(match, human, 62000, 68000);
    match.step(67800, {});
    const int hp = jo.hp, misses = jo.mistakes;
    play(match, human, 68000, 68001);
    match.step(68000 + jo.window() + 1, {});
    check(jo.mistakes == misses + 1 && hp - jo.hp == (rules[level].penalty + 1) / 2 && !human.mistakes,
          "Jô não recebeu uma única penalidade reduzida na inversão");
}

void invertedEdges(Chart notes, int level, bool hitLate) {
    // The authored last note is 500 ms before the end. Add a single test
    // attack in memory to let its late window spill across the 38 s boundary.
    const Note extra{37900, 0, 0};
    notes.insert(std::lower_bound(notes.begin(), notes.end(), extra), extra);
    Session human;
    human.reset(notes, level, 0, false, true);
    Match match(human, 100, rehearsalSeed);
    play(match, human, 0, 27500);
    match.step(30000, {});
    play(match, human, 30000, 34000);
    match.step(33780, {});
    const auto first = std::lower_bound(notes.begin(), notes.end(), Note{34000, 0, 0});
    check(first != notes.end() && first->t == 34000, "Ataque inicial da inversão ausente");
    const int before = match.attacks(player), hits = human.hits;
    rhythm::Keys keys{};
    keys[human.lanes - 1 - first->l] = true;
    match.step(34000 - human.window(), keys);
    check(human.hits == hits + 1 && human.assisted == 1 && match.attacks(player) == before,
          "Entrada antecipada julgada pelo botão ou relógio errado");
    match.step(34000, {});
    check(match.attacks(player) == before + 1, "Ataque antecipado não foi consolidado");
    play(match, human, 34001, 37900);
    match.step(37800, {});
    const int prior = human.hits;
    if (hitLate) {
        rhythm::Keys late{};
        late[human.lanes - 1] = true;
        match.step(38010, late);
        check(human.hits == prior + 1 && human.mistakes == 3 && !match.duel.view(player).active,
              "A última nota perdeu a inversão ao sair da janela");
        match.step(38020, {});
        rhythm::Keys normal{};
        const auto reply = std::lower_bound(notes.begin(), notes.end(), Note{38000, 0, 0});
        check(reply != notes.end() && reply->t == 38000, "Resposta após a inversão ausente");
        normal[reply->l] = true;
        match.step(38030, normal);
        check(human.hits == prior + 2 && human.mistakes == 3, "A resposta herdou a inversão");
    } else {
        play(match, human, 38000, 38001);
        const int hp = human.hp;
        match.step(37900 + human.window() + 1, {});
        check(human.hits == prior + 1 && human.mistakes == 4 &&
                  hp - human.hp == (rules[level].penalty + 1) / 2,
              "Falha tardia cobrada sem o desconto da nota original");
    }
}

void originalSeed(const Chart &notes, int level) {
    Session human;
    human.reset(notes, level);
    Match match(human, 100, 2006);
    play(match, human, 0, 24000);
    match.step(24000, {});
    // This replay has only eight successes in twelve attempts on Easy,
    // without four in a row. An empty reserve must never arm automatically.
    const auto view = match.duel.view(rival);
    check(view.power == (level ? Power::Invert : Power::None) && view.charges == (level ? 1 : 0),
          "O replay antigo armou uma inversão sem carga");
}
void stageMatch(const Chart &score, int level, bool defend, bool lastFrame) {
    using battle::Arrangement;
    constexpr auto stageVersion = Arrangement::Stage;
    Session human;
    human.reset(score, level);
    bool rejected = false;
    try {
        Match uncut(human, 100, rehearsalSeed, true, stageVersion);
    } catch (const std::invalid_argument &) {
        rejected = true;
    }
    check(rejected, "A coda entrou no julgamento de quatro rodadas");
    human.reset(battle::roundChart(score, stageVersion), level);
    Match match(human, 100, rehearsalSeed, true, stageVersion);
    check(match.duel.end() == 144000 && match.opponent().notes.size() == human.notes.size(),
          "Duração incorreta ou coda de Jô não recortada");
    play(match, human, 0, 88000);
    match.step(88000, {});
    const auto call = match.duel.view(player);
    check(call.round == 3 && call.attacker == rival && call.target == player && call.power == Power::Riff,
          "Jô não lançou o desafio de riff na terceira rodada");
    play(match, human, 88000, 91500);
    if (defend)
        play(match, human, 91500, 94000);
    match.step(94000, {});
    const auto preview = match.duel.view(player);
    check(preview.warning && preview.startsAt == 98000 && preview.endsAt == 106000 &&
              preview.target == (defend ? rival : player) &&
              preview.defense == (defend ? Defense::Reverse : Defense::None),
          "Alvo incorreto da terceira rodada");
    play(match, human, 94000, 106000);
    match.step(106000, {});
    check(defend || match.duel.view(player).bonus == 4, "Resposta completa sem bônus de desempenho");
    play(match, human, 106000, 120000);
    match.step(120000, {});
    match.pause();
    match.step(144000, {});
    check(match.duel.time() == 120000 && match.result() == Outcome::Playing, "Pausa na rodada 4");
    match.resume();
    const int stamp = lastFrame ? 121999 : 122000;
    match.enqueue(120000, Command::Previous);
    match.enqueue(stamp, Command::Arm);
    play(match, human, 120000, 122000);
    match.step(122000, {});
    auto arm = match.duel.view(player);
    check(arm.round == 4 && arm.attacker == player && arm.power == (lastFrame ? Power::Invert : Power::None),
          "Fechamento da última janela de poder");
    play(match, human, 122000, 126000);
    match.step(126000, {});
    const auto target = match.duel.view(player).target;
    for (auto side : {player, rival}) {
        const Session &session = side == player ? human : match.opponent();
        check(session.button(0, 130000) == (side == target ? human.lanes - 1 : 0) &&
                  session.button(0, 134000) == 0,
              "Botões da quarta rodada");
    }
    play(match, human, 126000, 144000);
    match.step(143999, {});
    // Force a tied performance in half the scenarios, independently of
    // accuracy. Main-round perfects must not decide the coda.
    if (lastFrame)
        human.hp = match.opponent().hp;
    const auto expected = human.hp == match.opponent().hp ? Outcome::Tie : Outcome::Win;
    match.step(152000, {});
    const int attacks = match.attacks(player);
    check(match.duel.time() == 144000 && match.result() == expected &&
              human.mistakes == (defend ? 0 : 3),
          "Placar errado após a quarta rodada");
    match.step(152001, {true});
    check(match.attacks(player) == attacks && match.duel.time() == 144000 && !match.duel.view(player).active,
          "Uma entrada da coda alterou o placar");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        for (int level = 0; level < rhythm::levels; ++level) {
            const Chart notes = song.load(level);
            Session human;
            if (argc == 2 && std::string_view(argv[1]) == "--long") {
                for (bool defend : {false, true})
                    for (bool lastFrame : {false, true})
                        stageMatch(notes, level, defend, lastFrame);
                std::cout << diffName[level] << " 4 x 4 OK\n";
                continue;
            }
            originalSeed(notes, level);
            loss(human, notes, level);
            for (bool onTime : {false, true})
                pauseAtLastArm(notes, level, onTime);
            for (bool hitLate : {false, true})
                invertedEdges(notes, level, hitLate);
            for (bool playToEnd : {false, true})
                finishByPerformance(notes, level, playToEnd);
            for (bool defend : {false, true})
                rematch(human, notes, level, defend);
            std::cout << diffName[level] << " " << notes.size() << " OK\n";
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << "\n";
        return 1;
    }
}
