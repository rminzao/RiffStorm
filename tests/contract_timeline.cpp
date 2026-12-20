#include "../src/career/contract_timeline.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using namespace career::betim::timeline;
using booking::Route;
using events::History;
using events::Id;
using festival::Session;
using itinerary::Plan;
using enum v1::Event;

constexpr std::array<itinerary::Record, 4> milestones{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, upgradeCost}, {Club, 90}}};
const Plan plan(milestones);
int checks = 0;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
    ++checks;
}

void invalid(const History &history, const festival::Record &foreign) {
    try {
        (void)project(history, foreign);
    } catch (const std::invalid_argument &) {
        ++checks;
        return;
    }
    throw std::runtime_error("Accepted an uncommitted or conflicting afternoon");
}

int count(const View &story, Moment part) {
    return int(std::ranges::count(story.order, part, &Step::moment));
}

View replay(const History &log, const std::optional<festival::Record> &record = {}) {
    const auto current = project(log, record);
    const auto saved = History(plan).resume(log.events()).resume(log.events());
    check(project(saved, record) == current && current.balance == log.balance(),
          "Reopening duplicated a show or changed cash");
    std::size_t old = 0, next = 0;
    for (const auto &step : current.order) {
        if (const auto first = std::get_if<itinerary::Record>(&step.source)) {
            check(old < milestones.size() && *first == milestones[old++] && next == 0 &&
                      step.place == Place::Contagem,
                  "Original show order changed");
        } else if (const auto event = std::get_if<events::Event>(&step.source)) {
            check(old == milestones.size() && next < log.events().size() && *event == log.events()[next++],
                  "Inserted, reordered or relabelled a ledger event");
        } else {
            check(record && next && log.events()[next - 1].command.id == Id::Depart &&
                      std::get<festival::Choice>(step.source) == festival::Choice::ExtraLia,
                  "Soundcheck was not anchored to the confirmed departure");
        }
    }
    check(old == milestones.size() && next == log.events().size(), "Lost a source fact");
    const auto band = log.visit().value();
    check(current.contagem == plan.chapter() && current.contagem->chemistry == 75 &&
              current.transport == band.journey().transport() &&
              (current.favor == Favor::Pending) == band.owesJo(),
          "Career, loan or chemistry changed");
    return current;
}

History opening(Slot slot, Reply answer = Reply::PromiseSaturday, Amp amp = Amp::Jo, Exit exit = Exit::Radio,
                Result result = Result::Won) {
    const auto visit = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                           .soundcheck(amp)
                           .reply(answer)
                           .duel(result, slot)
                           .finishOpening()
                           .leave(exit);
    return recap::evidence(plan, visit);
}

History arrive(const History &table, Route route) {
    const auto signedDate = table.record({Id::Contract, int(route)});
    const auto before = replay(signedDate);
    check(before.contract == Contract::Signed && before.route == route && !before.receipt &&
              before.documentedShows == 3 && before.afternoon == Afternoon::NotApplicable,
          "Signing caused travel, festival or payment");
    const auto trip = signedDate.record({Id::Depart});
    const auto reached = replay(trip);
    check(reached.contract == Contract::AwaitingSettlement && !reached.receipt &&
              !count(reached, Moment::ShowNight) && reached.documentedShows == 3,
          "Travel was counted as a performance");
    return trip;
}

