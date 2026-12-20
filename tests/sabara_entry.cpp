#include "../src/game/sabara_entry.h"
#include "../src/career/betim_recap.h"
#include "../src/stage/festival.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using events::History;
using events::Id;
using tour::sabara::entry::Afternoon;
using tour::sabara::entry::project;
using tour::sabara::entry::View;
using enum v1::Event;
using enum booking::Route;
using enum festival::Choice;
namespace stage = riffstorm::stage::betim;
constexpr std::array<itinerary::Record, 3> opening{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const itinerary::Plan plan(opening);
int checks = 0;

void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}

History table(Amp amp, Exit exit, Slot slot, Reply reply = Reply::PromiseSaturday,
              Result result = Result::Won) {
    const auto band = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                          .soundcheck(amp)
                          .reply(reply)
                          .duel(result, slot)
                          .finishOpening()
                          .leave(exit);
    return recap::evidence(plan, band);
}

History sign(const History &desk, booking::Route route) {
    return desk.record({Id::Contract, int(route)});
}

View read(const History &history, const std::optional<festival::Record> &record = {}) {
    const auto before = history;
    const auto result = project(history, record);
    check(std::ranges::equal(history.events(), before.events()) && history.balance() == before.balance() &&
              result == project(History(plan).resume(before.events()), record),
          "Projection mutated the tour or depended on UI state");
    check(!result.rehearsal || (result.backstage && !result.writtenDeal && !result.rejectedMemory &&
                                result.afternoon == Afternoon::ExtraLia),
          "An invitation or a written agreement was inferred");
    return result;
}

void noCue(const View &view) {
    check(!view.rehearsal && view.countIn.empty(), "An unproven rehearsal got a cue");
}

void soundcheck(const History &trip, bool pedal) {
    const festival::Session arrival(trip);
    const auto advice = stage::festival::frame(arrival, ExtraLia).line;
    const auto record = arrival.choose(ExtraLia).record();
    check(read(trip, record) == View{}, "An unpaid show opened the dressing room");
    const auto paid = trip.record({Id::Settlement});
    const auto unknown = read(paid);
    noCue(unknown);
    check(unknown.backstage && !unknown.rejectedMemory && unknown.afternoon == Afternoon::Pending &&
              !unknown.missing.empty() && bool(unknown.pedal) == pedal,
          "An absent record hid equipment or confirmed a rehearsal");
    const auto known = read(paid, record);
    check(known.rehearsal && known.rehearsal.role.starts_with("LIA") &&
              known.rehearsal == stage::sabara::prepare(paid, record).rehearsal &&
              bool(known.pedal) == pedal && known.missing.empty() &&
              known.countIn.find("Três vazio") != known.countIn.npos &&
              known.countIn.find("quatro") != known.countIn.npos &&
              (known.countIn.find("pedal") != known.countIn.npos) == pedal &&
              advice.speech.find("três vazio") != advice.speech.npos &&
              (advice.continuation.find("pedal") != advice.continuation.npos) == pedal &&
              !paid.visit()->invitedByLia(),
          "Reminder disagrees with the recorded afternoon and installed gear");

    if (paid.visit()->owesJo()) {
        const auto helpedLater = paid.record({Id::Reunion});
        check(!helpedLater.visit()->owesJo() && read(helpedLater, record) == known &&
                  read(helpedLater) == unknown,
              "Sabara help replaced Lia's earlier choice");
        const auto setup = arrival.choose(HelpJo);
        const auto helpedAtFestival = setup.history().record({Id::Settlement});
        const auto jo = read(helpedAtFestival, setup.record());
        noCue(jo);
        check(jo.backstage && jo.afternoon == Afternoon::HelpedJo && !jo.rejectedMemory &&
                  jo.missing.empty() && read(helpedAtFestival) == jo,
              "Setup needs no inferred rehearsal");
        const auto incompatible = read(helpedAtFestival, record);
        noCue(incompatible);
        check(incompatible.rejectedMemory && !incompatible.missing.empty() &&
                  incompatible.afternoon == Afternoon::HelpedJo &&
                  read(helpedLater, setup.record()).rejectedMemory,
              "A conflicting record overruled the order of setup and payment");
    }
}

void compareRoutes() {
    const auto owed = sign(table(Amp::Jo, Exit::Radio, Slot::Sunday), Divinopolis).record({Id::Depart});
    const auto own = sign(table(Amp::Own, Exit::Radio, Slot::Sunday, Reply::RehearseWithLia), Divinopolis)
                         .record({Id::Depart});
    const auto pedal = sign(table(Amp::Jo, Exit::LoadGear, Slot::Sunday).record({Id::Pedal}), Divinopolis)
                           .record({Id::Depart});
    soundcheck(owed, false);
    soundcheck(own, false);
    soundcheck(pedal, true);
    const auto foreign = festival::Session(own).choose(ExtraLia).record();
    const auto wrong = read(owed.record({Id::Settlement}), foreign);
    noCue(wrong);
    check(owed.balance() == own.balance() && wrong.rejectedMemory && !wrong.missing.empty(),
          "Equal balances do not prove the same afternoon");

    const auto broken = table(Amp::Jo, Exit::Radio, Slot::Saturday);
    check(!broken.visit()->canChoose(Divinopolis) && !broken.visit()->canChoose(SeteLagoas),
          "A broken Saturday promise kept an outside referral");
    const auto home = read(sign(broken, Decline));
    noCue(home);
    check(!home.backstage && home.writtenDeal, "A garage tape booked a show or erased Lia's request");
    const auto bh = sign(broken, BeloHorizonte).record({Id::Depart}).record({Id::Settlement});
    const auto request = read(bh);
    noCue(request);
    check(request.backstage && request.writtenDeal && request.writtenDeal.role.starts_with("LIA") &&
              request.writtenDeal.speech.find("escrito") != request.writtenDeal.speech.npos &&
              read(bh.record({Id::Reunion})) == request,
          "Helping Jo erased the broken promise");
    const auto bad = read(bh, foreign);
    noCue(bad);
    check(bad.rejectedMemory && bad.writtenDeal == request.writtenDeal,
          "A foreign rehearsal overwrote Lia's terms");

    const auto lost = table(Amp::Own, Exit::SkipRadio, Slot::Sunday, Reply::PromiseSaturday, Result::Lost);
    const auto dario = sign(lost, BeloHorizonte).record({Id::Depart}).record({Id::Settlement});
    const auto noPromise = read(dario);
    noCue(noPromise);
    check(noPromise.backstage && !noPromise.writtenDeal && !dario.visit()->invitedByLia(),
          "Losing the duel counted as breaking a promise or winning a rematch");

    const auto beto = table(Amp::Own, Exit::SkipRadio, Slot::Saturday, Reply::RehearseWithLia);
    const auto gate = sign(beto.record({Id::Pedal}), SeteLagoas).record({Id::Depart});
    check(read(gate) == View{}, "Stopping at the ticket desk reached Sabara");
    // Only the synthetic post-show fixture has an explicitly audited empty gate.
    const auto paid = read(gate.record({Id::Settlement, 0}));
    noCue(paid);
    check(paid.backstage && paid.pedal && !paid.writtenDeal && paid.afternoon == Afternoon::NotApplicable,
          "A volume pedal or Beto's referral invented an afternoon with Lia");
}
} // namespace

int main() try {
    check(read(History(plan)) == View{}, "Empty history opened Sabara");
    compareRoutes();
    std::cout << "Sabara entry: " << checks << " read-only checks passed.\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
