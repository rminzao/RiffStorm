#include "../src/battle/match.h"
#include "../src/battle/rehearsal_chart.h"
#include "base.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using rhythm::Keys;
using rhythm::Session;
constexpr uint32_t duelSeed = 2019;
using Game = Match<Session>;
static_assert(int(Power::Steal) == 6 && int(Power::Improv) == 7);

int lastFive(const Chart &notes, int at) {
    auto it = lower_bound(notes.begin(), notes.end(), Note{at, 0, 0});
    for (int i = 0; i < 5; ++i) {
        check(it != notes.begin(), "Frase curta");
        it = lower_bound(notes.begin(), it, Note{it[-1].t, 0, 0});
    }
    return it->t;
}

void choose(Game &match, int ms) {
    const int steps = 2 + int(match.stealAvailable()) + int(match.extraAvailable());
    for (int i = 0; i < steps; ++i)
        match.enqueue(ms, Command::Next);
    match.enqueue(ms, Command::Arm);
    match.enqueue(ms, Command::Arm);
}

void selector(const Chart &notes, int level, Arrangement version) {
    Session player;
    player.reset(notes, level);
    Game legacy(player, 100, duelSeed, false, version, true, true, true);
    check(!legacy.improvAvailable() && !legacy.improvAttempt() && !legacy.lastImprov(),
          "Improviso ligado por padrão");
    for (int i = 0; i < 2; ++i)
        legacy.enqueue(0, Command::Previous);
    legacy.step(0, {});
    check(legacy.selected == Power::String, "Corda mudou de comando");
    legacy.enqueue(1, Command::Previous);
    legacy.step(1, {});
    check(legacy.selected == Power::Difficulty, "A seleção antiga não pulou Improviso");

    Chart edited = notes;
    const int start = Duel::introMs + Duel::roundMs + Duel::impactEnd;
    lower_bound(edited.begin(), edited.end(), Note{start, 0, 0})->d = 120;
    Session changed;
    changed.reset(edited, level);
    Game unavailable(changed, 100, duelSeed, false, version, true, true, true, true);
    check(!unavailable.improvAvailable(), "Aceitou uma sustentação no lugar do improviso");
    for (int i = 0; i < 4; ++i)
        unavailable.enqueue(0, Command::Next);
    unavailable.step(0, {});
    check(unavailable.selected == Power::String, "Uma opção incompatível travou o seletor");
}

enum class Path { Cut, Four, Three, Two, Cap, Late, FailedCut, Knockout };
enum class End { Exact, Jump, Downbeat };

