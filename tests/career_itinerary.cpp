#include "../src/career/itinerary.h"
#include <iostream>

namespace {
using namespace career;
using namespace career::itinerary;
using enum v1::Event;
using enum Transport;

constexpr std::array<Record, 4> demo{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void rejects(auto operation, const char *message) {
    try {
        operation();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error(message);
}

void milestones() {
    const std::array<int, 4> changes{0, 180, -150, 599};
    const std::array<int, 4> cash{0, 180, 30, 629};
    const std::array<Stage, 4> stages{Stage::Garage, Stage::Club, Stage::Club, Stage::Complete};
    const std::array<int, 4> performed{0, 1, 1, 2};
    for (std::size_t n = 0; n < demo.size(); ++n) {
        const Plan prior(std::span<const Record>{demo}.first(n));
        require(!prior.preview(Van) && !prior.preview(LeaveWithBeto), "Offered transport before bar");
        rejects([&] { (void)prior.choose(Van); }, "Charged transport before bar");

        const Plan plan(std::span<const Record>{demo}.first(n + 1));
        require(plan.milestones().size() == n + 1 && plan.shows() == performed[n],
                "Counting purchases as shows");
        require(plan.chapter().stage == stages[n] && plan.balance() == cash[n], "Stage mismatch");
        const auto &entry = plan.milestones().back();
        require(entry.record == demo[n] && entry.cashChange == changes[n] && entry.balance == cash[n],
                "Milestone did not preserve source record and balance");
    }
    require(Plan(demo).chapter() == State{Stage::Complete, Choice::Rehearse, 629, 32, 75, 2, 599, 90},
            "Garage rehearsal totals");
}

void routes() {
    static_assert(storyYear == std::chrono::year{2006} && chapterOne == City::Contagem &&
                  nextStop == City::Betim);
    static_assert(curbClock == std::chrono::minutes{40} && fromBarToBetim == std::chrono::weeks{2});
    const Plan start(demo);
    const auto ride = start.preview(Van);
    const auto stay = start.preview(LeaveWithBeto);
    require(ride && ride->cost == 60 && ride->balance == 569 && ride->firstSoundcheck() &&
                ride->practiceOnOwnGuitar() && ride->meetJo() == Meeting::Backstage && !ride->loanOffered() &&
                !ride->collectTomorrowAt(),
            "Nina's van and backstage meeting");
    require(stay && !stay->cost && stay->balance == 629 && !stay->firstSoundcheck() &&
                stay->meetJo() == Meeting::AmpCollection && stay->loanOffered() &&
                stay->collectTomorrowAt() == std::chrono::hours{12},
            "Beto's amp pickup");
    require(!start.transport() && start.balance() == 629, "Preview changed closing balance");
    for (auto option : {Van, LeaveWithBeto}) {
        const auto chosen = start.choose(option);
        const auto again = chosen.choose(option);
        require(again.transport() == start.preview(option) && again.balance() == (option == Van ? 569 : 629),
                "Transport charged twice");
        require(again.chapter() == start.chapter() && again.shows() == 2 && again.milestones().size() == 4,
                "Travel altered v1 or paid a third show");
        const auto other = option == Van ? LeaveWithBeto : Van;
        require(!chosen.preview(other), "Conflicting route offered");
        rejects([&] { (void)chosen.choose(other); }, "Changed a confirmed route");
    }
    require(!start.transport() && start.balance() == 629, "Changed original projection");
    require(!quote(59, Van) && quote(60, Van).value().balance == 0 &&
                quote(0, LeaveWithBeto).value().balance == 0,
            "Van minimum funds");
    rejects([] { quote(-1, Van); }, "Negative budget");
    rejects([] { quote(100, Transport(9)); }, "Unknown route");
}

void retries() {
    const std::array<Record, 8> duplicate{demo[0], demo[0], demo[1], demo[2],
                                          demo[3], demo[1], demo[2], demo[3]};
    const Plan replay(duplicate);
    require(replay.chapter() == Plan(demo).chapter() && replay.shows() == 2 &&
                replay.milestones().size() == 4 && replay.choose(Van).balance() == 569,
            "Duplicated cash or shows");
    auto broken = demo;
    broken[2] = {Garage, 81};
    rejects([&] { (void)Plan(broken); }, "Accepted contradictory garage results");
    broken[2] = {Upgrade, 149};
    rejects([&] { (void)Plan(broken); }, "Accepted changed pickup price");
    broken[1] = {Garage, 20};
    broken[2] = {Upgrade, 150};
    rejects([&] { (void)Plan(broken); }, "Bought pickup below price");
    rejects([] { (void)Plan(std::span<const Record>{demo}.subspan(1)); }, "Missing initial choice");
}

int allOutcomes() {
    int scenarios = 0;
    for (auto decision : {Choice::Rehearse, Choice::Promote}) {
        for (int garage = 0; garage <= 100; ++garage) {
            const int fee = 100 + garage + (decision == Choice::Promote ? 25 : 0);
            const int reputation = (decision == Choice::Promote ? 12 : 0) + 5 + garage / 10;
            for (bool upgrade : {false, true}) {
                if (upgrade && fee < 150)
                    continue;
                for (int bar = 0; bar <= 100; ++bar) {
                    std::array<Record, 4> events{{{Decision, int(decision)}, {Garage, garage}}};
                    std::size_t count = 2;
                    if (upgrade)
                        events[count++] = {Upgrade, 150};
                    events[count++] = {Club, bar};
                    const Plan plan(std::span<const Record>{events}.first(count));
                    const int barFee = 200 + 2 * bar + 3 * reputation +
                                       (decision == Choice::Rehearse ? 80 : 0) + (upgrade ? 100 : 0);
                    const int expected = fee - (upgrade ? 150 : 0) + barFee;
                    require(plan.chapter().choice == decision && plan.chapter().guitar == (upgrade ? 2 : 1) &&
                                plan.chapter().lastPay == barFee && plan.balance() == expected &&
                                plan.choose(Van).balance() == expected - 60 &&
                                plan.choose(LeaveWithBeto).balance() == expected,
                            "Changed chapter economy");
                    ++scenarios;
                }
            }
        }
    }
    return scenarios;
}
} // namespace

int main() {
    try {
        milestones();
        routes();
        retries();
        const auto scenarios = allOutcomes();
        require(scenarios == 33229, "Coverage of valid v1 outcomes");
        std::cout << "Itinerary OK: " << scenarios << " v1 outcomes, two routes and retry safety\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
