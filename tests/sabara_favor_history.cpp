#include "../src/game/sabara_favor.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using festival::Record;
using festival::Session;
using itinerary::Plan;
using riffstorm::stage::betim::sabara::Afternoon;
using riffstorm::stage::betim::sabara::Favor;
using tour::sabara::Menu;
using tour::sabara::Page;
using enum v1::Event;

constexpr std::array<itinerary::Record, 3> original{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
constexpr std::array<itinerary::Record, 3> other{
    {{Decision, int(Choice::Rehearse)}, {Garage, 81}, {Club, 80}}};
const Plan plan(original);
int checks = 0;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
    ++checks;
}

void reject(const History &history, const Record &wrong) {
    const auto before = history;
    try {
        (void)Menu(history, wrong);
    } catch (const std::invalid_argument &) {
        check(std::ranges::equal(before.events(), history.events()),
              "Rejected rehearsal changed a paid date");
        return;
    }
    throw std::runtime_error("Accepted the soundcheck from another trip or the opposite order");
}

History arrive(Route route, Amp source = Amp::Jo, Exit exit = Exit::Radio, Result result = Result::Won) {
    const auto slot = route == Route::Divinopolis || result == Result::Lost ? Slot::Sunday : Slot::Saturday;
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(source)
                             .reply(Reply::PromiseSaturday)
                             .duel(result, slot)
                             .finishOpening()
                             .leave(exit);
    return recap::evidence(plan, opening).record({Id::Contract, int(route)}).record({Id::Depart});
}

History reload(const History &history) {
    return History(plan).resume(history.events());
}

void unchanged(const History &saved, const History &read) {
    check(saved.balance() == read.balance() && std::ranges::equal(saved.events(), read.events()),
          "A menu interaction changed previous payments or decisions");
}

void unavailable(const History &history, Favor status, const std::optional<Record> &record = {}) {
    Menu menu(reload(history), record);
    check(menu.finished() && menu.count() == 0 && !menu.choose(0) && !menu.choose(1) && !menu.back() &&
              menu.scene().status == status && !menu.scene().help(),
          "The offer reappeared without debt or settlement");
    unchanged(history, menu.history());
}

void preserved(const Visit &before, const Visit &after) {
    check(before.owesJo() && !after.owesJo() && after.benchOpen() && !before.benchOpen(),
          "Helping Jo did not release the workbench");
    check(before.balance() == after.balance() && before.date() == after.date() &&
              before.ninaTrustDelta() == after.ninaTrustDelta() &&
              before.reputation() == after.reputation() && before.exitChoice() == after.exitChoice() &&
              before.hasPedal() == after.hasPedal() && before.hasConnector() == after.hasConnector() &&
              before.invitedByLia() == after.invitedByLia() &&
              before.liaWantsWrittenDeal() == after.liaWantsWrittenDeal() &&
              before.hasPracticeRecording() == after.hasPracticeRecording() &&
              before.answer() == after.answer() && before.liaDebuts() == after.liaDebuts(),
          "Help changed commission, terms, radio, rehearsal, equipment, trust or rematch rewards");
}

History deferred(const History &paid, const std::optional<Record> &record = {}) {
    Menu later(paid, record);
    check(later.page() == Page::Offer && later.choose(0) && later.page() == Page::Review && later.back() &&
              later.page() == Page::Offer && later.choose(1) && later.finished(),
          "Could not postpone the help after reviewing it");
    unchanged(paid, later.history());
    Menu menu(reload(later.history()), later.record());
    check(menu.choose(0) && menu.choose(0) && menu.page() == Page::Offer && menu.choose(0) &&
              menu.page() == Page::Review,
          "Could not revisit review after reopening");
    unchanged(paid, menu.history());
    const auto pending = menu.scene();
    check(menu.choose(1) && menu.page() == Page::Done && !menu.choose(1) &&
              menu.scene().status == Favor::PaidSabara && menu.scene().afternoon == pending.afternoon &&
              menu.scene().lia == pending.lia && menu.record().has_value() == record.has_value(),
          "Help erased a previous choice or ran twice");
    const auto &saved = menu.history();
    const auto rows = saved.events();
    check(rows.size() == paid.events().size() + 1 &&
              std::ranges::equal(paid.events(), rows.first(rows.size() - 1)) &&
              rows.back().command == events::Command{Id::Reunion} && rows.back().delta == 0,
          "The controller must only append a no-cost Reunion after settlement");
    preserved(paid.visit().value(), saved.visit().value());
    if (record) {
        const auto session = Session::resume(saved, menu.record().value());
        check(session.liaEncorePossible() && menu.scene().afternoon == Afternoon::ExtraLia,
              "Sabara replaced the earlier extra soundcheck");
        unchanged(saved, session.history());
    }
    check(menu.back() && menu.finished(), "Could not leave the outcome");
    const auto replay = reload(saved).record({Id::Reunion});
    unchanged(saved, replay);
    unavailable(replay, Favor::PaidSabara, record);
    return replay;
}

