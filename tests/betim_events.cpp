#include "../src/career/betim_events.h"
#include <algorithm>
#include <iostream>
#include <limits>

namespace {
using namespace career;
using namespace career::betim;
using namespace career::betim::events;
using enum v1::Event;
using enum itinerary::Transport;
using enum booking::Route;
using itinerary::Plan;
using itinerary::Record;

// Version 1 is a storage contract. Reordering an enum must not silently
// relabel choices that a future SQLite reader will receive as integers.
constexpr bool stableKeys() {
    constexpr std::array keys{Id::Transport, Id::Amp,        Id::Reply,     Id::Duel,         Id::Opening,
                              Id::Exit,      Id::Pedal,      Id::Connector, Id::DeclineDario, Id::Contract,
                              Id::Depart,    Id::Settlement, Id::Reunion,   Id::Rematch};
    for (std::size_t i = 0; i < keys.size(); ++i) {
        if (int(keys[i]) != int(i) + 1)
            return false;
    }
    return true;
}
static_assert(version == 1 && stableKeys());
static_assert(int(Van) == 0 && int(LeaveWithBeto) == 1 && int(Amp::Own) == 0 && int(Amp::Jo) == 1);
static_assert(int(Reply::PromiseSaturday) == 0 && int(Reply::RehearseWithLia) == 1 && int(Result::Won) == 0 &&
              int(Result::Lost) == 1 && int(Slot::Saturday) == 0 && int(Slot::Sunday) == 1);
static_assert(int(Exit::LoadGear) == 0 && int(Exit::Radio) == 1 && int(Exit::SkipRadio) == 2);
static_assert(int(Divinopolis) == 0 && int(SeteLagoas) == 1 && int(BeloHorizonte) == 2 && int(Decline) == 3);

constexpr std::array<Record, 4> rehearsal{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
constexpr std::array<Record, 3> promotion{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
constexpr Command div[] = {{Id::Transport, int(Van)},
                           {Id::Amp, int(Amp::Own)},
                           {Id::Reply, int(Reply::PromiseSaturday)},
                           {Id::Duel, int(Result::Won), int(Slot::Sunday)},
                           {Id::Opening},
                           {Id::Exit, int(Exit::SkipRadio)},
                           {Id::Pedal},
                           {Id::DeclineDario},
                           {Id::Contract, int(Divinopolis)},
                           {Id::Depart},
                           {Id::Settlement}};
constexpr Command sete[] = {{Id::Transport, int(LeaveWithBeto)},
                            {Id::Amp, int(Amp::Jo)},
                            {Id::Reply, int(Reply::RehearseWithLia)},
                            {Id::Duel, int(Result::Won), int(Slot::Saturday)},
                            {Id::Opening},
                            {Id::Exit, int(Exit::Radio)},
                            {Id::Contract, int(SeteLagoas)},
                            {Id::Depart},
                            {Id::Settlement, 133},
                            {Id::Reunion}};

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void rejects(auto operation, const char *message) {
    try {
        operation();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error(message);
}

void same(const History &lhs, const History &rhs) {
    require(lhs.balance() == rhs.balance() && std::ranges::equal(lhs.events(), rhs.events()),
            "History drift");
    const auto a = lhs.visit();
    const auto b = rhs.visit();
    require(a.has_value() == b.has_value(), "Changed travel stage");
    if (!a)
        return;
    require(a->journey().chapter() == b->journey().chapter() &&
                a->journey().transport() == b->journey().transport() && a->amp() == b->amp() &&
                a->answer() == b->answer() && a->initialResult() == b->initialResult() &&
                a->slot() == b->slot() && a->openingPlayed() == b->openingPlayed() &&
                a->exitChoice() == b->exitChoice() && a->referral() == b->referral() &&
                a->ninaTrustDelta() == b->ninaTrustDelta() && a->reputation() == b->reputation() &&
                a->owesJo() == b->owesJo() && a->benchOpen() == b->benchOpen() &&
                a->hasBlueprint() == b->hasBlueprint() && a->hasPedal() == b->hasPedal() &&
                a->hasConnector() == b->hasConnector() && a->invitedByLia() == b->invitedByLia() &&
                a->hasPracticeRecording() == b->hasPracticeRecording() && a->date() == b->date() &&
                a->canChoose(BeloHorizonte) == b->canChoose(BeloHorizonte),
            "Story changed on replay");
}

History prefixes(const Plan &source, std::span<const Command> path) {
    const History start(source);
    auto full = start;
    for (const auto &command : path)
        full = full.record(command);
    const auto rows = full.events();
    require(rows.size() == path.size(), "Missing or duplicated events");
    auto direct = start;
    for (std::size_t i = 0; i <= rows.size(); ++i) {
        const auto saved = start.resume(rows.first(i));
        same(saved, direct);
        same(saved.resume(rows.subspan(i)), full);
        same(saved.resume(rows), full);
        same(full.resume(rows.first(i)), full);
        if (i < rows.size()) {
            const auto before = direct.balance();
            direct = direct.record(path[i]);
            require(rows[i].rules == 1 && rows[i].ordinal == std::int64_t(i) + 1 &&
                        rows[i].command == path[i] && rows[i].delta == direct.balance() - before &&
                        rows[i].balance == direct.balance(),
                    "Ordinal or cash discrepancy");
            same(direct.record(path[i]), direct);
            same(full.record(path[i]), full);
        }
    }
    require(!start.visit() && start.events().empty() && start.balance() == source.balance() * 100,
            "Replay mutated the v1 starting point");
    return full;
}

void money() {
    static_assert(sizeof(booking::Cents) == 8 && std::numeric_limits<booking::Cents>::is_signed);
    const auto sunday = prefixes(Plan(rehearsal), div);
    const auto a = sunday.events();
    require(a[0].delta == -6'000 && a[0].balance == 56'900 && a[3].delta == 0 && a[4].balance == 78'900 &&
                a[6].balance == 69'900 && a[8].delta == 0 && a[9].balance == 61'900 &&
                a[10].delta == 35'000 && sunday.balance() == 96'900,
            "Divinopolis rehearsal cash");
    const auto invited = sunday.visit().value();
    require(invited.referral() == booking::Referral::Jo && invited.hasPedal() &&
                invited.ninaTrustDelta() == 5 && invited.date().value().route() == Divinopolis,
            "Lost Jo's referral or pedal");

    const auto saturday = prefixes(Plan(promotion), sete);
    const auto b = saturday.events();
    require(b[0].balance == 66'000 && b[4].balance == 102'000 && b[7].balance == 94'000 &&
                b[8].delta == 33'250 && b[8].balance == 127'250 && b[9].delta == 0 &&
                saturday.balance() == 127'250,
            "Lost the half-real in Sete Lagoas");
    const auto paid = saturday.visit().value();
    const auto beforeHelp = History(Plan(promotion)).resume(b.first(9)).visit().value();
    require(beforeHelp.owesJo() && !beforeHelp.benchOpen() && !paid.owesJo() && paid.benchOpen() &&
                paid.reputation() == 50 && paid.referral() == booking::Referral::Beto &&
                paid.date().value().receipt().value().payers == 133,
            "Reunion changed payers or reputation");
    const auto gate = History(Plan(promotion)).resume(b.first(8));
    require(gate.record({Id::Settlement, 0}).balance() == 94'000, "Zero paid admissions must be legal");
    rejects([&] { (void)gate.record({Id::Settlement}); }, "Omitted attendance counted as zero");
    rejects([&] { (void)gate.record({Id::Settlement, 201}); }, "Accepted excess admissions");
}

void alternatives() {
    constexpr Command bh[] = {{Id::Transport, int(LeaveWithBeto)},
                              {Id::Amp, int(Amp::Jo)},
                              {Id::Reply, int(Reply::PromiseSaturday)},
                              {Id::Duel, int(Result::Won), int(Slot::Saturday)},
                              {Id::Opening},
                              {Id::Exit, int(Exit::Radio)},
                              {Id::Contract, int(BeloHorizonte)},
                              {Id::Depart},
                              {Id::Settlement},
                              {Id::Reunion}};
    const auto manager = prefixes(Plan(promotion), bh);
    const auto visit = manager.visit().value();
    require(manager.balance() == 127'200 && manager.events()[8].delta == 25'200 &&
                visit.date().value().receipt().value().commission == 2'800 && visit.ninaTrustDelta() == -10 &&
                visit.liaWantsWrittenDeal() && !visit.owesJo(),
            "BH commission or promise drift");
    const auto offered = History(Plan(promotion)).resume(manager.events().first(6));
    rejects([&] { (void)offered.record({Id::Contract, int(SeteLagoas)}); }, "Forged referral");
    rejects([&] { (void)offered.record({Id::DeclineDario}).record({Id::Contract, int(BeloHorizonte)}); },
            "Reintroduced rejected manager");

    constexpr Command tape[] = {{Id::Transport, int(LeaveWithBeto)},
                                {Id::Amp, int(Amp::Jo)},
                                {Id::Reply, int(Reply::PromiseSaturday)},
                                {Id::Duel, int(Result::Lost), int(Slot::Sunday)},
                                {Id::Opening},
                                {Id::Exit, int(Exit::LoadGear)},
                                {Id::Connector},
                                {Id::DeclineDario},
                                {Id::Contract, int(Decline)},
                                {Id::Rematch, 3, 4, int(Result::Won)}};
    const auto refused = prefixes(Plan(promotion), tape);
    const auto later = refused.visit().value();
    require(refused.balance() == 85'500 && later.hasConnector() && later.invitedByLia() &&
                later.hasBlueprint() && later.initialResult() == Result::Lost &&
                later.date().value().route() == Decline && !later.date().value().receipt(),
            "Paid rehearsal or rematch replaced original result");
    rejects([&] { (void)refused.record({Id::Depart}); }, "Travel after rejecting offer");
    rejects([&] { (void)refused.record({Id::Contract, int(BeloHorizonte)}); }, "Overwrote decline");
}

void integrity() {
    rejects([] { (void)History(Plan{}); }, "Started before bar");
    rejects([] { (void)History(Plan(rehearsal).choose(Van)); }, "Imported travel twice");
    const History base{Plan(promotion)};
    auto verified = base;
    for (const auto &command : sete)
        verified = verified.record(command);
    const auto rows = verified.events();
    const auto prefix = base.resume(rows.first(3));
    const auto before = prefix;
    auto rejectChange = [&](auto change) {
        std::vector<events::Event> modified(rows.begin(), rows.end());
        change(modified);
        rejects([&] { (void)base.resume(modified); }, "Accepted corrupted event stream");
        rejects([&] { (void)prefix.resume(modified); }, "Accepted corrupted continuation");
        same(prefix, before);
        same(base, History(Plan(promotion)));
    };
    rejectChange([](auto &v) { ++v[9].balance; });
    rejectChange([](auto &v) { v[8].delta = std::numeric_limits<booking::Cents>::max(); });
    rejectChange([](auto &v) {
        --v[8].delta;
        --v[8].balance;
        --v[9].balance;
    });
    rejectChange([](auto &v) { ++v[8].rules; });
    rejectChange([](auto &v) { v[0].ordinal = 0; });
    rejectChange([](auto &v) { v.erase(v.begin() + 6); });
    rejectChange([](auto &v) { std::swap(v[6], v[7]); });
    rejectChange([](auto &v) { std::swap(v[6].command, v[7].command); });
    rejectChange([](auto &v) { v[4].command.first = 0; });
    rejectChange([](auto &v) { v[3].command.second.reset(); });
    rejectChange([](auto &v) { v[8].command.id = Id(999); });
    rejectChange([](auto &v) { v[3].command.first = int(Result::Lost); });
    rejectChange([](auto &v) { v[8].ordinal = 8; });
    rejectChange([](auto &v) {
        v.push_back(v[8]);
        v.back().command.first = 20;
    });
    rejectChange([](auto &v) {
        v.push_back(v[8]);
        v.back().ordinal = 11;
    });
    rejectChange([](auto &v) {
        v.push_back(v[4]);
        ++v.back().balance;
    });
    rejects([&] { (void)verified.record({Id::Settlement, 150}); }, "Changed confirmed count");
    rejects([&] { (void)History(Plan(rehearsal)).resume(rows); }, "Accepted different starting balance");
    std::vector<events::Event> repeated(rows.begin(), rows.end());
    repeated.insert(repeated.begin() + 6, rows[2]);
    repeated.push_back(rows[8]);
    same(base.resume(repeated), verified);
    same(prefix.resume(repeated), verified);
    same(prefix.resume(rows.subspan(3)), verified);
}
} // namespace

int main() {
    try {
        money();
        alternatives();
        integrity();
        std::cout
            << "Betim replay OK: 45 prefixes across 4 routes, 133 payers, idempotence and atomic rejection\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
