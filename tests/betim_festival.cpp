#include "../src/game/betim_festival.h"
#include "../src/career/betim_recap.h"
#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using itinerary::Plan;
using tour::festival::Command;
using tour::festival::Controller;
using tour::festival::Page;
using enum v1::Event;
using enum itinerary::Transport;
constexpr std::array<itinerary::Record, 3> promotion{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

void check(bool condition, const char *message) {
    if (!condition)
        throw std::runtime_error(message);
}

void reject(auto work) {
    try {
        work();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Accepted an unavailable festival action");
}

void same(const Controller &stage, const History &saved) {
    check(std::ranges::equal(stage.history().events(), saved.events()) &&
              stage.balance() == saved.balance() && stage.visit().owesJo() == saved.visit()->owesJo() &&
              stage.visit().date() == saved.visit()->date(),
          "Festival navigation changed the history");
}

void page(Controller &stage, Page expected, Command first, Command second = Command::None) {
    const int count = first == Command::None ? 0 : second == Command::None ? 1 : 2;
    check(stage.page() == expected && stage.count() == count && stage.command(0) == first &&
              stage.command(1) == second && !stage.choose(-1) && !stage.choose(count),
          "Unexpected festival action");
}

History table(const Plan &plan, itinerary::Transport transport, Amp amp, Reply reply, Exit exit,
              Slot slot = Slot::Sunday) {
    const auto visit = Visit(plan.choose(transport))
                           .soundcheck(amp)
                           .reply(reply)
                           .duel(Result::Won, slot)
                           .finishOpening()
                           .leave(exit);
    return recap::evidence(plan, visit);
}

History arrive(const History &receipt, Route route = Route::Divinopolis) {
    return receipt.record({Id::Contract, int(route)}).record({Id::Depart});
}

void pending(const Plan &plan, Reply reply) {
    const auto arrived = arrive(table(plan, LeaveWithBeto, Amp::Jo, reply, Exit::Radio));
    const auto before = arrived.visit().value();
    check(before.owesJo() && !before.benchOpen() && before.balance() == 80'000 &&
              before.ninaTrustDelta() == (reply == Reply::PromiseSaturday ? 5 : 0),
          "Wrong pending favor fixture");
    Controller stage(arrived);
    page(stage, Page::Setup, Command::Review);
    check(stage.extraSoundcheckPossible(), "Spent the slot without helping Jo");
    check(stage.choose(0), "Cannot inspect the offer");
    page(stage, Page::Confirm, Command::Back, Command::HelpJo);
    check(stage.extraSoundcheckPossible() && stage.choose(0), "Cannot decline the confirmation");
    same(stage, arrived);

    // No command records a completed extra soundcheck with Lia. Back can
    // only defer this decision. It cannot grant a future encore or clear debt.
    check(stage.choose(0) && stage.back() && stage.back(), "Cannot defer stage setup");
    page(stage, Page::Exit, Command::None);
    same(stage, arrived);
    Controller again(History(plan).resume(stage.history().events()));
    page(again, Page::Setup, Command::Review);
    check(again.extraSoundcheckPossible() && again.visit().owesJo(), "Reopening invented a choice");

    check(again.choose(0) && again.choose(1), "Failed to confirm setup");
    page(again, Page::Helped, Command::Done);
    const auto after = again.visit();
    const auto saved = again.history();
    const auto rows = saved.events();
    check(rows.size() == arrived.events().size() + 1 &&
              std::ranges::equal(rows.first(rows.size() - 1), arrived.events()) &&
              rows.back().command == events::Command{Id::Reunion} && rows.back().delta == 0 &&
              saved.balance() == arrived.balance(),
          "Setup charged a fare, paid a show or rewrote previous choices");
    check(!again.extraSoundcheckPossible() && !after.owesJo() && after.benchOpen() &&
              after.date() == before.date() && after.reputation() == before.reputation() &&
              after.exitChoice() == Exit::Radio && after.liaDebuts() &&
              after.ninaTrustDelta() == before.ninaTrustDelta(),
          "Setup must occupy only the extra slot and repay the favor");
    check(!again.choose(1) && again.choose(0) && !again.back(), "Repeated the confirmation");
    same(again, saved);

    const auto replay = History(plan).resume(rows).record({Id::Reunion});
    Controller reopened(replay);
    page(reopened, Page::Helped, Command::Done);
    check(!reopened.extraSoundcheckPossible() && !reopened.choose(1), "Reopened the same afternoon");
    same(reopened, saved);
    // A cleared debt does not authorize a retroactive Betim purchase.
    reject([&] { (void)replay.record({Id::Connector}); });
}

void freeAfternoon(const History &arrived) {
    Controller stage(arrived);
    page(stage, Page::Free, Command::Done);
    check(stage.extraSoundcheckPossible() && !stage.visit().owesJo() && stage.visit().benchOpen() &&
              !stage.choose(1) && stage.choose(0),
          "A debt-free band was offered a fictitious debt");
    same(stage, arrived);
    reject([&] { (void)arrived.record({Id::Reunion}); });
}

void boundaries(const Plan &plan) {
    // Reunion is also used in Sabara. It proves today's setup only when a
    // Divinopolis date has started and its performance is still unpaid.
    const auto sunday = table(plan, LeaveWithBeto, Amp::Jo, Reply::PromiseSaturday, Exit::Radio);
    const auto signedDate = sunday.record({Id::Contract, int(Route::Divinopolis)});
    for (std::size_t n = 0; n <= signedDate.events().size(); ++n) {
        const auto early = History(plan).resume(signedDate.events().first(n));
        reject([&] { (void)Controller(early); });
    }
    const auto paid = arrive(sunday).record({Id::Settlement});
    reject([&] { (void)Controller(paid); });
    reject([&] { (void)Controller(paid.record({Id::Reunion})); });
    reject([&] { (void)Controller(arrive(sunday).record({Id::Reunion}).record({Id::Settlement})); });
    const auto saturday =
        table(plan, LeaveWithBeto, Amp::Jo, Reply::RehearseWithLia, Exit::Radio, Slot::Saturday);
    reject([&] { (void)Controller(arrive(saturday, Route::SeteLagoas)); });
    reject([&] { (void)Controller(arrive(saturday, Route::BeloHorizonte)); });
    const auto declined = saturday.record({Id::Contract, int(Route::Decline)});
    reject([&] { (void)Controller(declined); });
    reject([&] { (void)Controller(declined.record({Id::Reunion})); });
}
} // namespace

int main() {
    try {
        const Plan plan(promotion);
        for (auto reply : {Reply::PromiseSaturday, Reply::RehearseWithLia}) {
            pending(plan, reply);
            freeAfternoon(arrive(table(plan, LeaveWithBeto, Amp::Jo, reply, Exit::LoadGear)));
            freeAfternoon(arrive(table(plan, Van, Amp::Own, reply, Exit::Radio)));
            freeAfternoon(arrive(table(plan, LeaveWithBeto, Amp::Own, reply, Exit::SkipRadio)));
        }
        boundaries(plan);
        std::cout
            << "Festival OK: 2 pending favors, 6 free afternoons, 15 rejected histories, no extra charges\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
