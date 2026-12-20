#include "base.h"
#include "../src/battle/charge_transfer.h"
#include "../src/battle/groups.h"
#include "../src/battle/rehearsal_chart.h"
#include <array>
#include <iostream>

namespace {
using namespace battle;
using rhythm::Session;
enum class Phrase { Three, Four, Quota, All };
enum class Guard { One, Two, LastGood, Disabled, Reverse };
constexpr Side player = Side::Player, rival = Side::Rival;
struct Counts {
    int noArm = 0, blocked = 0, moved = 0, ordinary = 0, both = 0;
};

int reward(Phrase phrase) {
    return phrase == Phrase::Three ? 0 : phrase == Phrase::All ? 2 : 1;
}

bool press(Phrase phrase, int index) {
    if (phrase == Phrase::All)
        return true;
    if (phrase == Phrase::Quota)
        return index % 4 != 3; // exactly 75%, no run of four
    return index < (phrase == Phrase::Four ? 4 : 3);
}

Chart phraseNotes(const Chart &chart, int base, int level) {
    Chart notes;
    for (const auto &note : chart) {
        const int t = note.t - base;
        if ((t >= 0 && t < Duel::armAt) || t == (level ? 12000 : 11500) || t == 12500 || t == 13500)
            notes.push_back(note);
    }
    return notes;
}

// Keep the actual chart's chords, HOPO markings and holds. No direct charge
// injection. Session produces fingers and Groups resolves each attack once.
void play(Session &music, int base, Phrase phrase, Guard guard, bool defending) {
    int index = 0, response = 0;
    for (auto it = music.notes.begin(); it != music.notes.end();) {
        const int stamp = it->t;
        const bool charging = stamp < base + Duel::armAt;
        rhythm::Keys keys{};
        do {
            keys[it->l] = true;
            ++it;
        } while (it != music.notes.end() && it->t == stamp);
        const int number = charging ? index++ : response++;
        const bool good = !charging && number == 2 && guard == Guard::LastGood;
        const int at = stamp + (good ? rhythm::rules[music.level].perfect + 1 : 0);
        const int defend = guard == Guard::One ? 1 : guard == Guard::Two ? 2 : 3;
        music.step(at - 20, {});
        if (charging ? press(phrase, number) : defending && number < defend)
            music.step(at, keys);
    }
    music.step(base + Duel::previewAt - 1, {});
    constexpr int expected[]{12, 16, 16, 20, 24};
    check(index == expected[music.level] && response == 3, "Frase de Betim inesperada");
}

void path(const Chart &notes, Arrangement version, int round, int level, Phrase offense, Phrase defense,
          Guard guard, Counts &totals) {
    const int base = Duel::introMs + round * Duel::roundMs;
    const int arm = base + Duel::armAt, guardAt = base + Duel::guardAt;
    const int preview = base + Duel::previewAt, impact = base + Duel::impactAt;
    const Side payer = round % 2 ? player : rival, recipient = round % 2 ? rival : player;
    const bool reverse = guard != Guard::Disabled;
    Duel duel({level, 100, reverse}, {level, 100, reverse}, Duel::rounds(version));
    Session left, right;
    for (Session *s : {&left, &right}) {
        s->reset(notes, level, 0, true, true);
        s->observe(true);
    }
    Groups groups(duel, left.notes, right.notes);
    play(left, base, payer == player ? offense : defense, guard, recipient == player);
    play(right, base, payer == rival ? offense : defense, guard, recipient == rival);
    groups.consume(player, left.events);
    groups.consume(rival, right.events);
    const auto balance = [&](int a, int d) {
        return duel.view(payer).charges == a && duel.view(recipient).charges == d;
    };
    // Selection HUD: expose both balances before taking the decision.
    // A charge paid out of a single token leaves nothing to steal back.
    const int a = reward(offense), d = reward(defense);
    check(groups.advance(arm - 1) && balance(0, 0) && !duel.attack(payer, Power::String),
          "Cobrança antes do fim da frase");
    check(groups.advance(arm) && balance(a, d), "Saldos na abertura da escolha");
    if (!a) {
        check(!duel.attack(payer, Power::String) && balance(0, d), "Ataque sem carga");
        ++totals.noArm;
        return;
    }
    // Existing power as a stand-in for the real arm and defence debit.
    const int selected = offense == Phrase::Four ? guardAt - 1 : arm;
    check(groups.advance(selected) && duel.attack(payer, Power::String) && balance(a - 1, d) &&
              !duel.attack(payer, Power::String),
          "Custo de armar divergente");
    check(groups.advance(guardAt) && !duel.attack(payer, Power::String) && balance(a - 1, d),
          "Gasto depois da janela");
    check(groups.advance(preview - 1) && balance(a - 1, d) && duel.view(payer).defense == Defense::None,
          "Defesa cobrada cedo demais");
    const bool returned = guard == Guard::Reverse && d > 0;
    const auto expected = returned ? Defense::Reverse : guard == Guard::One ? Defense::None : Defense::Block;
    check(groups.advance(preview) && duel.view(payer).defense == expected && balance(a - 1, d - returned),
          "Defesa ou devolução incorreta");
    check(groups.advance(impact - 1) && balance(a - 1, d - returned), "Alteração durante o aviso");
    ChargeTransfer transfer(version);
    ChargeBalances projected{{duel.view(player).charges, duel.view(rival).charges}};
    check(!transfer.settle(impact - 1, payer, expected, projected) && groups.advance(impact),
          "Transferência antecipada");

    // Project from the one live Duel snapshot. No second mutable store is
    // carried into the next round. Only Duel could commit the receipt.
    const auto final = transfer.settle(impact, payer, expected, projected).value();
    const auto actual = [&](int attack, int defend) {
        return projected.total[int(payer)] == attack && projected.total[int(recipient)] == defend;
    };
    if (expected == Defense::Block) {
        check(final.result == TransferResult::Blocked && actual(a - 1, d), "Bloqueio comum");
        ++totals.blocked;
    } else if (returned && a == 1) {
        check(final.result == TransferResult::NoFreeCharge && actual(a, d) &&
                  final.attackRefund == ChargeRefund::Returned &&
                  final.reverseRefund == ChargeRefund::Returned,
              "Defesa perfeita perdeu carga sem efeito");
        ++totals.both;
    } else if (!returned && !d) {
        check(final.result == TransferResult::NoFreeCharge && actual(a, 0) &&
                  final.attackRefund == ChargeRefund::Returned && final.reverseRefund == ChargeRefund::NotDue,
              "Ataque sem carga disponível na vítima");
        ++totals.ordinary;
    } else {
        check(final.result == TransferResult::Moved && (returned ? actual(a - 2, d) : actual(a, d - 1)),
              "Saldo do roubo efetivo");
        ++totals.moved;
    }
    check(balance(a - 1, d - returned) && !transfer.settle(impact, payer, expected, projected) &&
              projected == final.after,
          "Aplicação duplicada ou alteração do duelo real");
}
} // namespace