void beforeContract() {
    for (std::size_t size = 0; size <= milestones.size(); ++size) {
        const Plan source(std::span<const itinerary::Record>(milestones).first(size));
        const auto story = project(source);
        check(story.order.size() == size && story.documentedShows == source.shows() &&
                  story.balance == 100 * source.balance() && !story.ninaTrustDelta && !story.liaDebut &&
                  story.favor == Favor::Unknown && !story.route && !story.receipt,
              "Projected later decisions onto Contagem");
    }
    const auto missing = project(History(plan));
    check(!missing.contagem && missing.order.empty() && missing.balance == 62'900,
          "An empty Betim log guessed a v1 story");
    const auto drive = History(plan).record({Id::Transport, int(itinerary::Transport::Van)});
    check(replay(drive).favor == Favor::Unknown && replay(drive).balance == 56'900,
          "A transport option became a loan");
    const auto vanAmp = replay(drive.record({Id::Amp, int(Amp::Own)}));
    check(vanAmp.order.back().place == Place::Betim && vanAmp.favor == Favor::OwnGear,
          "The van arrived at the wrong soundcheck");
    const auto table = opening(Slot::Sunday);
    for (auto amp : {Amp::Own, Amp::Jo}) {
        const auto collection = History(plan)
                                    .record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
                                    .record({Id::Amp, int(amp)});
        check(replay(collection).order.back().place == Place::Contagem,
              "The pickup at Beto's bar moved to the festival");
    }
    const auto rows = table.events();
    for (std::size_t n = 1; n <= rows.size(); ++n) {
        const auto state = replay(History(plan).resume(rows.first(n)));
        check(state.favor == (n < 2 ? Favor::Unknown : Favor::Pending) &&
                  state.answer.has_value() == (n >= 3) && state.assigned.has_value() == (n >= 4) &&
                  state.ninaTrustDelta.has_value() == (n >= 4) && state.liaDebut.has_value() == (n >= 5) &&
                  count(state, Moment::SundayOpening) == int(n >= 5) &&
                  state.documentedShows == (n >= 5 ? 3 : 2) && state.contract == Contract::None,
              "Scheduled Sunday confused with a played opening");
    }
    const auto sunday = replay(table);
    check(sunday.ninaTrustDelta == 5 && sunday.liaDebut == true && !sunday.writtenDealRequested &&
              sunday.favor == Favor::Pending,
          "Lost a kept promise or the separate amp debt");
    const auto saturday = replay(opening(Slot::Saturday));
    check(saturday.ninaTrustDelta == -10 && saturday.liaDebut == false && saturday.writtenDealRequested &&
              count(saturday, Moment::SaturdayOpening) == 1 && !count(saturday, Moment::SundayOpening),
          "Saturday did not preserve the broken promise");
    const auto loaded = opening(Slot::Sunday, Reply::RehearseWithLia, Amp::Jo, Exit::LoadGear)
                            .record({Id::Connector})
                            .record({Id::DeclineDario})
                            .record({Id::Pedal});
    check(replay(loaded).favor == Favor::PaidBetim && replay(loaded).ninaTrustDelta == 0,
          "Equipment or Dario changed the paid favor");
}

void festivalOrder() {
    const auto trip = arrive(opening(Slot::Sunday), Route::Divinopolis);
    const auto lia = Session(trip).choose(festival::Choice::ExtraLia);
    const auto jo = Session(trip).choose(festival::Choice::HelpJo);
    const auto rehearsal = replay(trip, lia.record());
    check(replay(trip).afternoon == Afternoon::Unrecorded && rehearsal.afternoon == Afternoon::ExtraLia &&
              rehearsal.favor == Favor::Pending &&
              rehearsal.order.back().moment == Moment::FestivalAfternoon && !rehearsal.rematchInvitation &&
              rehearsal.documentedShows == 3 && !rehearsal.receipt,
          "Invented a rehearsal, show, invitation or settled debt");
    invalid(trip, jo.record());
    const auto stage = replay(jo.history());
    check(stage == replay(jo.history(), jo.record()) && stage.afternoon == Afternoon::SetupJo &&
              stage.favor == Favor::PaidDivinopolis && !stage.receipt &&
              stage.order.back().moment == Moment::FestivalAfternoon,
          "Lost setup before the show");
    const auto early = jo.history().record({Id::Settlement});
    const auto paid = trip.record({Id::Settlement});
    const auto late = paid.record({Id::Reunion});
    const auto one = replay(early, jo.record()), two = replay(late, lia.record());
    check(one.documentedShows == 4 && two.documentedShows == 4 && one.balance == two.balance &&
              one.order.back().moment == Moment::ShowNight && one.order.back().place == Place::Divinopolis &&
              count(one, Moment::FestivalAfternoon) == 1 && count(one, Moment::LaterMeeting) == 0,
          "Festival setup became a second performance or a future meeting");
    check(two.favor == Favor::PaidSabara && two.afternoon == Afternoon::ExtraLia &&
              count(two, Moment::FestivalAfternoon) == 1 && count(two, Moment::ShowNight) == 1 &&
              two.order.back().place == Place::Sabara && two.order.back().moment == Moment::LaterMeeting &&
              two.receipt == one.receipt && two.ninaTrustDelta == 5,
          "Subsequent help erased Lia or repeated the settlement");
    const auto incomplete = replay(late);
    check(incomplete.afternoon == Afternoon::Unrecorded && !count(incomplete, Moment::FestivalAfternoon) &&
              incomplete.favor == Favor::PaidSabara,
          "Reconstructed an unrecorded afternoon");
    invalid(early, lia.record());
    invalid(late, jo.record());
    const auto own = arrive(opening(Slot::Sunday, Reply::RehearseWithLia, Amp::Own), Route::Divinopolis);
    check(replay(own).favor == Favor::OwnGear, "Own amplifier became a debt");
    invalid(own, lia.record());
}

