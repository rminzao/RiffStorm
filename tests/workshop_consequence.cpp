#include "../src/game/betim_table.h"
#include "../src/game/betim_departure.h"
#include "../src/game/festival_menu.h"
#include "../src/game/contract_visit.h"
#include "../src/stage/festival.h"
#include "../src/stage/sabara.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using events::History;
using tour::settlement::Outcome;
using Key = tour::table::Command;
using enum v1::Event;
namespace festivalScene = riffstorm::stage::betim::festival;
namespace sabara = riffstorm::stage::betim::sabara;
constexpr std::array<itinerary::Record, 3> chapter{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void press(tour::table::Controller &menu, Key key) {
    for (int row = 0; row < menu.count(); ++row)
        if (menu.command(row) == key && menu.choose(row))
            return;
    throw std::runtime_error("Workshop route unavailable");
}

struct Band {
    History arrival;
    festival::Record decision;
    History paid;
    sabara::Scene scene;
    bool heardPedal;
};

bool cue(const tour::festival::Menu &menu, festivalScene::Cut expected, bool installed) {
    const auto frame = festivalScene::frame(menu.session(), menu.review());
    check(frame.cut == expected, "Wrong festival card");
    const auto says = [&](std::string_view word) {
        return frame.line.speech.find(word) != word.npos || frame.line.continuation.find(word) != word.npos;
    };
    if (!installed)
        check(!says("pedal") && frame.context.find("pedal") == frame.context.npos &&
                  frame.detail.find("pedal") == frame.detail.npos,
              "Unowned pedal on a festival card");

    if (expected == festivalScene::Cut::Free && menu.session().visit().exitChoice() == Exit::LoadGear)
        check(frame.line.role.starts_with("JÔ") && says("Betim"), "The pedal displaced Jo's thank-you");
    if (expected != festivalScene::Cut::ReviewLia)
        return false;
    check(frame.line.role.starts_with("LIA") && says("três vazio") && says("quatro"),
          "Lia lost her count-in");
    check(!installed || (says("pedal") && says("devagar")), "Missing volume cue on beat four");
    return says("pedal");
}

Band perform(Amp amp, bool pedal, bool cable) {
    const itinerary::Plan plan(chapter);
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(amp)
                             .reply(Reply::PromiseSaturday)
                             .duel(Result::Won, Slot::Sunday)
                             .finishOpening()
                             .leave(amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio);
    tour::table::Controller menu(plan, opening);
    auto remaining = menu.board().balance;
    press(menu, Key::Bench);
    press(menu, Key::Guitar);
    for (auto item : {Key::Pedal, Key::Connector}) {
        if (!(item == Key::Pedal ? pedal : cable))
            continue;
        press(menu, item);
        remaining -= menu.focus().value().cost;
        press(menu, Key::Buy);
        press(menu, Key::Back);
    }
    check(menu.back(), "Cannot return to the workshop");
    for (auto key : {Key::Pool, Key::Offers, Key::Divinopolis, Key::Review, Key::Sign, Key::Done})
        press(menu, key);
    tour::departure::Controller trip(menu.history());
    check(trip.balance() == remaining && trip.choose(0) && trip.choose(1), "Unexpected budget or trip");
    remaining -= trip.terms().travel;
    const auto arrival = trip.history();
    const auto band = trip.visit();
    check(band.balance() == remaining && band.hasPedal() == pedal && band.hasConnector() == cable &&
              !band.owesJo(),
          "The original loan or purchases did not follow the band");

    tour::festival::Menu afternoon{festival::Session(arrival)};
    (void)cue(afternoon, festivalScene::Cut::Free, pedal);
    check(afternoon.choose(0) && afternoon.review() == festival::Choice::ExtraLia,
          "Helping in Betim took away Lia's afternoon");
    const bool review = cue(afternoon, festivalScene::Cut::ReviewLia, pedal);
    check(afternoon.choose(1) && afternoon.session().liaEncorePossible(), "Soundcheck not confirmed");
    (void)cue(afternoon, festivalScene::Cut::Rehearsed, pedal);
    check(afternoon.choose(0) && afternoon.finished(), "Festival menu remained open");
    const auto record = afternoon.session().record();
    tour::contract::Visit show(afternoon.session().history(), record);
    const std::array<std::string, 1> catalog{"Asfalto"}; // Result reports only. No playback.
    const auto failed = show.start(catalog);
    show.report({failed, failed->id, Outcome::Failed}, catalog);
    check(!show.hasSettlement() && std::ranges::equal(show.history().events(), arrival.events()) &&
              !sabara::prepare(show.history(), show.record()).visible(),
          "Failure refunded gear or skipped ahead");
    const auto retry = show.start(catalog);
    show.report({retry, retry->id, Outcome::Completed}, catalog);
    const auto receipt = show.settlement().receipt();
    check(show.settlement().choose(1) && show.settlement().choose(0), "Missing payment");
    const auto paid = show.history();
    const auto scene = sabara::prepare(paid, show.record());
    check(scene.previous == receipt && paid.balance() == remaining + receipt.payout() &&
              paid.events().size() == arrival.events().size() + 1 &&
              std::ranges::equal(arrival.events(), paid.events().first(arrival.events().size())) &&
              receipt.payout() == booking::quote(booking::Route::Divinopolis).guarantee,
          "Gear changed the fee, refunded a part or added an event");
    check(scene.afternoon == sabara::Afternoon::ExtraLia && !scene.rejectedMemory && scene.rehearsal &&
              bool(scene.pedal) == pedal && bool(scene.cable) == cable &&
              (!cable || scene.cable.role.find("OUTRA BANDA") != scene.cable.role.npos) && !scene.favor &&
              paid.visit()->ninaTrustDelta() == band.ninaTrustDelta() &&
              paid.visit()->reputation() == band.reputation(),
          "The visit lost a purchase or fabricated a favor, loan or relationship");
    return {arrival, record, paid, scene, review};
}

void crossed(const Band &local, const Band &other) {
    // Same cash, referral, performance and equipment. An earlier
    // amp loan distinguishes the two decisions even after the favor is paid.
    bool refused = false;
    try {
        (void)tour::contract::Visit(local.arrival, other.decision);
    } catch (const std::invalid_argument &) {
        refused = true;
    }
    const auto scene = sabara::prepare(local.paid, other.decision);
    check(refused && scene.rejectedMemory && scene.afternoon == sabara::Afternoon::Pending &&
              !scene.rehearsal && scene.pedal == local.scene.pedal && scene.cable == local.scene.cable &&
              scene.previous == local.scene.previous && !scene.favor,
          "An unrelated festival record displaced the local equipment or payment");
}
} // namespace

int main() try {
    int ownHints = 0, helpedHints = 0;
    for (bool pedal : {false, true})
        for (bool cable : {false, true}) {
            const auto own = perform(Amp::Own, pedal, cable);
            const auto helped = perform(Amp::Jo, pedal, cable);
            check(own.paid.balance() == helped.paid.balance() &&
                      own.scene.previous == helped.scene.previous && own.scene.pedal == helped.scene.pedal &&
                      own.scene.cable == helped.scene.cable,
                  "Helping Jo in Betim changed the later equipment or fee");
            crossed(own, helped);
            crossed(helped, own);
            if (pedal) {
                ownHints += own.heardPedal;
                helpedHints += helped.heardPedal;
            }
        }
    check(ownHints == 2 && helpedHints == 2, "Missing a pedal path");
    std::cout << "8 workshop-to-Sabara retries, 8 foreign afternoons refused. Lia reviews with pedal cue "
                 "when installed: own amp "
              << ownHints << "/2, helped Jo " << helpedHints << "/2.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
