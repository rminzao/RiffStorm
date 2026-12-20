#include "base.h"
#include "../src/battle/improv_choice.h"
#include "../src/battle/opponent.h"
#include "../src/battle/rehearsal_chart.h"
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using rhythm::Session;
constexpr uint32_t seed = 2019;

void boundaries(const ImprovWindow &call, const CutWindow &cut) {
    using enum ImprovChoice;
    auto choose = [&](int at, int charges, int hp, int jo) {
        return chooseImprovCut(call, cut, at, charges, hp, jo);
    };
    check(choose(call.armAt - 1, 1, 90, 100) == Unavailable &&
              choose(cut.reserveUntil - 1, 1, 90, 100) == Reserve &&
              choose(cut.reserveUntil, 1, 90, 100) == Unavailable,
          "A decisão deve fechar antes de qualquer palhetada");
    const int t = call.armAt;
    for (int charges : {1, 2}) {
        for (int lead = 12; lead <= 100; ++lead) {
            check(choose(t, charges, lead - 10, lead) == Reserve &&
                      choose(t, charges, lead - 11, lead) == KeepLead &&
                      choose(t, charges, lead, lead) == Reserve &&
                      choose(t, charges, lead, lead - 10) == Reserve,
                  "Limiar de recuperação da liderança");
        }
        // At 100 there is no room right now. Neither the offer nor the
        // rival's response is allowed to predict the later performance.
        check(choose(t, charges, 100, 100) == Reserve && choose(t, charges, 100, 1) == Reserve,
              "Desempenho cheio bloqueou a armação por previsão");
    }
    check(choose(t, 0, 90, 100) == NoCharge && choose(t, 0, 20, 100) == NoCharge &&
              choose(t, -1, 90, 100) == Unavailable && choose(t, 3, 90, 100) == Unavailable &&
              choose(t, 1, 0, 100) == Unavailable && choose(t, 1, 90, 0) == Unavailable &&
              choose(t, 1, 101, 100) == Unavailable && choose(t, 1, 90, 101) == Unavailable,
          "Elegibilidade ou saldo inválido");
    auto wrong = cut;
    wrong.defender = Player;
    check(chooseImprovCut(call, wrong, t, 1, 90, 100) == Unavailable, "Jô tentou cortar a própria cura");
    wrong = cut;
    wrong.armAt -= Duel::roundMs;
    check(chooseImprovCut(call, wrong, t, 1, 90, 100) == Unavailable, "Usou a janela de outra rodada");
}

enum class Path { Full, Rally, Three, Recovered };

// Omit the last five charge groups (not fingers). The initial streak still
// funds one arm on every difficulty. No direct edits to a meter or score.
int lastFive(const Chart &notes, int armAt) {
    auto it = lower_bound(notes.begin(), notes.end(), Note{armAt, 0, 0});
    for (int i = 0; i < 5; ++i) {
        check(it != notes.begin(), "Frase de carga incompleta");
        it = lower_bound(notes.begin(), it, Note{it[-1].t, 0, 0});
    }
    return it->t;
}

