#include "base.h"
#include "../src/battle/rehearsal_chart.h"
#include "../src/stage/betim_visit.h"
#include <iostream>

namespace {
namespace story = career::betim;
namespace scene = riffstorm::stage::betim;
using battle::Outcome;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using enum career::v1::Event;

story::Visit arrival(bool van) {
    using enum career::itinerary::Transport;
    constexpr std::array<Record, 4> upgraded{
        {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    constexpr std::array<Record, 3> basic{{{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    return story::Visit(van ? Plan(upgraded).choose(Van) : Plan(basic).choose(LeaveWithBeto));
}

// The song, not the test, determines the outcome, target and end of the show.
// Absolutely no save slot, player library or audio device is involved.
void perform(const Chart &notes, int level, bool van, bool attempt) {
    scene::VisitSequence take(arrival(van), van ? story::Amp::Own : story::Amp::Jo);
    check(take.skip() && take.choose(van ? scene::Reply::Promise : scene::Reply::InviteLia) &&
              take.skip() && take.start(),
          "A banda não chegou à passagem de som");
    const auto before = take.visit().balance();
    rhythm::Session human;
    human.reset(notes, level);
    battle::Match match(human, 0, 2019);
    auto frame = [&](int ms, const rhythm::Keys &keys) {
        match.step(ms, keys);
        const auto face = match.duel.view(battle::Side::Player);
        check(take.track(ms, match.result(), face.target), "Câmera perdeu o relógio do duelo");
    };
    if (attempt) {
        for (std::size_t i = 0; i < notes.size();) {
            const int ms = notes[i].t;
            frame(ms - 20, {});
            rhythm::Keys keys{};
            do {
                keys[human.button(notes[i++].l, ms)] = true;
            } while (i < notes.size() && notes[i].t == ms);
            frame(ms, keys);
        }
        frame(match.duel.end(), {});
        check(match.result() == Outcome::Win && take.frame().shot == "BET-07" && !take.visit().slot(),
              "A vitória pulou a cauda ou escolheu o horário");
        frame(scene::Sequence::trackEnd, {});
        check(take.choose(van ? scene::Saturday::Jo : scene::Saturday::Band) && take.skip(),
              "Vitória sem a escolha do sábado");
    } else {
        for (int ms = 0; ms < scene::Sequence::duelEnd && match.result() == Outcome::Playing; ms += 311)
            frame(ms, {});
        check(match.result() == Outcome::Loss && take.visit().slot() == story::Slot::Sunday &&
                  !take.choose(scene::Saturday::Band),
              "Eliminação sem reserva do domingo");
    }
    check(take.choose(van ? story::Exit::SkipRadio : story::Exit::Radio) && take.readyForOpening() &&
              take.visit().balance() == before && !take.visit().openingPlayed(),
          "A cena pagou uma abertura antes de tocar");
    check(take.finishOpening() && !take.finishOpening(), "Pagamento repetido ou ausente");
    const auto &paid = take.visit();
    if (!attempt) {
        check(paid.balance() == before + 22000 && paid.referral() == career::booking::Referral::None &&
                  !paid.hasBlueprint(),
              "Perder o duelo concedeu indicação ou projeto");
    } else if (van) {
        auto gig = paid.buy(story::Item::VolumePedal).choose(Route::Divinopolis).depart().settle();
        check(gig.balance() == 96900 && gig.ninaTrustDelta() == 5, "Acerto em Divinópolis");
    } else {
        auto gig = paid.choose(Route::SeteLagoas).depart().settle(133);
        check(gig.balance() == 127250 && gig.owesJo(), "Bilheteria ou dívida em Sete Lagoas");
    }
}
} // namespace

int main() {
    try {
        Song song;
        song.dir = fs::current_path();
        for (int level = 0; level < rhythm::levels; ++level) {
            const Chart notes = song.load(level, true);
            battle::checkRehearsalChart(notes, level);
            for (bool van : {false, true})
                for (bool attempt : {false, true})
                    perform(notes, level, van, attempt);
            std::cout << diffName[level] << " 2 chegadas x 2 resultados OK\n";
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
