#include "../src/career/contract_archive.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>
#include <limits>

namespace {
using namespace career;
using namespace career::betim;
using archive::decode;
using archive::encode;
using booking::Route;
using events::History;
using events::Id;
using festival::Session;
using memory::Contract;
using enum sete::Source;
using enum sete::Kind;

int checks = 0;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
    ++checks;
}

// Synthetic C07 identities, four v1 milestones and individual admissions.
// This fixture never opens a database or issues tickets on behalf of a band.
migration::Report source() {
    migration::Report report;
    report.slot = 2;
    report.careerId = "443e0dc5-e556-4178-9c96-c9a700be3912";
    report.bandId = "add72b70-bda7-44bc-b69d-5ff3dbc898b2";
    report.musicianId = "02ed9399-811b-41e0-aced-30cfdc466bac";
    report.events = {{v1::Event::Decision, int(Choice::Rehearse)},
                     {v1::Event::Garage, 80},
                     {v1::Event::Upgrade, upgradeCost},
                     {v1::Event::Club, 90}};
    report.chapter = itinerary::Plan(report.events).chapter();
    report.cashCents = report.chapter.cash * 100;
    return report;
}

History trip(const migration::Report &report, Route route) {
    const itinerary::Plan plan(report.events);
    const auto show = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                          .soundcheck(Amp::Jo)
                          .reply(Reply::RehearseWithLia)
                          .duel(Result::Won, route == Route::Divinopolis ? Slot::Sunday : Slot::Saturday)
                          .finishOpening()
                          .leave(Exit::Radio);
    return recap::evidence(plan, show).record({Id::Contract, int(route)}).record({Id::Depart});
}

memory::Evidence reopen(const migration::Report &report, const Contract &saved, const History &whenSaved,
                        const History &now) {
    const auto rows = now;
    const auto text = encode(saved, report, whenSaved);
    const auto loaded = History(itinerary::Plan(report.events)).resume(now.events());
    const auto copy = decode(text, report, loaded);
    check(copy == saved && encode(copy, report, loaded) == text, "A later confirmation changed the archive");
    check(decode(text, report, loaded, &copy) == saved, "An exact retry was rejected");
    check(std::ranges::equal(rows.events(), now.events()) && rows.balance() == now.balance(),
          "Reading an archive changed the ledger");
    return copy.restore(report, loaded);
}

void festivalOrder(const migration::Report &report) {
    const auto arrival = trip(report, Route::Divinopolis);
    const auto jo = Session(arrival).choose(festival::Choice::HelpJo);
    const auto lia = Session(arrival).choose(festival::Choice::ExtraLia);
    const auto early = jo.history().record({Id::Settlement});
    const auto late = arrival.record({Id::Settlement}).record({Id::Reunion});
    const auto setup = Contract::capture(report, jo.history(), jo.record());
    const auto soundcheck = Contract::capture(report, arrival, lia.record());
    const auto absent = Contract::capture(report, arrival);
    const auto first = reopen(report, setup, jo.history(), early);
    const auto second = reopen(report, soundcheck, arrival, late);
    const auto third = reopen(report, absent, arrival, late);
    check(!first.gate && Session::resume(early, first.afternoon.value()).choice() == festival::Choice::HelpJo,
          "The setup should precede the festival settlement");
    check(!second.gate && Session::resume(late, second.afternoon.value()).liaEncorePossible(),
          "The help in Sabara replaced Lia's rehearsal");
    check(!third.gate && !third.afternoon && early.balance() == late.balance() &&
              encode(setup, report, early) != encode(soundcheck, report, late),
          "Inferred the afternoon from an equal balance");
}

void empty(const migration::Report &report) {
    const auto bh = trip(report, Route::BeloHorizonte);
    const auto noTickets = reopen(report, Contract::capture(report, bh), bh, bh.record({Id::Settlement}));
    check(!noTickets.gate && !noTickets.afternoon, "Added evidence to a fixed fee");
    const auto arrival = trip(report, Route::SeteLagoas);
    const auto paid = arrival.record({Id::Settlement, 0});
    const auto unknown = Contract::capture(report, arrival);
    const auto zero = Contract::capture(report, arrival, {}, sete::Gate{});
    const auto guest = Contract::capture(report, arrival, {}, sete::Gate{}.record({1, Door, Courtesy}));
    check(!reopen(report, unknown, arrival, paid).gate, "Inferred a confirmed zero");
    const auto confirmed = reopen(report, zero, arrival, paid);
    const auto courtesy = reopen(report, guest, arrival, paid);
    check(confirmed.gate && confirmed.gate->stubs().empty() && courtesy.gate->tally().courtesies == 1,
          "Lost the difference between empty and courtesy-only admissions");
    check(encode(unknown, report, paid) != encode(zero, report, paid) &&
              encode(zero, report, paid) != encode(guest, report, paid),
          "Three zero-payer scenarios collided");
}

void exact(const migration::Report &report) {
    constexpr auto last = (std::numeric_limits<std::int64_t>::max)();
    const auto arrival = trip(report, Route::SeteLagoas);
    constexpr std::array<sete::Stub, 4> admissions{{{last, Door, Courtesy},
                                                    {last - 1, Door, Paid},
                                                    {9'007'199'254'740'993, Advance, Paid},
                                                    {1, Advance, Paid}}};
    const auto gate = sete::Gate{}.batch(admissions);
    const auto saved = Contract::capture(report, arrival, {}, gate);
    const auto paid = arrival.record({Id::Settlement, 3});
    const auto copy = reopen(report, saved, arrival, paid);
    check(!copy.afternoon && copy.gate->tally() == gate.tally() &&
              std::ranges::is_permutation(copy.gate->stubs(), admissions) &&
              paid.balance() == arrival.balance() + 750,
          "The issuer, modality, large ID or half real changed");
    const auto text = encode(saved, report, paid);
    auto data = nlohmann::json::parse(text);
    const auto &rows = data.at("gate");
    check(rows[3].at("id").is_number_unsigned() && rows[3].at("id").get<std::int64_t>() == last &&
              rows[2].at("id").get<std::int64_t>() == last - 1 && rows[1].at("id") == 9'007'199'254'740'993LL,
          "IDs above the floating-point range were rounded");
    std::reverse(data["gate"].begin(), data["gate"].end());
    const auto shuffled = decode(data.dump(2), report, paid, &saved);
    check(encode(shuffled, report, paid) == text, "Input order affected canonical output");

    // Capacity boundary made solely from explicitly marked test stubs.
    std::array<sete::Stub, 200> house{};
    for (int i = 0; i < 200; ++i)
        house[i] = {last - i, Advance, i < 133 ? Paid : Courtesy};
    const auto full = Contract::capture(report, arrival, {}, sete::Gate{}.batch(house));
    const auto result = reopen(report, full, arrival, arrival.record({Id::Settlement, 133}));
    check(result.gate->tally().remaining == 0 && result.gate->tally().courtesies == 67 &&
              result.gate->tally().payout == 33'250 &&
              std::ranges::is_permutation(result.gate->stubs(), house),
          "Maximum occupancy truncated the archive");
}
} // namespace

int main() try {
    const auto report = source();
    festivalOrder(report);
    empty(report);
    exact(report);
    std::cout << "Contract archive v" << archive::version << ": " << checks
              << " checks, 3 routes, exact int64, 200 stubs.\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}