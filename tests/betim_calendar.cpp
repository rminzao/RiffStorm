#include "../src/career/betim_calendar.h"
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using namespace career::betim::calendar;
using namespace std::chrono;
using enum Kind;
using enum v1::Event;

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

// Synthetic dates only. The campaign has no canonical day or month yet.
Visit band(Result first = Result::Lost) {
    constexpr std::array<itinerary::Record, 3> source{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    return Visit(itinerary::Plan(source).choose(itinerary::Transport::LeaveWithBeto))
        .soundcheck(Amp::Jo)
        .reply(Reply::PromiseSaturday)
        .duel(first, first == Result::Lost ? Slot::Sunday : Slot::Saturday)
        .finishOpening()
        .leave(Exit::Radio);
}

void expect(CivilDate from, CivilDate to, int count) {
    const Entry entries[] = {{12, OriginalDuel, from}};
    const auto time = Calendar(to, entries).elapsed();
    require(time && time->fullMonths == count && time->distinctShows == 0, "Civil month discrepancy");
}

void monthBoundaries() {
    expect(2023y / January / 31, 2023y / January / 31, 0);
    expect(2023y / January / 31, 2023y / February / 27, 0);
    expect(2023y / January / 31, 2023y / February / 28, 1);
    expect(2023y / January / 31, 2023y / March / 30, 1);
    expect(2023y / January / 31, 2023y / March / 31, 2);
    expect(2023y / January / 31, 2023y / April / 29, 2);
    expect(2023y / January / 31, 2023y / April / 30, 3);
    expect(2023y / January / 31, 2023y / May / 30, 3);
    expect(2023y / January / 31, 2023y / May / 31, 4);
    expect(2022y / November / 30, 2023y / February / 27, 2);
    expect(2022y / November / 30, 2023y / February / 28, 3);
    expect(2023y / November / 30, 2024y / February / 28, 2);
    expect(2023y / November / 30, 2024y / February / 29, 3);
    expect(2024y / February / 29, 2024y / May / 28, 2);
    expect(2024y / February / 29, 2024y / May / 29, 3);
    expect(2024y / February / 29, 2025y / February / 28, 12);
    expect(2024y / February / 29, 2025y / March / 28, 12);
    expect(2024y / February / 29, 2025y / March / 29, 13);
    expect(2099y / November / 30, 2100y / February / 28, 3);
    expect(1999y / November / 30, 2000y / February / 29, 3);
}

void unlock() {
    constexpr Entry itinerary[] = {
        {33, CompletedShow, 2023y / November / 29}, {92, CompletedShow, 2023y / November / 30},
        {76, OriginalDuel, 2023y / November / 30},  {2, CompletedShow, 2023y / November / 30},
        {3, Travel, 2023y / December / 1},          {4, Rehearsal, 2023y / December / 4},
        {5, Abandoned, 2023y / December / 4},       {6, Duel, 2023y / December / 4},
        {12, CompletedShow, 2024y / January / 1},   {9, CompletedShow, 2024y / January / 1},
        {2, CompletedShow, 2023y / November / 30}, // delayed confirmation
        {76, OriginalDuel, 2023y / November / 30},  {42, CompletedShow, 2024y / February / 12}};
    const Visit offered = band();
    const Visit lost = offered.choose(booking::Route::Decline);
    const Calendar three(2024y / February / 29, std::span{itinerary}.first(12));
    const Calendar early(2024y / February / 28, itinerary);
    const Calendar ready(2024y / February / 29, itinerary);
    require(three.elapsed().value().distinctShows == 3 && three.elapsed().value().fullMonths == 3 &&
                !three.canRematch(lost),
            "Counted a prior show, standby, replay, rehearsal or duel");
    require(early.elapsed().value().distinctShows == 4 && early.elapsed().value().fullMonths == 2 &&
                !early.canRematch(lost),
            "Ninety days substituted for three full months");
    rejects([&] { (void)three.rematch(lost, Result::Won); }, "Fewer than four shows");
    rejects([&] { (void)early.rematch(lost, Result::Won); }, "Early rematch");
    const auto elapsed = ready.elapsed().value();
    require(elapsed.distinctShows == 4 && elapsed.fullMonths == 3 && lost.canRematch(elapsed) &&
                ready.canRematch(lost),
            "Exact joint threshold failed");
    require(!ready.canRematch(offered), "Offer has not been resolved");
    rejects([&] { (void)ready.rematch(offered, Result::Lost); }, "Bypassed pending first contract");
    const auto won = band(Result::Won).choose(booking::Route::Decline);
    require(won.liaWantsWrittenDeal() && !ready.canRematch(won), "Win granted rematch");
    rejects([&] { (void)ready.rematch(won, Result::Won); }, "Broke a promise and retried");
    for (auto result : {Result::Won, Result::Lost}) {
        const auto after = ready.rematch(lost, result);
        const auto replay = ready.rematch(after, result);
        const bool victory = result == Result::Won;
        require(!ready.canRematch(after) && replay.invitedByLia() == victory &&
                    replay.hasBlueprint() == victory && replay.hasPracticeRecording() == !victory &&
                    replay.initialResult() == Result::Lost && replay.slot() == Slot::Sunday &&
                    replay.balance() == lost.balance() && replay.ninaTrustDelta() == lost.ninaTrustDelta() &&
                    replay.owesJo() == lost.owesJo() && replay.reputation() == lost.reputation() &&
                    replay.date() == lost.date(),
                "Calendar changed original facts");
        rejects([&] { (void)ready.rematch(after, victory ? Result::Lost : Result::Won); },
                "Rematch outcome changed");
    }
}

void trips() {
    constexpr Entry trip[] = {{1, OriginalDuel, 2023y / January / 31},
                              {2, Travel, 2023y / March / 1},
                              {3, Travel, 2023y / April / 30},
                              {4, Rehearsal, 2023y / April / 30}};
    const auto lost = band().choose(booking::Route::BeloHorizonte).depart().settle();
    const Calendar onlyTravel(2023y / April / 30, trip);
    require(onlyTravel.elapsed().value().fullMonths == 3 && !onlyTravel.elapsed().value().distinctShows &&
                !onlyTravel.canRematch(lost),
            "Trips invented a later performance");
    const Calendar missingAnchor(2023y / April / 30, std::span{trip}.subspan(1));
    const Calendar missingToday(std::nullopt, trip);
    const Calendar empty(std::nullopt, {});
    for (const auto &unknown : {missingAnchor, missingToday, empty}) {
        require(!unknown.elapsed() && !unknown.canRematch(lost), "Invented a date");
        rejects([&] { (void)unknown.rematch(lost, Result::Won); }, "Rematch without reference dates");
    }
}

void invalid() {
    constexpr CivilDate today = 2024y / February / 29;
    const Entry first{1, OriginalDuel, 2023y / November / 30};
    const Entry show{2, CompletedShow, 2024y / January / 8};
    const Entry exact[] = {first, show, first, show};
    require(Calendar(today, exact).elapsed().value().distinctShows == 1, "Counted duplicate ID");
    const auto rejectEntry = [&](Entry extra) {
        const Entry log[] = {first, show, extra};
        rejects([&] { (void)Calendar(today, log); }, "Accepted invalid timeline");
    };
    rejectEntry({2, CompletedShow, 2024y / January / 9});
    rejectEntry({2, Abandoned, 2024y / January / 8});
    rejectEntry({3, Travel, 2024y / January / 7});
    rejectEntry({3, Travel, 2024y / March / 1});
    rejectEntry({3, OriginalDuel, 2024y / January / 8});
    rejectEntry({0, CompletedShow, 2024y / January / 9});
    rejectEntry({-1, CompletedShow, 2024y / January / 9});
    rejectEntry({3, Kind{}, 2024y / January / 9});
    rejectEntry({3, Kind(99), 2024y / January / 9});
    rejectEntry({3, CompletedShow, 2024y / February / 30});
    rejectEntry({3, CompletedShow, CivilDate{}});
    rejects([&] { (void)Calendar(2023y / February / 29, {}); }, "Accepted a non-leap February 29");
    rejects([&] { (void)Calendar(2100y / February / 29, {}); }, "Century leap rule");
    rejects([&] { (void)Calendar(2023y / November / 29, exact); }, "Future duel accepted");
}
} // namespace

int main() {
    try {
        monthBoundaries();
        unlock();
        trips();
        invalid();
        std::cout << "Calendar OK: 20 anniversaries, joint gate, missing dates, travel, order and retries\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