int main(int argc, char **argv) {
    try {
        Song song;
        song.dir = fs::current_path();
        const auto version =
            argc == 2 && std::string_view(argv[1]) == "--long" ? Arrangement::Stage : Arrangement::Rehearsal;
        Counts totals;
        constexpr std::array phrases{Phrase::Three, Phrase::Four, Phrase::Quota, Phrase::All};
        for (int level = 0; level < rhythm::levels; ++level) {
            const Chart chart = song.load(level, true);
            checkRehearsalChart(chart, level, version);
            for (int r = 0; r < Duel::rounds(version); ++r) {
                const auto notes = phraseNotes(chart, Duel::introMs + r * Duel::roundMs, level);
                for (auto attack : phrases)
                    for (auto defend : phrases)
                        for (auto guard :
                             {Guard::One, Guard::Two, Guard::LastGood, Guard::Disabled, Guard::Reverse})
                            path(notes, version, r, level, attack, defend, guard, totals);
            }
        }
        const int n = rhythm::levels * Duel::rounds(version);
        check(totals.noArm == n * 20 && totals.blocked == n * 39 && totals.moved == n * 12 &&
                  totals.ordinary == n * 3 && totals.both == n * 6,
              "Cobertura de saldos incompleta");
        std::cout << n * 80 << " paths, " << totals.noArm << " unarmed, " << totals.blocked << " blocked, "
                  << totals.moved << " moved, " << totals.ordinary << " single and " << totals.both
                  << " double refunds\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
