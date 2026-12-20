#include "../src/game/contract_set.h"
#include "../src/career/betim_recap.h"
#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using namespace tour::setlist;
using events::Id;
using enum v1::Event;
using enum Route;
using enum Amplifier;
using enum Cut;

// Synthetic catalog only. These ids are not a proposed soundtrack, and the
// lengths of the non-BH programs here are test inputs, not campaign rules.
const std::vector<std::string> catalog{"stub-a", "stub-b", "stub-c"};
const Program bh{BeloHorizonte, House, {{"stub-a", ShortNoLongSolo}, {"stub-b", ShortNoLongSolo}}};
const Program festivalDate{Divinopolis, Band, {{"stub-a", Other, true}, {"stub-c"}}};
const Program door{SeteLagoas, Band, {{"stub-b"}, {"stub-a", LongFullSolo}, {"stub-c"}}};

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
    throw std::runtime_error("Accepted a broken contract or stale song");
}

History signedDate(Route route) {
    constexpr std::array<itinerary::Record, 3> production{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(production);
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(Amp::Jo)
                             .reply(Reply::RehearseWithLia)
                             .duel(Result::Won, route == Divinopolis ? Slot::Sunday : Slot::Saturday)
                             .finishOpening()
                             .leave(Exit::Radio);
    return recap::evidence(plan, opening).record({Id::Contract, int(route)});
}

void preserved(const Controller &show, const History &trip) {
    const auto before = trip.visit().value();
    const auto after = show.history().visit().value();
    check(std::ranges::equal(show.history().events(), trip.events()) &&
              show.history().balance() == trip.balance() && after.date() == before.date() &&
              !after.date()->receipt() && after.owesJo() == before.owesJo() &&
              after.exitChoice() == before.exitChoice() && after.reputation() == before.reputation(),
          "Set navigation changed the arrival, fare, radio or debt");
}

void invalidSets() {
    const auto contract = signedDate(BeloHorizonte);
    const auto here = contract.record({Id::Depart});
    reject([&] { (void)Controller(signedDate(Decline), bh); });
    reject([&] { (void)Controller(contract, bh); });
    reject([&] { (void)Controller(here.record({Id::Settlement}), bh); });
    reject([&] { (void)Controller(here, door); });
    auto one = bh;
    one.tracks.pop_back();
    reject([&] { (void)Controller(here, one); });
    auto three = bh;
    three.tracks.push_back({"stub-c", ShortNoLongSolo});
    reject([&] { (void)Controller(here, three); });
    for (auto cut : {Other, LongFullSolo, Cut(99)}) {
        for (auto index : {0, 1}) {
            auto wrong = bh;
            wrong.tracks[index].cut = cut;
            reject([&] { (void)Controller(here, wrong); });
        }
    }
    for (const auto &id : {std::string{}, std::string(" \t"), std::string("a\0b", 3), bh.tracks.front().id}) {
        auto wrong = bh;
        wrong.tracks.back().id = id;
        reject([&] { (void)Controller(here, wrong); });
    }
    auto late = festivalDate;
    std::swap(late.tracks.front(), late.tracks.back());
    const auto atFestival = signedDate(Divinopolis).record({Id::Depart});
    const festival::Session undecided(atFestival);
    reject([&] { (void)Controller(atFestival, festivalDate); });
    reject([&] { (void)Controller(atFestival, festivalDate, undecided.record()); });
    const auto helped = undecided.choose(festival::Choice::HelpJo);
    reject([&] { (void)Controller(helped.history(), festivalDate); });
    const auto liaison = undecided.choose(festival::Choice::ExtraLia);
    reject([&] { (void)Controller(atFestival, late, liaison.record()); });
    auto shortened = door;
    shortened.tracks[1].cut = ShortNoLongSolo;
    reject([&] { (void)Controller(signedDate(SeteLagoas).record({Id::Depart}), shortened); });
}

void exercise(const Program &program) {
    const auto trip = signedDate(program.route).record({Id::Depart});
    std::optional<festival::Record> memory;
    if (program.route == Divinopolis)
        memory = festival::Session(trip).choose(festival::Choice::ExtraLia).record();
    auto wrong = program;
    wrong.amplifier = program.amplifier == House ? Band : House;
    reject([&] { (void)Controller(trip, wrong, memory); });
    wrong.amplifier = Unknown;
    reject([&] { (void)Controller(trip, wrong, memory); });
    wrong = program;
    wrong.tracks.clear();
    reject([&] { (void)Controller(trip, wrong, memory); });
    Controller show(trip, program, memory);
    check(show.phase() == Phase::Ready && show.played() == 0 && !show.proof(), "Set started by itself");
    reject([&] { (void)show.start({}); });
    for (const auto &song : program.tracks) {
        auto incomplete = catalog;
        std::erase(incomplete, song.id);
        reject([&] { (void)show.start(incomplete); });
        auto duplicate = catalog;
        duplicate.push_back(song.id);
        reject([&] { (void)show.start(duplicate); });
    }
    check(show.phase() == Phase::Ready && !show.proof(), "Missing song progressed the set");

    for (std::size_t index = 0; index < program.tracks.size(); ++index) {
        const auto play = show.start(catalog);
        check(play->id == program.tracks[index].id && play->index == index && play->route == program.route &&
                  show.phase() == Phase::Playing,
              "Changed song, order or city");
        reject([&] { (void)show.start(catalog); });
        auto missing = catalog;
        std::erase(missing, play->id);
        const Report success{play, play->id, Outcome::Completed};
        reject([&] { show.report(success, missing); });
        check(!show.proof() && show.played() == index && show.phase() == Phase::Playing,
              "Reported a track that went missing");
        show.report(success, catalog);
        reject([&] { show.report(success, catalog); });
        const bool last = index + 1 == program.tracks.size();
        check(show.played() == index + 1 && show.phase() == (last ? Phase::Complete : Phase::Ready) &&
                  show.proof().has_value() == last,
              "Proof released before the final song or lost progress");
        preserved(show, trip);
    }
    reject([&] { (void)show.start(catalog); });
    check(!show.exit(), "Erased a complete proof");

    // Leaving before the first song, between songs or during the last one
    // cannot change arrival facts, grant a fee or charge another fare.
    for (std::size_t stop = 0; stop < program.tracks.size(); ++stop) {
        for (bool playing : {false, true}) {
            Controller left(trip, program, memory);
            for (std::size_t n = 0; n < stop; ++n) {
                const auto take = left.start(catalog);
                left.report({take, take->id, Outcome::Completed}, catalog);
            }
            const auto finalTake = playing ? left.start(catalog) : Attempt{};
            check(left.exit() && !left.exit() && left.phase() == Phase::Exited && !left.proof(),
                  "Exiting a partial show released payment");
            reject([&] { (void)left.start(catalog); });
            if (playing)
                reject([&] { left.report({finalTake, finalTake->id, Outcome::Completed}, catalog); });
            preserved(left, trip);
        }
    }
}
} // namespace

int main() {
    try {
        invalidSets();
        exercise(bh);
        exercise(door);
        exercise(festivalDate);
        exercise({Divinopolis, Band, {{"stub-b", Other, true}}});
        exercise({SeteLagoas, Band, {{"stub-c", LongFullSolo}}});
        std::cout << "Contract set OK: 3 cities, 5 synthetic sets, 9 songs, 18 early exits, missing and "
                     "duplicate IDs\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
