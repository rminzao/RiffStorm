#include "../src/game/sabara_entry.h"
#include "../src/game/sabara_cable.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using events::History;
using events::Id;
using Note = std::optional<festival::Record>;
using Favor = tour::sabara::Menu;
using Cable = tour::sabara::cable::Menu;
namespace entry = tour::sabara::entry;
using enum v1::Event;
using enum festival::Choice;
constexpr std::array<itinerary::Record, 3> chapter{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const itinerary::Plan plan(chapter);
int readings = 0;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

History arrival(Amp amp, Exit exit, bool pedal, bool cable, Slot slot = Slot::Sunday) {
    const auto band = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                          .soundcheck(amp)
                          .reply(Reply::PromiseSaturday)
                          .duel(Result::Won, slot)
                          .finishOpening()
                          .leave(exit);
    auto history = recap::evidence(plan, band);
    if (pedal)
        history = history.record({Id::Pedal});
    if (cable)
        history = history.record({Id::Connector});
    const auto route = slot == Slot::Sunday ? booking::Route::Divinopolis : booking::Route::BeloHorizonte;
    return history.record({Id::Contract, int(route)}).record({Id::Depart});
}

// Observe the same conversation at multiple frames. An available cue is
// evidence of a rehearsal only, not an authorization to play a show.
void read(const auto &menu, const History &expected, const Note &note, bool rehearsed) {
    const auto before = expected.visit().value();
    const auto baseline = entry::project(expected, note);
    for (int i = 0; i < 3; ++i) {
        const auto view = entry::project(menu.history(), menu.record());
        const auto band = menu.history().visit().value();
        check(view == baseline && view.backstage && !view.rejectedMemory &&
                  menu.record().has_value() == note.has_value() && bool(view.rehearsal) == rehearsed &&
                  !view.countIn.empty() == rehearsed &&
                  (view.afternoon == entry::Afternoon::ExtraLia) == rehearsed,
              "The conversation invented or consumed Lia's rehearsal");
        check(bool(view.pedal) == before.hasPedal() &&
                  bool(view.writtenDeal) == before.liaWantsWrittenDeal() &&
                  band.owesJo() == before.owesJo() && band.hasConnector() == before.hasConnector() &&
                  band.date() == before.date() && band.balance() == before.balance() &&
                  std::ranges::equal(menu.history().events(), expected.events()),
              "A frame changed the equipment, agreement, favor or settled contract");
        ++readings;
    }
}

void cable(const History &paid, const Note &note, bool rehearsed) {
    const Favor reunion(paid, note);
    const Cable offer(reunion);
    check(reunion.finished() && !offer.finished(), "Expected no debt and a repaired cable");
    read(reunion, paid, note, rehearsed);
    read(offer, paid, note, rehearsed);
    for (bool lend : {false, true}) {
        auto menu = offer;
        const int row = lend ? 0 : 1;
        check(menu.choose(row), "Missing review");
        read(menu, paid, note, rehearsed);
        check(menu.back() && !menu.choice(), "Cancellation chose for the band");
        read(menu, paid, note, rehearsed);
        check(menu.choose(row) && menu.choose(1) && !menu.choose(1), "Loan confirmation repeated");
        read(menu, paid, note, rehearsed);
        if (lend) {
            auto leave = menu;
            check(leave.back() && !leave.returned(), "Back returned the cable");
            read(leave, paid, note, rehearsed);
            check(menu.choose(0) && menu.returned() && !menu.confirmReturn(true), "Inspection failed");
            read(menu, paid, note, rehearsed);
        }
        check(menu.choose(0) && menu.finished() && !menu.choose(0), "Cable menu reopened");
        read(menu, paid, note, rehearsed);
    }
}

void favor(const History &paid, const Note &note, bool rehearsed) {
    Favor menu(paid, note);
    check(!menu.finished() && paid.visit()->owesJo(), "Expected an outstanding favor");
    read(menu, paid, note, rehearsed);
    check(menu.choose(0), "Missing help review");
    read(menu, paid, note, rehearsed);
    check(menu.back(), "Cannot cancel help");
    read(menu, paid, note, rehearsed);
    auto deferred = menu;
    check(deferred.choose(1) && deferred.finished(), "Cannot defer help");
    read(deferred, paid, note, rehearsed);
    check(menu.choose(0) && menu.choose(1) && !menu.choose(1), "Repeated the favor");
    const auto helped = paid.record({Id::Reunion});
    check(!helped.visit()->owesJo() && paid.balance() == helped.balance() &&
              paid.visit()->date() == helped.visit()->date() &&
              entry::project(paid, note) == entry::project(helped, note),
          "Help after settlement changed the earlier contract or rehearsal");
    read(menu, helped, note, rehearsed);
    check(menu.choose(0) && menu.finished(), "Missing favor exit");
    const Cable noRepair(menu);
    check(noRepair.finished(), "Late help invented a repair");
    read(noRepair, helped, note, rehearsed);
}

void wrongMemory(const History &paid, const festival::Record &valid, const festival::Record &other) {
    const Cable visit(paid, valid);
    const auto &log = visit.history();
    for (int i = 0; i < 2; ++i) {
        const auto bad = entry::project(log, other);
        check(bad.rejectedMemory && !bad.missing.empty() && !bad.rehearsal && bad.countIn.empty(),
              "Foreign record supplied a count-in");
        bool refused = false;
        try {
            (void)Cable(log, other);
        } catch (const std::invalid_argument &) {
            refused = true;
        }
        check(refused, "An incompatible record replaced the active visit");
        read(visit, paid, valid, true);
    }
}

void run() {
    for (bool pedal : {false, true}) {
        const auto trip = arrival(Amp::Jo, Exit::LoadGear, pedal, true);
        const auto other = arrival(Amp::Own, Exit::SkipRadio, pedal, true);
        check(trip.balance() == other.balance(), "Need equal-cost trips for the identity check");
        const auto paid = trip.record({Id::Settlement});
        const auto lia = festival::Session(trip).choose(ExtraLia).record();
        cable(paid, lia, true);
        cable(paid, {}, false); // Identical history, but no independent rehearsal record.
        wrongMemory(paid, lia, festival::Session(other).choose(ExtraLia).record());
    }
    const auto waiting = arrival(Amp::Jo, Exit::Radio, false, false);
    const auto paid = waiting.record({Id::Settlement});
    favor(paid, festival::Session(waiting).choose(ExtraLia).record(), true);
    favor(paid, {}, false);

    const auto setup = festival::Session(waiting).choose(HelpJo);
    const auto afterSetup = setup.history().record({Id::Settlement});
    const Favor jo(afterSetup, setup.record());
    check(jo.finished() && Cable(jo).finished(), "Setup left another request");
    read(jo, afterSetup, setup.record(), false);

    // After a broken promise only BH remains. Neither returning a cable nor
    // helping Jo replaces Lia's written requirement with a rehearsal.
    cable(arrival(Amp::Own, Exit::SkipRadio, true, true, Slot::Saturday).record({Id::Settlement}), {}, false);
    favor(arrival(Amp::Jo, Exit::Radio, false, false, Slot::Saturday).record({Id::Settlement}), {}, false);
}
} // namespace

int main() try {
    run();
    std::cout << "Sabara: " << readings << " repeated reads across cable and favor transitions\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