bool runPath(const Chart &notes, int level, Arrangement version, const ImprovWindow &plan, Path path,
             End ending, bool assist, uint32_t replay = duelSeed) {
    const int start = plan.armAt - Duel::armAt;
    const int first = plan.notes.front().t, impact = start + Duel::impactAt;
    const bool need = path != Path::Cut && path != Path::FailedCut && path != Path::Late;
    const int rest = lastFive(notes, plan.armAt);
    const int arm = path == Path::Late ? start + Duel::guardAt - 1 : plan.armAt;
    Session human, plain;
    human.reset(notes, level, 0, false, assist);
    plain.reset(notes, level, 0, false, assist);
    Game match(human, 100, replay, false, version, true, true, true, true);
    Game reference(plain, 100, replay, false, version, true, true, true);
    check(match.improvAvailable() && !match.improvAttempt(), "Oferta ou início incompatível");
    auto step = [&](int at, Keys keys = {}) {
        match.step(at, keys);
        reference.step(at, keys);
        check(match.duel.time() == at && human.events.empty() && match.opponent().events.empty(),
              "Relógio ou fila de julgamento");
    };
    auto play = [&](int from, int until) {
        auto it = lower_bound(notes.begin(), notes.end(), Note{from, 0, 0});
        while (it != notes.end() && it->t < until) {
            const int t = it->t;
            int release = t + 40;
            Keys keys{};
            do {
                keys[human.button(it->l, t)] = true;
                release = max(release, t + it->d);
                ++it;
            } while (it != notes.end() && it->t == t);
            if (need && t >= rest && t < plan.armAt)
                continue;
            if (t >= impact && t < first && path != Path::Cap && path != Path::Cut)
                continue;
            if ((path == Path::Three && t == plan.notes.back().t) ||
                (path == Path::Two && t >= plan.notes[2].t))
                continue;
            // Include both extreme input margins, still using the existing note.
            int shift = t == first ? -human.window() : t == plan.notes[2].t ? human.window() : 0;
            step(t + shift, keys);
            step(release + shift);
        }
    };
    play(0, arm);
    step(arm);
    const int charges = match.duel.view(Player).charges, rival = match.duel.view(Rival).charges;
    const int hpAtArm = human.hp;
    if (path == Path::FailedCut && !rival)
        return false;
    check(charges > 0 && (path != Path::Cut || hpAtArm == 100), "Armação ou leitura do teto incorreta");
    choose(match, arm);
    step(arm);
    const auto view = match.duel.view(Player);
    const auto *attempt = match.improvAttempt();
    check(attempt && match.selected == Power::Improv && view.charges == charges - 1 &&
              !match.cutAvailable() && view.power == Power::Improv && view.target == Side::None &&
              view.attacker == Player && view.warning && view.startsAt == first &&
              view.endsAt == plan.endMs && !match.cutAttempt(),
          "Cobrança dobrada, alvo hostil ou aviso antecipado de Jô");
    // Ignore command bounce and the rest of the paused batch.
    match.pause();
    match.enqueue(arm, Command::Arm);
    match.step(first, {true});
    check(match.duel.time() == arm && attempt->paused() && !match.lastImprov(),
          "Pausa avançou a recuperação");
    match.resume(human.held);
    check(match.duel.view(Player) == view && !attempt->paused(), "Alteração na retomada");
    play(arm, plan.previewAt);
    step(plan.previewAt);
    const auto preview = match.duel.view(Player);
    check(!preview.guardHits && preview.defense == Defense::None && preview.target == Side::None &&
              preview.charges == charges - 1 && !match.extraNote(Player) && !match.extraNote(Rival),
          "Improviso abriu escudo, devolução ou ataque extra");
    if (path == Path::FailedCut && preview.cut != CutResult::Failed)
        return false;
    const bool stopped = path == Path::Cut;
    const auto expected = stopped                   ? CutResult::Interrupted
                          : path == Path::FailedCut ? CutResult::Failed
                                                    : CutResult::None;
    check(preview.cut == expected && preview.warning == !stopped &&
              preview.power == (stopped ? Power::None : Power::Improv) &&
              match.duel.view(Rival).charges == rival - int(path == Path::FailedCut) &&
              bool(match.cutAttempt()) == (expected != CutResult::None),
          "Escolha de Jô fora do saldo ou do prazo");
    if (path == Path::Knockout) {
        match.step(plan.endMs + 311, {});
        check(match.result() == Outcome::Loss && !human.hp && human.failed && !match.lastImprov(),
              "A recuperação reviveu quem perdeu");
        return true;
    }

    play(plan.previewAt, first);
    // The first early edge stays pending until the downbeat.
    step(first - human.window(), Keys{});
    Keys early{};
    early[plan.notes[0].l] = true;
    step(first - human.window(), early);
    check(!attempt->hits() && !match.lastImprov(), "Primeiro toque antecipado já concedeu recuperação");
    step(first - human.window() + 40);
    step(first);
    check(match.duel.view(Player).active == !stopped && attempt->hits() == int(!stopped),
          "Início da resposta incorreto");
    play(first + 1, plan.endMs);
    check(!match.lastImprov(), "Bônus antes do fim do compasso 13");

    // Evaluate one replay without the effect at the very same boundary,
    // then compare all scoring, HP and opponent fields after identical input.
    reference.step(plan.endMs, {});
    const int before = plain.hp;
    const int hits = path == Path::Three ? 3 : path == Path::Two ? 2 : 4;
    const int bonus = stopped || hits < 3 ? 0 : hits == 3 ? 6 : 10;
    const int gain = min(bonus, 100 - before);
    Keys next{};
    if (ending == End::Downbeat)
        for (const auto &n : notes)
            if (n.t == plan.endMs)
                next[n.l] = true;
    const int at = plan.endMs + (ending == End::Jump ? 311 : 0);
    step(at, next);
    const auto receipt = match.lastImprov();
    check(receipt.has_value() == (bonus > 0) &&
              (!receipt || *receipt == ImprovRecovery{Player, plan.endMs, hits, bonus, gain}) &&
              attempt->state() == (stopped ? ImprovState::Interrupted : ImprovState::Closed),
          "Recibo de recuperação incompatível");
    check(human.hp == min(100, plain.hp + gain) && !match.duel.view(Player).bonus &&
              human.score == plain.score && human.combo == plain.combo && human.hits == plain.hits &&
              human.power == plain.power && human.mistakes == plain.mistakes && human.state == plain.state &&
              match.attacks(Player) == reference.attacks(Player) &&
              match.perfectAttacks(Player) == reference.perfectAttacks(Player) &&
              match.opponent().hp == reference.opponent().hp &&
              match.opponent().state == reference.opponent().state,
          "O bônus alterou a pontuação, a fita ou o custo dos ataques");
    const int after = human.hp;
    step(at, next);
    check(match.lastImprov() == receipt && human.hp == after && !match.duel.view(Player).active,
          "O mesmo recibo foi aplicado outra vez");
    if (path == Path::Cap)
        check(!gain && before == 100 && receipt->bonus == 10, "O bônus nominal ultrapassou o teto");
    if (path == Path::Four && ending == End::Exact && assist)
        cout << diffName[level] << " arm " << arm << " rest " << rest << " hp " << hpAtArm << " before "
             << before << " gain " << gain << " final " << human.hp << "\n";
    return true;
}

