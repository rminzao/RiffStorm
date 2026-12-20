#include "../src/game/festival_menu.h"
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
using festival::Session;
using itinerary::Plan;
using tour::festival::Menu;
using enum festival::Choice;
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

void same(const Menu &menu, const History &saved) {
    const auto &session = menu.session();
    check(std::ranges::equal(session.history().events(), saved.events()) &&
              session.balance() == saved.balance() && session.visit().owesJo() == saved.visit()->owesJo() &&
              session.visit().date() == saved.visit()->date(),
          "Festival navigation changed the history");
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
    Menu stage{Session(arrived)};
    check(stage.count() == 2 && stage.choose(0) && stage.review() == HelpJo && stage.choose(0),
          "Cannot inspect and decline the setup");
    same(stage, arrived);
    check(stage.choose(0) && stage.back() && stage.back() && stage.finished(), "Cannot defer setup");
    same(stage, arrived);
    Menu again{Session(History(plan).resume(stage.session().history().events()))};
    check(again.session().canChoose(ExtraLia) && again.session().visit().owesJo(),
          "Reopening invented a choice");
    check(again.choose(0) && again.choose(1) && again.count() == 1, "Failed to confirm setup");
    const auto after = again.session().visit();
    const auto saved = again.session().history();
    const auto rows = saved.events();
    check(rows.size() == arrived.events().size() + 1 &&
              std::ranges::equal(rows.first(rows.size() - 1), arrived.events()) &&
              rows.back().command == events::Command{Id::Reunion} && rows.back().delta == 0 &&
              saved.balance() == arrived.balance(),
          "Setup charged a fare, paid a show or rewrote previous choices");
    check(!again.session().canChoose(ExtraLia) && !after.owesJo() && after.benchOpen() &&
              after.date() == before.date() && after.reputation() == before.reputation() &&
              after.exitChoice() == Exit::Radio && after.liaDebuts() &&
              after.ninaTrustDelta() == before.ninaTrustDelta(),
          "Setup must occupy only the extra slot and repay the favor");
    check(!again.choose(1) && again.choose(0) && !again.back(), "Repeated the confirmation");
    same(again, saved);

    const auto replay = History(plan).resume(rows).record({Id::Reunion});
    Menu reopened{Session::resume(replay, again.session().record())};
    check(reopened.session().choice() == HelpJo && !reopened.session().canChoose(ExtraLia) &&
              !reopened.choose(1),
          "Reopened the same afternoon");
    // Identical arrival events do not prove Lia's choice without its Record.
    auto lia = Session(arrived).choose(ExtraLia);
    reject([&] { (void)Session::resume(replay, lia.record()); });
    check(lia.visit().owesJo() && !lia.canChoose(HelpJo), "Accepted two simultaneous decisions");
    same(reopened, saved);
    // A cleared debt does not authorize a retroactive Betim purchase.
    reject([&] { (void)replay.record({Id::Connector}); });
}

void freeAfternoon(const History &arrived) {
    Menu stage{Session(arrived)};
    check(stage.count() == 1 && stage.session().canChoose(ExtraLia) && !stage.session().canChoose(HelpJo) &&
              !stage.session().visit().owesJo() && stage.session().visit().benchOpen() && !stage.choose(1) &&
              stage.choose(0) && stage.review() == ExtraLia,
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
        reject([&] { (void)Session(early); });
    }
    const auto paid = arrive(sunday).record({Id::Settlement});
    reject([&] { (void)Session(paid); });
    reject([&] { (void)Session(paid.record({Id::Reunion})); });
    reject([&] { (void)Session(arrive(sunday).record({Id::Reunion}).record({Id::Settlement})); });
    const auto saturday =
        table(plan, LeaveWithBeto, Amp::Jo, Reply::RehearseWithLia, Exit::Radio, Slot::Saturday);
    reject([&] { (void)Session(arrive(saturday, Route::SeteLagoas)); });
    reject([&] { (void)Session(arrive(saturday, Route::BeloHorizonte)); });
    const auto declined = saturday.record({Id::Contract, int(Route::Decline)});
    reject([&] { (void)Session(declined); });
    reject([&] { (void)Session(declined.record({Id::Reunion})); });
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
