#include "../src/career/festival_session.h"
#include "../src/game/betim_table.h"
#include "../src/game/betim_departure.h"
#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using events::History;
using events::Id;
using festival::Session;
using itinerary::Plan;
using enum festival::Choice;
using enum v1::Event;

constexpr std::array<itinerary::Record, 3> promotion{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void reject(auto work) {
    try {
        work();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Confused the two stages of the tour");
}

template <class Screen, class Button> void selectRow(Screen &screen, Button button) {
    for (int row = 0; row < screen.count(); ++row)
        if (screen.command(row) == button) {
            check(screen.choose(row), "Rejected an advertised command");
            return;
        }
    throw std::runtime_error("Missing command on the road to the festival");
}

History arrival(const Plan &plan) {
    check(plan.balance() == 660, "Wrong v1 subtotal");
    const auto sunday = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                            .soundcheck(Amp::Jo)
                            .reply(Reply::PromiseSaturday)
                            .duel(Result::Won, Slot::Sunday)
                            .finishOpening()
                            .leave(Exit::Radio);
    tour::table::Controller table(plan, sunday);
    using T = tour::table::Command;
    for (auto key : {T::Pool, T::Refusals, T::RefuseDario, T::DeclineDario, T::Offers, T::Divinopolis,
                     T::Review, T::Sign})
        selectRow(table, key);
    check(table.history().balance() == 88'000 && table.visit().owesJo(), "Lost the Sunday fee or Jo's amp");
    const auto contract = History(plan).resume(table.history().events());
    tour::departure::Controller trip(contract);
    selectRow(trip, tour::departure::Command::Review);
    selectRow(trip, tour::departure::Command::Depart);
    check(trip.balance() == 80'000 && trip.route() == booking::Route::Divinopolis, "Wrong fare or city");
    return History(plan).resume(trip.history().events());
}

void story(const Session &band, bool owes, bool paid) {
    const auto show = band.visit();
    check(band.choice() == ExtraLia && band.liaEncorePossible() && !show.invitedByLia() &&
              !band.canChoose(ExtraLia) && !band.canChoose(HelpJo),
          "Lost the encore or invented a rematch invitation");
    check(show.owesJo() == owes && show.benchOpen() != owes && show.exitChoice() == Exit::Radio &&
              show.reputation() == 45 && show.ninaTrustDelta() == 5 && show.liaDebuts() &&
              !show.liaWantsWrittenDeal() && show.amp() == Amp::Jo && show.slot() == Slot::Sunday,
          "Lost radio, trust, the load-out favor or Lia's Saturday");
    check(show.date()->receipt().has_value() == paid && band.balance() == (paid ? 115'000 : 80'000),
          "Paid twice, charged another van or collected an advance");
}

void run() {
    const Plan plan(promotion);
    const auto arrived = arrival(plan);
    const auto note = Session(arrived).choose(ExtraLia).record();
    // Reopen using only the original trip and the separate memory record.
    const auto rehearsal = Session::resume(History(plan).resume(arrived.events()), note);
    story(rehearsal, true, false);
    check(std::ranges::equal(arrived.events(), rehearsal.history().events()),
          "Invented a payment or an event for the rehearsal");
    reject([&] { (void)rehearsal.choose(HelpJo); });
    reject([&] { (void)Session::resume(arrived.record({Id::Reunion}), note); });

    // Only a completed festival show pays the guaranteed fee.
    const auto paid = rehearsal.history().record({Id::Settlement});
    const auto tripHome = Session::resume(History(plan).resume(paid.events()), note);
    story(tripHome, true, true);
    const auto receipt = tripHome.visit().date()->receipt().value();
    check(receipt.travel == 8'000 && receipt.gross == 35'000 && receipt.commission == 0 && !receipt.payers &&
              receipt.result() == 27'000 && receipt.balance == 115'000,
          "Wrong Divinopolis settlement");
    const auto deferred = tripHome.history().record({Id::Settlement});
    story(Session::resume(deferred, note), true, true);

    // Sabará's afternoon is a later chance to help Jo. No new fee or
    // invented date is needed to prove this reunion follows settlement.
    const auto helped = deferred.record({Id::Reunion});
    const auto end = Session::resume(History(plan).resume(helped.events()), note);
    story(end, false, true);
    const auto receipts = end.history().events().subspan(arrived.events().size());
    check(receipts.size() == 2 && receipts[0].command.id == Id::Settlement && receipts[0].delta == 35'000 &&
              receipts[1].command.id == Id::Reunion && receipts[1].delta == 0,
          "Reunion appeared before the show or moved cash");
    const auto retries = end.history().record({Id::Depart}).record({Id::Settlement}).record({Id::Reunion});
    const auto reopened = Session::resume(retries, end.record()).choose(ExtraLia);
    story(reopened, false, true);
    check(std::ranges::equal(reopened.history().events(), helped.events()),
          "Late retries changed the ledger");

    // Same venue, same balance and same cleared debt. Only chronological
    // evidence separates setup in Divinópolis from helping later in Sabará.
    const auto early = Session(arrived).choose(HelpJo);
    const auto earlierShow = early.history().record({Id::Settlement});
    const auto alternate = Session::resume(earlierShow, early.record());
    check(alternate.balance() == end.balance() && alternate.visit().date() == end.visit().date() &&
              !alternate.visit().owesJo() && !alternate.liaEncorePossible(),
          "Early setup also granted the extra soundcheck");
    reject([&] { (void)Session::resume(earlierShow, note); });
    reject([&] { (void)Session::resume(helped, early.record()); });
    reject([&] { (void)end.resume(early.record()); });
    story(end, false, true);
}
} // namespace

int main() {
    try {
        run();
        std::cout << "Reunion OK: extra rehearsal, 35000 cents paid, favor cleared in Sabara, 115000 cents\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
