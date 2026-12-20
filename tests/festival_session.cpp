#include "../src/career/festival_session.h"
#include "../src/career/betim_recap.h"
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
using enum itinerary::Transport;
using enum v1::Event;

constexpr std::array<itinerary::Record, 3> first{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
constexpr std::array<itinerary::Record, 3> other{
    {{Decision, int(Choice::Rehearse)}, {Garage, 81}, {Club, 80}}};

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
    throw std::runtime_error("Accepted a conflicting or unrelated festival decision");
}

History trip(const Plan &plan, itinerary::Transport transport, Amp amp, Exit exit,
             Reply answer = Reply::PromiseSaturday, booking::Route route = booking::Route::Divinopolis) {
    const auto paid = Visit(plan.choose(transport))
                          .soundcheck(amp)
                          .reply(answer)
                          .duel(Result::Won, Slot::Sunday)
                          .finishOpening()
                          .leave(exit);
    return recap::evidence(plan, paid).record({Id::Contract, int(route)}).record({Id::Depart});
}

void same(const Session &result, const Session &expected) {
    check(std::ranges::equal(result.history().events(), expected.history().events()) &&
              result.choice() == expected.choice() && result.balance() == expected.balance() &&
              result.liaEncorePossible() == expected.liaEncorePossible() &&
              result.visit().owesJo() == expected.visit().owesJo(),
          "Resuming an afternoon changed its decision");
}

void unchanged(const Session &result, const History &arrival) {
    const auto before = arrival.visit().value();
    const auto after = result.visit();
    check(result.balance() == arrival.balance() && after.date() == before.date() &&
              after.exitChoice() == before.exitChoice() && after.reputation() == before.reputation() &&
              after.ninaTrustDelta() == before.ninaTrustDelta() && after.liaDebuts() == before.liaDebuts() &&
              after.slot() == before.slot() && after.hasPedal() == before.hasPedal() && !after.invitedByLia(),
          "Changed the radio, premiere, earnings, guitar, promise or rematch");
}

void options(const History &arrival) {
    const Session open(arrival);
    const bool owes = arrival.visit()->owesJo();
    check(!open.choice() && !open.liaEncorePossible() && open.canChoose(HelpJo) == owes &&
              open.canChoose(ExtraLia) && !open.canChoose(festival::Choice(22)),
          "Wrong festival options");
    reject([&] { (void)open.choose(festival::Choice(22)); });
    reject([&] { (void)open.record(); });

    const auto lia = open.choose(ExtraLia);
    check(lia.choice() == ExtraLia && lia.liaEncorePossible() && lia.visit().owesJo() == owes &&
              !lia.canChoose(HelpJo) && !lia.canChoose(ExtraLia) &&
              std::ranges::equal(lia.history().events(), arrival.events()),
          "Extra soundcheck paid a favor or changed the event format");
    unchanged(lia, arrival);
    same(lia.choose(ExtraLia), lia);
    same(open.resume(lia.record()), lia);
    same(lia.resume(lia.record()), lia);
    reject([&] { (void)lia.choose(HelpJo); });
    check(!open.choice() && open.visit().owesJo() == owes, "Choosing mutated the source");
    if (!owes) {
        reject([&] { (void)open.choose(HelpJo); });
        return;
    }

    const auto jo = open.choose(HelpJo);
    const auto rows = jo.history().events();
    check(jo.choice() == HelpJo && !jo.liaEncorePossible() && !jo.visit().owesJo() &&
              jo.visit().benchOpen() && !jo.canChoose(HelpJo) && !jo.canChoose(ExtraLia) &&
              rows.size() == arrival.events().size() + 1 &&
              rows.back().command == events::Command{Id::Reunion} && rows.back().delta == 0 &&
              std::ranges::equal(rows.first(rows.size() - 1), arrival.events()),
          "Setup failed to record exactly one Reunion");
    unchanged(jo, arrival);
    same(jo.choose(HelpJo), jo);
    same(Session::resume(arrival, jo.record()), jo);
    same(Session::resume(jo.history(), jo.record()), jo);
    reject([&] { (void)Session(jo.history()); });
    reject([&] { (void)jo.choose(ExtraLia); });
    reject([&] { (void)jo.resume(lia.record()); });
    reject([&] { (void)lia.resume(jo.record()); });
    reject([&] { (void)Session::resume(jo.history(), lia.record()); });
    reject([&] { (void)Session::resume(arrival.record({Id::Settlement}), jo.record()); });
    const auto paid = jo.history().record({Id::Settlement});
    const auto after = Session::resume(paid, jo.record());
    check(after.visit().date()->receipt() && after.balance() == paid.balance() &&
              !after.liaEncorePossible() && !after.visit().owesJo(),
          "Reopening lost the completed setup");
}

void origins(const Plan &plan) {
    const auto source = trip(plan, LeaveWithBeto, Amp::Jo, Exit::Radio);
    const auto lia = Session(source).choose(ExtraLia);
    const auto memory = lia.record();
    for (std::size_t n = 0; n < source.events().size(); ++n) {
        const auto partial = History(plan).resume(source.events().first(n));
        reject([&] { (void)Session(partial); });
        reject([&] { (void)Session::resume(partial, memory); });
    }
    const auto bh = trip(plan, LeaveWithBeto, Amp::Jo, Exit::Radio, Reply::PromiseSaturday,
                         booking::Route::BeloHorizonte);
    reject([&] { (void)Session(bh); });
    reject([&] { (void)Session::resume(bh, memory); });
    reject([&] { (void)Session(source.record({Id::Settlement})); });

    // All three of these pay exactly the same. The first two change facts
    // inside Betim, the third changes v1 alone, including its cash-neutral origin.
    const auto differentReply = trip(plan, LeaveWithBeto, Amp::Jo, Exit::Radio, Reply::RehearseWithLia);
    const auto differentExit = trip(plan, LeaveWithBeto, Amp::Jo, Exit::LoadGear);
    const auto differentBand = History(Plan(other)).resume(source.events());
    for (const auto *wrong : {&differentReply, &differentExit, &differentBand}) {
        check(wrong->balance() == source.balance(), "Need equal cash to test identity");
        reject([&] { (void)Session::resume(*wrong, memory); });
    }
    check(std::ranges::equal(source.events(), differentBand.events()), "Need identical trip events");

    // No UUID exists in History. Another object with ALL the same facts is
    // indistinguishable from a reopened copy of this band.
    const auto twin = History(Plan(first)).resume(source.events());
    same(Session::resume(twin, memory), lia);
    check(!Session(twin).choice(), "Inferred an extra soundcheck without its separate record");
}
} // namespace

int main() {
    try {
        const Plan plan(first);
        for (auto answer : {Reply::PromiseSaturday, Reply::RehearseWithLia}) {
            options(trip(plan, LeaveWithBeto, Amp::Jo, Exit::Radio, answer));
            options(trip(plan, LeaveWithBeto, Amp::Jo, Exit::LoadGear, answer));
            options(trip(plan, Van, Amp::Own, Exit::Radio, answer));
            options(trip(plan, LeaveWithBeto, Amp::Own, Exit::SkipRadio, answer));
        }
        origins(plan);
        std::cout
            << "Festival memory OK: 8 arrivals, 10 choices, origin and conflict checks, identical twin\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