void play(const Chart &notes, int level, Arrangement version, const ImprovWindow &call,
          const CutWindow &window, Path path) {
    const int base = call.armAt - Duel::armAt;
    const int rest = lastFive(notes, call.armAt);
    Duel duel({level}, {level}, Duel::rounds(version));
    Session human;
    human.reset(notes, level, 0, false, true);
    Opponent rival(notes, level, seed);
    human.safeIntro = rival.judge().safeIntro = Duel::introMs;
    human.observe(true);
    rival.judge().observe(true);
    Groups groups(duel, human.notes, rival.music().notes);

    const auto skip = [&](int stamp) {
        if (path == Path::Full)
            return false;
        if (stamp >= rest && stamp < call.armAt)
            return true;
        if (path != Path::Recovered && stamp >= base + Duel::impactAt && stamp < call.notes.front().t)
            return true;
        return path == Path::Three && stamp == call.notes.back().t;
    };
    size_t index = 0;
    auto frame = [&](int ms) {
        while (index < notes.size() && notes[index].t < ms) {
            const int t = notes[index].t;
            int off = t + 40;
            rhythm::Keys keys{};
            do {
                const auto &n = notes[index++];
                keys[n.l] = true;
                off = max(off, n.t + n.d);
            } while (index < notes.size() && notes[index].t == t);
            if (!skip(t)) {
                check(off <= ms, "Corte no meio de uma nota");
                human.step(t, keys);
                human.step(off, {});
            }
        }
        human.step(ms, {});
        check(rival.advance(ms) && !human.failed && !rival.music().failed, "Palhetadas da fita");
        groups.consume(Player, human.events);
        // The original Session plays the whole tape. After the cut the
        // recovery has no regular shield or reversal slots for the rival.
        for (const auto &e : rival.judge().events)
            if (e.stamp < window.defenseAt || e.stamp >= call.previewAt)
                check(groups.record(Rival, e), "Grupo de Jô fora da fila");
        rival.judge().events.clear();
        check(groups.advance(ms), "Avanço do duelo");
    };
    // Perfect normal blocks on earlier turns, no bought reversals.
    for (int start = Duel::introMs; start < base; start += 2 * Duel::roundMs) {
        frame(start + Duel::armAt);
        if (duel.view(Rival).charges)
            check(duel.attack(Rival, start == Duel::introMs ? Power::Invert : Power::Riff),
                  "Ataque anterior de Jô");
    }
    frame(call.armAt);
    const int playerHp = human.hp, joHp = rival.music().hp;
    const int paid = duel.view(Player).charges, free = duel.view(Rival).charges;
    check(paid > 0 && free > 0 && !human.broken && human.mistakes == (path == Path::Full ? 0 : 5),
          "Sem carga ou falha fora do roteiro");
    // Shake is only an inert one-charge stake for the current Duel API.
    // No attack layout, selection or damage is installed in a Session.
    check(duel.attack(Player, Power::Shake), "Não debitou a armação");
    ImprovAttempt observer(call);
    CutAttempt cut(window);
    const auto decision = chooseImprovCut(call, window, duel.time(), free, playerHp, joHp);
    check(chooseImprovCut(call, window, duel.time(), free, playerHp, joHp) == decision,
          "Resposta depende de outra consulta");
    if (path == Path::Full) {
        check(playerHp == 100 && decision == ImprovChoice::Reserve && cut.reserve(duel),
              "Sem ganho imediato no teto, mas a oferta continua disponível");
    } else {
        check(joHp - playerHp > 10 && decision == ImprovChoice::KeepLead,
              "A cura máxima ainda empataria o jogo");
    }

    frame(window.expiresAt);
    auto receipt = cut.advance(duel.time(), groups.resolved());
    if (receipt) {
        check(receipt->interrupted() && duel.settleCut(Rival, receipt->at, CutResult::Interrupted) &&
                  observer.cut(*receipt),
              "A fita original não interrompeu a cura");
    }
    check(receipt.has_value() == (path == Path::Full), "Decisão antecipou acerto ou falha");
    frame(call.endMs);
    const int hp = human.hp, score = human.score, combo = human.combo;
    const auto recovery = observer.advance(duel.time(), hp, groups.resolved());
    check(!observer.advance(duel.time(), hp, groups.resolved()) && human.hp == hp && score == human.score &&
              combo == human.combo && duel.view(Player).charges == paid - 1 &&
              duel.view(Rival).charges == free && duel.view(Rival).defense == Defense::None &&
              !duel.view(Player).bonus,
          "Julgamento alterado ou cobrança em dobro");
    if (path == Path::Full) {
        check(!recovery && observer.state() == ImprovState::Interrupted, "Corte não impediu recuperação");
        return;
    }
    const int hits = path == Path::Three ? 3 : 4;
    const int bonus = hits == 3 ? 6 : 10;
    check(recovery && *recovery == ImprovRecovery{Player, call.endMs, hits, bonus, min(bonus, 100 - hp)},
          "Beneficiário ou limite da recuperação");
    if (path == Path::Recovered) {
        check(hp == 100 && !recovery->gain, "A recuperação já estava no teto");
        return;
    }
    check(recovery->gain > 0, "Improviso não pôde recuperar vida");
    if (path == Path::Rally)
        cout << diffName[level] << " arm " << call.armAt << " rest " << rest << " hp " << playerHp << "/"
             << joHp << " charges " << paid << "/" << free << " at seal " << hp << " + " << recovery->gain
             << '\n';
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto notes = song.load(level, true);
        checkRehearsalChart(notes, level, version);
        for (int r = 1; r < Duel::rounds(version); r += 2) {
            const auto call = planImprov(notes, level, r, version, true);
            const auto counter = planCut(notes, level, r, version, false);
            check(call && counter && call->owner == Player && counter->defender == Rival,
                  "Sem janela de cura do jogador");
            boundaries(*call, *counter);
            for (auto path : {Path::Full, Path::Rally, Path::Three, Path::Recovered})
                play(notes, level, version, *call, *counter, path);
        }
    }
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