void festivalOrder() {
    const auto trip = arrive(Route::Divinopolis);
    const auto jo = Session(trip).choose(festival::Choice::HelpJo);
    const auto lia = Session(trip).choose(festival::Choice::ExtraLia);
    unavailable(jo.history(), Favor::BeforeShow, jo.record());
    unavailable(lia.history(), Favor::BeforeShow, lia.record());
    const auto early = jo.history().record({Id::Settlement});
    unavailable(early, Favor::PaidDivinopolis, jo.record());
    unavailable(early, Favor::PaidDivinopolis);
    const auto paid = lia.history().record({Id::Settlement});
    const auto late = deferred(paid, lia.record());
    const auto first = early.events().last(2);
    const auto second = late.events().last(2);
    check(first[0].command.id == Id::Reunion && first[1].command.id == Id::Settlement &&
              second[0].command.id == Id::Settlement && second[1].command.id == Id::Reunion &&
              early.balance() == 115'000 && late.balance() == early.balance() &&
              early.visit()->ninaTrustDelta() == 5 && late.visit()->ninaTrustDelta() == 5,
          "Two legitimate orders must remain distinct at the same balance and trust");
    reject(early, lia.record());
    reject(late, jo.record());
    reject(paid, jo.record());

    // The saved rows alone do not prove the extra soundcheck.
    const auto unknown = deferred(paid);
    check(Menu(unknown).scene().afternoon == Afternoon::Pending,
          "Invented a rehearsal because the early reunion was absent");

    const auto alternate = History(Plan(other)).resume(trip.events());
    unchanged(trip, alternate);
    check(alternate.visit()->journey().chapter() != trip.visit()->journey().chapter(),
          "The control case needs another v1 origin at the same closing balance");
    const auto foreign = Session(alternate).choose(festival::Choice::ExtraLia);
    reject(History(plan), foreign.record());
    reject(trip, foreign.record());
    reject(trip, jo.record());
    reject(jo.history(), lia.record());
    reject(paid, foreign.record());
    reject(late, foreign.record());
    reject(alternate.record({Id::Settlement}), lia.record());
    reject(arrive(Route::BeloHorizonte).record({Id::Settlement}), lia.record());

    for (const auto amp : {Amp::Own, Amp::Jo}) {
        const auto noDebt =
            arrive(Route::Divinopolis, amp, amp == Amp::Own ? Exit::SkipRadio : Exit::LoadGear);
        const auto rehearsal = Session(noDebt).choose(festival::Choice::ExtraLia);
        const auto settled = noDebt.record({Id::Settlement});
        unavailable(settled, amp == Amp::Own ? Favor::OwnGear : Favor::PaidBetim, rehearsal.record());
        check(Menu(settled, rehearsal.record()).scene().afternoon == Afternoon::ExtraLia,
              "An unavailable offer hid the confirmed rehearsal");
        reject(paid, rehearsal.record());
    }
}

void beloHorizonte() {
    const auto paid = arrive(Route::BeloHorizonte).record({Id::Settlement});
    const auto final = deferred(paid);
    check(final.visit()->ninaTrustDelta() == -10 && final.visit()->liaWantsWrittenDeal() &&
              final.visit()->date()->receipt()->result() == 25'200 &&
              final.visit()->exitChoice() == Exit::Radio,
          "The earned fee or broken promise changed in Sabara");
    for (auto outcome : {Result::Lost, Result::Won}) {
        const auto loss = arrive(Route::BeloHorizonte, Amp::Jo, Exit::Radio, Result::Lost)
                              .record({Id::Settlement})
                              .record({Id::Rematch, 3, 4, int(outcome)});
        const auto later = deferred(loss);
        check(later.visit()->hasPracticeRecording() == (outcome == Result::Lost) &&
                  later.visit()->invitedByLia() == (outcome == Result::Won),
              "Later help changed the rematch outcome");
    }
    unavailable(arrive(Route::BeloHorizonte, Amp::Own).record({Id::Settlement}), Favor::OwnGear);
    unavailable(arrive(Route::BeloHorizonte, Amp::Jo, Exit::LoadGear).record({Id::Settlement}),
                Favor::PaidBetim);
}
} // namespace

int main() try {
    festivalOrder();
    beloHorizonte();
    std::cout << "Sabara favor history: " << checks
              << " checks, both orders, postponement, replay and foreign records.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}