// A fresh round must discard the old observer, even when the selector
// stays on Improv. Jô's third-round Riff remains available for a human cut.
void bothRounds(const Chart &notes, int level) {
    Session human;
    human.reset(notes, level, 0, false, true);
    Game match(human, 100, duelSeed, false, Arrangement::Stage, true, true, true, true);
    const int a = lastFive(notes, 56000), b = lastFive(notes, 120000);
    for (size_t i = 0; i < notes.size();) {
        const int t = notes[i].t;
        int off = t + 40;
        Keys keys{};
        do {
            keys[notes[i].l] = true;
            off = max(off, t + notes[i].d);
            ++i;
        } while (i < notes.size() && notes[i].t == t);
        if ((t >= a && t < 56000) || (t >= b && t < 120000) || (t >= 66000 && t < 70000) ||
            (t >= 130000 && t < 134000))
            continue;
        if (t == 56000 || t == 120000) {
            if (t == 56000)
                choose(match, t);
            else
                match.enqueue(t, Command::Arm);
            match.step(t, {});
            check(match.improvAttempt() && match.improvAttempt()->plan().armAt == t && !match.lastImprov(),
                  "A rodada herdou um recibo antigo");
        }
        if (t == 88000) {
            match.step(t, {});
            check(!match.improvAttempt() && match.duel.view(Player).power == Power::Riff &&
                      match.cutAvailable(),
                  "A cura tomou a vez de Jô");
            match.enqueue(t, Command::Arm);
        }
        match.step(t, keys);
        match.step(off, {});
        if (t == 90500)
            check(match.duel.view(Player).cut == CutResult::Interrupted,
                  "O corte manual deixou de funcionar");
        if (t == 74000 || t == 138000)
            check(match.lastImprov() && match.lastImprov()->at == t && match.lastImprov()->gain > 0,
                  "Um dos dois improvisos ficou sem recibo");
    }
    match.step(match.duel.end(), {});
    check(match.result() != Outcome::Playing && !match.improvAvailable() && !match.improvAttempt() &&
              !match.cutAvailable(),
          "A oferta atravessou o fim da partida");
}

void noCharge(const Chart &notes, int level, Arrangement version) {
    Session human;
    human.reset(notes, level, 0, false, true);
    Game match(human, 100, duelSeed, false, version, true, true, true, true);
    int attack = 0;
    for (size_t i = 0; i < notes.size() && notes[i].t < 56000;) {
        const int t = notes[i].t;
        Keys keys{};
        int off = t + 40;
        do {
            keys[notes[i].l] = true;
            off = max(off, t + notes[i].d);
            ++i;
        } while (i < notes.size() && notes[i].t == t);
        if (t >= Duel::introMs) {
            const int local = (t - Duel::introMs) % Duel::roundMs;
            if (local == 0)
                attack = 0;
            if (local < Duel::armAt && ++attack % 3 == 0)
                continue;
        }
        match.step(t, keys);
        match.step(off, {});
    }
    choose(match, 56000);
    match.step(56000, {});
    const auto view = match.duel.view(Player);
    check(view.phase == Phase::Arm && match.selected == Power::Improv && !view.charges &&
              view.power == Power::None && !match.improvAttempt() && !match.cutAttempt(),
          "Sem carga houve pagamento ou reserva da rival");
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    int paths = 0;
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto score = song.load(level, true);
        checkRehearsalChart(score, level, version);
        const auto notes = roundChart(score, version);
        selector(notes, level, version);
        noCharge(notes, level, version);
        if (version == Arrangement::Stage)
            bothRounds(notes, level);
        for (int r = 1; r < Duel::rounds(version); r += 2) {
            for (bool assist : {false, true}) {
                const auto plan = planImprov(notes, level, r, version, assist);
                check(plan.has_value(), "Improviso ausente");
                for (auto p : {Path::Cut, Path::Four, Path::Three, Path::Two, Path::Cap, Path::Late}) {
                    for (auto end : {End::Exact, End::Jump, End::Downbeat}) {
                        check(runPath(notes, level, version, *plan, p, end, assist), "Caminho omitido");
                        ++paths;
                    }
                }
                if (level == 4)
                    runPath(notes, level, version, *plan, Path::Knockout, End::Exact, assist);
                if (r == 1 && assist) {
                    bool found = false;
                    for (uint32_t s = 0; s < 96 && !found; ++s)
                        found = runPath(notes, level, version, *plan, Path::FailedCut, End::Exact, assist, s);
                    check(found, "Nenhuma reserva de Jô falhou no ensaio");
                }
            }
        }
    }
    cout << "Improv match OK: " << paths << " paths\n";
}
} // namespace

int main(int argc, char **argv) {
    try {
        run(argc == 2 && string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal);
    } catch (const exception &e) {
        cerr << e.what() << '\n';
        return 1;
    }
}