void otherDates() {
    const auto saturday = opening(Slot::Saturday);
    const auto bh = arrive(saturday, Route::BeloHorizonte).record({Id::Settlement});
    const auto fee = replay(bh);
    check(fee.receipt->commission == 2'800 && fee.admissions == Admissions::NotApplicable &&
              fee.order.back().place == Place::BeloHorizonte && fee.writtenDealRequested &&
              fee.favor == Favor::Pending && !count(fee, Moment::LaterMeeting),
          "Made up tickets, future help or a written agreement in BH");
    const auto sete = arrive(opening(Slot::Saturday, Reply::RehearseWithLia), Route::SeteLagoas);
    check(replay(sete).admissions == Admissions::Unrecorded, "Invented sales before confirmation");
    for (int n : {0, 133}) {
        const auto door = replay(sete.record({Id::Settlement, n}));
        check(door.receipt->payers == n && door.admissions == Admissions::PayerCountOnly &&
                  door.order.back().place == Place::SeteLagoas && door.documentedShows == 4 &&
                  door.ninaTrustDelta == 0 && door.balance == sete.balance() + 250 * n,
              "Payment count became a stub list or a zero count disappeared");
    }
    const auto no = saturday.record({Id::DeclineDario}).record({Id::Contract, int(Route::Decline)});
    const auto tape = replay(no);
    check(tape.contract == Contract::Declined && !tape.receipt && tape.documentedShows == 3 &&
              tape.favor == Favor::Pending && tape.balance == saturday.balance() && tape.writtenDealRequested,
          "Decline granted travel, approval or a show");
    const auto unknown = replay(no.record({Id::Reunion}));
    check(unknown.favor == Favor::PaidUnknownPlace && unknown.order.back().place == Place::Unknown &&
              !count(unknown, Moment::LaterMeeting),
          "A tape proved entry to Sabara");

    const auto lost = opening(Slot::Sunday, Reply::PromiseSaturday, Amp::Jo, Exit::Radio, Result::Lost);
    const auto closed = arrive(lost, Route::BeloHorizonte).record({Id::Settlement});
    for (auto result : {Result::Lost, Result::Won}) {
        const auto later = replay(closed.record({Id::Rematch, 3, 4, int(result)}));
        check(later.ninaTrustDelta == 0 && later.rematchInvitation == (result == Result::Won) &&
                  later.practiceRecording == (result == Result::Lost) && later.documentedShows == 4 &&
                  later.order.back().place == Place::Unknown,
              "Invented rematch dates or shows from eligibility counters");
    }
}
} // namespace

int main() try {
    beforeContract();
    festivalOrder();
    otherDates();
    std::cout << "Contract timeline: " << checks
              << " checks, three cities, both festival orders and missing records.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}