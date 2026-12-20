#include "base.h"
#include "../src/battle/improv_attempt.h"
#include "../src/battle/rehearsal_chart.h"
#include <bit>
#include <iostream>

namespace {
using namespace battle;
using enum Side;
using rhythm::Keys;
using rhythm::Session;

Chart section(const Chart &map, int begin, int end) {
    return {lower_bound(map.begin(), map.end(), Note{begin, 0, 0}),
            lower_bound(map.begin(), map.end(), Note{end, 0, 0})};
}

Session prepare(const Chart &chart, int level, bool assist) {
    Session session;
    session.reset(chart, level, 0, false, assist);
    session.observe(true);
    return session;
}

struct Band {
    Duel duel;
    Session player, rival;
    Groups groups;

    Band(const Chart &chart, int level, Arrangement version, bool assist)
        : duel({level}, {level}, Duel::rounds(version)), player(prepare(chart, level, assist)),
          rival(prepare(chart, level, assist)), groups(duel, player.notes, rival.notes) {}

    Session &music(Side side) { return side == Player ? player : rival; }

    void frame(int at) {
        for (auto side : {Player, Rival}) {
            auto &m = music(side);
            m.step(at, {});
            const int count = int(m.events.size());
            check(!m.failed && groups.consume(side, m.events) == count && m.events.empty(),
                  "Fila de ataques incompleta");
        }
        check(groups.advance(at), "O relógio do áudio voltou");
    }
};

void play(Session &music, int from, int until, int skip = -1, int skipEnd = -1) {
    for (size_t i = 0; i < music.notes.size();) {
        const int stamp = music.notes[i].t;
        int release = stamp + 40;
        Keys keys{};
        do {
            const auto &n = music.notes[i++];
            keys[n.l] = true;
            release = max(release, stamp + n.d);
        } while (i < music.notes.size() && music.notes[i].t == stamp);
        if (stamp < from || stamp >= until || (stamp >= skip && stamp < skipEnd))
            continue;
        music.step(stamp, keys);
        music.step(release, {});
    }
}

// Negative control only. Riff is the existing ability that really claims
// these four groups. Exercise its actual reservations on both sides to
// prove a successful cut or a paid riff never earns a second recovery.
CutResolution competingRiff(const Chart &notes, int level, int round, Arrangement version, bool assist,
                            const ImprovWindow &plan, bool interrupt) {
    const auto window = planCut(notes, level, round, version, assist);
    check(window && window->defender == plan.defender && plan.defender != plan.owner,
          "Lado de corte incorreto");
    const int start = plan.armAt - Duel::armAt;
    Band band(section(notes, start, plan.endMs), level, version, assist);
    for (auto side : {Player, Rival})
        play(band.music(side), start, plan.armAt);
    band.frame(plan.armAt);
    check(band.duel.attack(plan.owner, Power::Riff), "Frase não armou o controle de riff");
    CutAttempt cut(*window);
    ImprovAttempt observer(plan);
    check(cut.reserve(band.duel), "Defensor não pôde reservar a interrupção");
    const int second = window->notes.back().t;
    play(band.music(plan.owner), plan.armAt, window->expiresAt);
    play(band.music(plan.defender), plan.armAt, window->expiresAt, second, interrupt ? second : second + 1);
    band.frame(window->expiresAt);
    const auto receipt = cut.advance(band.duel.time(), band.groups.resolved());
    check(receipt && receipt->interrupted() == interrupt && receipt->defender == plan.defender &&
              band.duel.settleCut(receipt->defender, receipt->at,
                                  interrupt ? CutResult::Interrupted : CutResult::Failed) &&
              observer.cut(*receipt) && !observer.cut(*receipt),
          "Corte fora do prazo ou cobrado duas vezes");
    check(observer.state() == (interrupt ? ImprovState::Interrupted : ImprovState::Active),
          "A falha de corte também cancelou a recuperação");
    // Leave the regular shield unanswered. If not interrupted, Riff must
    // award its original +4 only to the other musician.
    play(band.music(plan.owner), window->expiresAt, plan.endMs);
    play(band.music(plan.defender), window->expiresAt, plan.endMs, window->defenseAt, plan.previewAt);
    band.frame(plan.endMs);
    const auto before = band.duel.view(plan.defender);
    check(!observer.advance(plan.endMs, band.music(plan.owner).hp, band.groups.resolved()) &&
              observer.state() == (interrupt ? ImprovState::Interrupted : ImprovState::Cancelled) &&
              before.bonus == (interrupt ? 0 : 4) && before.charges == (interrupt ? 2 : 1) &&
              band.duel.view(plan.defender) == before && !band.duel.view(plan.owner).bonus,
          "O observador acumulou recuperação com riff ou mudou a cobrança");
    return *receipt;
}

struct Trace {
    optional<ImprovRecovery> receipt;
    array<rhythm::Judgement, 4> results;
    int score, hp, mistakes, power;
    bool operator==(const Trace &) const = default;
};

Trace follow(const Chart &reply, int level, Arrangement version, bool assist, const ImprovWindow &plan,
             unsigned mask, int shift, bool jump, const CutResolution &failed) {
    Band band(reply, level, version, assist);
    ImprovAttempt observer(plan);
    if (mask == 15)
        check(observer.cut(failed), "A falha real do defensor bloqueou a melodia");
    auto &music = band.music(plan.owner);
    auto &other = band.music(plan.defender);
    for (int i = 0; i < 4; ++i) {
        const auto &n = plan.notes[i];
        Keys keys{};
        keys[n.l] = true;
        other.step(n.t, keys);
        other.step(n.t + 40, {});
        if (mask & (1u << i)) {
            music.step(n.t + shift, keys);
            music.step(n.t + shift + 40, {});
        }
        if (!jump) {
            const int at = n.t + music.window() + 40;
            band.frame(at);
            const auto &groups = band.groups.resolved();
            check(!observer.advance(at, music.hp, groups) && !observer.advance(at, music.hp, groups) &&
                      observer.hits() + observer.misses() == i + 1,
                  "Grupo duplicado ou bônus antecipado");
            if (i == 1) {
                observer.pause();
                check(!observer.advance(plan.endMs, music.hp) && observer.time() == at,
                      "Pausa encerrou o improviso");
                observer.resume();
            }
        }
    }
    // This isolated fragment ends before the seal. A 311 ms frame can
    // cross it without including changes to HP from the next phrase.
    const int final = plan.endMs + (jump ? 311 : 0);
    band.frame(final);
    const auto snapshot = band.duel.view(plan.owner);
    const auto &batch = band.groups.resolved();
    const int hp = music.hp, score = music.score, power = music.power;
    const auto receipt = observer.advance(final, hp, batch);
    const int hits = popcount(mask);
    check(receipt.has_value() == (hits >= 3) && observer.hits() == hits && observer.misses() == 4 - hits &&
              observer.state() == ImprovState::Closed && !observer.advance(final, hp, batch),
          "Recuperação duplicada ou acerto do rival atribuído ao dono");
    if (receipt) {
        const int amount = hits == 4 ? 10 : 6;
        check(*receipt == ImprovRecovery{plan.owner, plan.endMs, hits, amount, min(amount, 100 - hp)},
              "Bonificação ou destinatário incorreto");
    }
    check(music.hp == hp && music.score == score && music.power == power && music.hits == hits &&
              other.hits == 4 && snapshot == band.duel.view(plan.owner) && !snapshot.bonus &&
              !snapshot.charges,
          "O observador mudou a partida ou premiou ataque extra");
    return {receipt, observer.results(), score, hp, music.mistakes, power};
}

void run(Arrangement version) {
    Song song;
    song.dir = fs::current_path();
    int pairs = 0, cuts = 0;
    for (int level = 0; level < rhythm::levels; ++level) {
        const auto notes = song.load(level, true);
        checkRehearsalChart(notes, level, version);
        for (int round = 0; round < Duel::rounds(version); ++round) {
            for (bool assist : {false, true}) {
                const auto p = planImprov(notes, level, round, version, assist);
                check(p && p->owner == (round % 2 ? Player : Rival) &&
                          p->window == rhythm::hitWindow(level, assist),
                      "Faltou frase de improviso do titular");
                const auto reply = section(notes, p->notes.front().t, p->endMs);
                check(reply.size() == 4 && equal(reply.begin(), reply.end(), p->notes.begin()),
                      "Variação indevida na melodia guiada");
                competingRiff(notes, level, round, version, assist, *p, true);
                const auto failed = competingRiff(notes, level, round, version, assist, *p, false);
                cuts += 2;
                for (unsigned mask = 0; mask < 16; ++mask)
                    for (int shift : {-p->window, 0, p->window}) {
                        auto playFrame = [&](bool jump) {
                            return follow(reply, level, version, assist, *p, mask, shift, jump, failed);
                        };
                        check(playFrame(false) == playFrame(true), "Resultado depende da cadência do quadro");
                        ++pairs;
                    }
            }
        }
    }
    cout << "Improv OK: " << pairs << " timing comparisons, " << cuts << " cut / riff controls\n";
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
