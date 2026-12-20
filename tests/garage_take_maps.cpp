#include "base.h"
#include "contract_keys.h"
#include "../src/career/betim_recap.h"
#include "../src/game/garage_take.h"
#include <iostream>

namespace {
using namespace tour::garage;
using enum Cut;
using career::betim::events::Id;
namespace edit = tour::arrangement;

enum class Case { Favor, Equipment, LostDuel };

History refused(Case path) {
    using namespace career;
    using namespace career::betim;
    using enum v1::Event;
    constexpr std::array<itinerary::Record, 3> seed{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(seed);
    const auto visit = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(Amp::Jo)
                           .reply(Reply::PromiseSaturday)
                           .duel(path == Case::LostDuel ? Result::Lost : Result::Won,
                                 path == Case::Favor ? Slot::Saturday : Slot::Sunday)
                           .finishOpening()
                           .leave(path == Case::Favor ? Exit::Radio : Exit::LoadGear);
    auto history = recap::evidence(plan, visit);
    if (path == Case::Equipment)
        history = history.record({Id::Pedal}).record({Id::Connector}).record({Id::DeclineDario});
    return history.record({Id::Contract, int(booking::Route::Decline)});
}

void intact(const History &saved, const Controller &room) {
    const auto prior = saved.visit().value();
    const auto now = room.history().visit().value();
    check(std::ranges::equal(saved.events(), room.history().events()) &&
              saved.balance() == room.history().balance() && prior.date() == now.date() &&
              !now.date()->departed() && !now.date()->receipt(),
          "A fita criou um contrato, um evento ou um pagamento");
    check(prior.amp() == now.amp() && prior.hasPedal() == now.hasPedal() &&
              prior.hasConnector() == now.hasConnector() && prior.hasBlueprint() == now.hasBlueprint() &&
              prior.ninaTrustDelta() == now.ninaTrustDelta() &&
              prior.liaWantsWrittenDeal() == now.liaWantsWrittenDeal() && prior.owesJo() == now.owesJo() &&
              prior.reputation() == now.reputation() && prior.referral() == now.referral() &&
              !now.canRematch({3, 3}) && now.canRematch({3, 4}) == prior.canRematch({3, 4}),
          "A tomada resolveu uma promessa, comprou peças ou contou como show");
}

void rehearsal(const History &original, const Chart &source, int level) {
    const std::array<std::string, 1> catalog{"Asfalto"};
    Controller room(original);
    rhythm::Session game;
    for (auto cut : {ShortNoLongSolo, LongFullSolo}) {
        const auto attempt = room.start(cut, catalog);
        const auto &track = attempt->music;
        check(track.id == catalog.front() && attempt->cut == cut, "Faixa substituída");
        const auto notes = edit::trim(track.route, track.index, source);
        const auto clip = bounds(cut);
        const auto duration = int(clip.outputFrames() * edit::stereo / 88.2);
        const auto end = edit::milliseconds(clip.outputFrames());
        const auto solo =
            std::ranges::count_if(notes, [](const auto &note) { return note.t >= 43333 && note.t < 56667; });
        if (cut == ShortNoLongSolo)
            check(!solo && notes.size() < source.size() && notes.back().t == 36250,
                  "Corte curto diferente de BH");
        else
            check(solo > 0 && notes == source, "Solo ou final de Asfalto removido");

        game.reset(notes, level, 0, false, true);
        room.bind(attempt, game);
        check(!room.report(attempt, track.id, game, end, duration, false), "Mapa intocado deu resultado");
        game.step(end, {});
        check(game.failed && !game.hits && room.report(attempt, track.id, game, end, duration, false) &&
                  room.phase() == Phase::Failed && room.selected() == cut,
              "Derrota sem teclas não foi apurada");
        intact(original, room);

        int score = 0;
        for (int pass = 0; pass < 2; ++pass) {
            const auto fresh = room.repeat(catalog);
            check(fresh != attempt && fresh->cut == cut && room.phase() == Phase::Playing,
                  "Nova tentativa herdou o resultado da anterior");
            game.reset(notes, level, 0, false, true);
            room.bind(fresh, game);
            contracttest::perform(game);
            check(!room.report(fresh, track.id, game, duration - 1, duration, false) &&
                      !room.report(fresh, track.id, game, end, duration, true) && room.current() == fresh,
                  "A última nota encerrou a fita antes do fim do áudio");
            game.step(end, {});
            check(game.pct() == 100 && game.score > 0 && (!pass || game.score == score),
                  "Repetição mudou o desempenho");
            score = game.score;
            check(room.report(fresh, track.id, game, end, duration, false) &&
                      room.phase() == Phase::Finished && room.selected() == cut && !room.current(),
                  "A fita não chegou ao fim");
            intact(original, room);
        }
        check(room.back() && room.phase() == Phase::Ready && !room.selected(), "Seletor perdeu a volta");
    }
    room.cancel(room.start(ShortNoLongSolo, catalog));
    check(room.back() && room.phase() == Phase::Exited, "Não saiu da garagem");
    intact(original, room);
}

void run(const fs::path &root) {
    Song asfalto;
    asfalto.dir = root / "Asfalto";
    const auto favor = refused(Case::Favor), equipment = refused(Case::Equipment),
               lost = refused(Case::LostDuel);
    check(favor.visit()->owesJo() && favor.visit()->ninaTrustDelta() < 0 && equipment.visit()->hasPedal() &&
              equipment.visit()->hasConnector() && equipment.visit()->ninaTrustDelta() > 0 &&
              lost.visit()->canRematch({3, 4}),
          "As três trajetórias precisam chegar com consequências distintas");
    for (int level = 0; level < levels; ++level) {
        const auto source = asfalto.load(level, true);
        for (const auto *story : {&favor, &equipment, &lost})
            rehearsal(*story, source, level);
    }
    std::cout << "Garage maps OK: 10 charts, 3 histories, 30 failures, 60 full takes and 15 cancellations\n";
}
} // namespace

int wmain(int argc, wchar_t *argv[]) {
    try {
        check(argc == 2, "Usage: garage_take_maps <Musicas>");
        run(argv[1]);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
