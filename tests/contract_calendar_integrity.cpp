#include "../src/career/betim_calendar.h"
#include "../src/career/contract_timeline.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <type_traits>
#include <vector>

namespace {
using namespace career;
using namespace career::betim;
using namespace career::betim::timeline;
using events::History;
using events::Id;
using festival::Record;
using festival::Session;
using Option = festival::Choice;
using booking::Route;
using enum v1::Event;

// Record has no public representation for a caller-supplied enum. Test
// untrusted values at its public construction boundary, never by corrupting
// private storage or manufacturing a record the application cannot produce.
static_assert(!std::is_default_constructible_v<Record> && !std::is_aggregate_v<Record>);
static_assert(!std::is_constructible_v<Record, const History &, Option>);

constexpr std::array<itinerary::Record, 3> promoted{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
constexpr std::array<itinerary::Record, 3> rehearsed{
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
    throw std::runtime_error("Accepted a foreign decision or invented a calendar fact");
}

History opening(const itinerary::Plan &plan, Result duel) {
    return History(plan)
        .record({Id::Transport, int(itinerary::Transport::LeaveWithBeto)})
        .record({Id::Amp, int(Amp::Jo)})
        .record({Id::Reply, int(Reply::PromiseSaturday)})
        .record({Id::Duel, int(duel), int(Slot::Sunday)})
        .record({Id::Opening})
        .record({Id::Exit, int(Exit::LoadGear)});
}

History arrive(const History &table, Route route) {
    return table.record({Id::Contract, int(route)}).record({Id::Depart});
}

void invalidChoice(const History &trip) {
    const auto baseline = project(trip);
    const Session pending(trip);
    const auto chosen = pending.choose(Option::ExtraLia);
    const auto prior = project(trip, chosen.record());
    for (const int raw : {(std::numeric_limits<int>::min)(), -1, 2, (std::numeric_limits<int>::max)()}) {
        const auto bad = static_cast<Option>(raw);
        check(!pending.canChoose(bad) && !chosen.canChoose(bad), "An invalid afternoon appeared in the menu");
        reject([&] { (void)pending.choose(bad).record(); });
        reject([&] { (void)chosen.choose(bad).record(); });
        reject([&] { (void)pending.record(); });
        check(project(pending.history()) == baseline && baseline.afternoon == Afternoon::Unrecorded &&
                  project(chosen.history(), chosen.record()) == prior &&
                  prior.afternoon == Afternoon::ExtraLia,
              "Bad enum introduced a new relationship or erased the accepted decision");
    }
}

// A sequence position includes v1 facts and may contain a soundcheck.
// Only original C07 event ordinals are usable as Ledger revisions.
void ordinals(const History &saved, const View &story) {
    std::size_t revision = 0;
    int rehearsal = 0;
    for (const auto &step : story.order) {
        if (const auto *row = std::get_if<events::Event>(&step.source)) {
            check(revision < saved.events().size() && saved.events()[revision] == *row &&
                      row->ordinal == std::int64_t(revision) + 1,
                  "A narrative step shifted the committed ordinals");
            ++revision;
        } else if (const auto *choice = std::get_if<Option>(&step.source)) {
            check(*choice == Option::ExtraLia && revision > 0 &&
                      saved.events()[revision - 1].command.id == Id::Depart &&
                      step.moment == Moment::FestivalAfternoon && step.place == Place::Divinopolis,
                  "Rehearsal not anchored to the original trip");
            ++rehearsal;
        }
    }
    check(revision == saved.events().size() && rehearsal == 1 && !story.rematchInvitation &&
              !story.practiceRecording && story.favor == Favor::PaidBetim,
          "An afternoon became a second invitation, a new debt or a ledger revision");
}

void compareTrips() {
    // Two independently earned equal v1 balances. For each, all six orders
    // end with the same gear, fee, commission, reply and route. An older
    // choice must match the complete ordering, not just those final facts.
    std::vector<History> trips;
    for (const auto &origin : {promoted, rehearsed}) {
        const auto table = opening(itinerary::Plan(origin), Result::Won);
        std::array order{Id::Pedal, Id::Connector, Id::DeclineDario};
        do {
            auto prepared = table;
            for (auto id : order)
                prepared = prepared.record({id});
            trips.push_back(arrive(prepared, Route::Divinopolis));
        } while (std::ranges::next_permutation(order).found);
    }
    check(trips.size() == 12 && trips[0].balance() == trips[6].balance() &&
              std::ranges::equal(trips[0].events(), trips[6].events()) &&
              project(trips[0]).contagem != project(trips[6]).contagem,
          "The equal-cash, identical-row origin case is missing");
    invalidChoice(trips.front());

    int accepted = 0, refused = 0;
    for (std::size_t i = 0; i < trips.size(); ++i) {
        const auto record = Session(trips[i]).choose(Option::ExtraLia).record();
        for (std::size_t j = 0; j < trips.size(); ++j) {
            check(trips[j].balance() == trips[i].balance() &&
                      trips[j].visit()->date() == trips[i].visit()->date(),
                  "The conflicting orders must cost the same amount");
            for (bool paid : {false, true}) {
                const auto log = paid ? trips[j].record({Id::Settlement}) : trips[j];
                const auto plain = project(log);
                check(plain.afternoon == Afternoon::Unrecorded && plain.documentedShows == (paid ? 4 : 3),
                      "An absent rehearsal was treated as a show");
                if (i != j) {
                    reject([&] { (void)project(log, record); });
                    check(project(log) == plain, "Rejected evidence changed the projection");
                    ++refused;
                    continue;
                }
                const auto withLia = project(log, record);
                ordinals(log, withLia);
                check(withLia.afternoon == Afternoon::ExtraLia && withLia.balance == plain.balance &&
                          withLia.receipt == plain.receipt &&
                          withLia.documentedShows == plain.documentedShows &&
                          withLia.order.size() == plain.order.size() + 1 &&
                          withLia.ninaTrustDelta == plain.ninaTrustDelta,
                      "Restoring Lia changed the contract or calendar");
                ++accepted;
            }
        }
    }
    check(accepted == 24 && refused == 264, "Incomplete rehearsal cross-check");
}

void noInventedRematch() {
    const auto bh = arrive(opening(itinerary::Plan(promoted), Result::Lost), Route::BeloHorizonte)
                        .record({Id::Settlement});
    const auto story = project(bh);
    int afterDuel = 0;
    bool duel = false;
    for (const auto &step : story.order) {
        const auto *event = std::get_if<events::Event>(&step.source);
        if (!event)
            continue;
        if (event->command.id == Id::Duel)
            duel = true;
        if (duel && (event->command.id == Id::Opening || event->command.id == Id::Settlement))
            ++afterDuel;
    }
    // Garage and club are in the total, but neither followed the duel.
    // No exact civil date or stable calendar key can be supplied by this log.
    const calendar::Calendar undated(std::nullopt, {});
    const auto band = bh.visit().value();
    check(story.documentedShows == 4 && afterDuel == 2 && !undated.elapsed() && !undated.canRematch(band) &&
              !story.rematchInvitation && !story.practiceRecording,
          "Four career shows were mistaken for four dated shows after the duel");
    reject([&] { (void)undated.rematch(band, Result::Won); });
    check(project(bh) == story, "A failed rematch created a new relationship");
}
} // namespace

int main() try {
    compareTrips();
    noInventedRematch();
    std::cout << "Calendar integrity: 24 exact matches, 264 rejected crossings, 4 invalid choices, "
                 "4 documented shows but only 2 after the duel.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}