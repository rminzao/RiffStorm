#include "../src/game/betim_table.h"
#include <algorithm>
#include <deque>
#include <iostream>
#include <set>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::Id;
using tour::table::Command;
using tour::table::Controller;
using tour::table::Page;
using workshop::Action;
using enum itinerary::Transport;
using enum v1::Event;
using Key = std::vector<int>;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

struct Coverage {
    int origins{}, states{}, edges{}, choices{}, simulations{}, returns{}, longestBack{};
} coverage;

Action actionFor(const events::Command &event) {
    switch (event.id) {
    case Id::Pedal:
        return Action::Pedal;
    case Id::Connector:
        return Action::Connector;
    case Id::DeclineDario:
        return Action::DeclineDario;
    case Id::Contract:
        switch (Route(event.first.value())) {
        case Route::Divinopolis:
            return Action::Divinopolis;
        case Route::SeteLagoas:
            return Action::SeteLagoas;
        case Route::BeloHorizonte:
            return Action::BeloHorizonte;
        case Route::Decline:
            return Action::DeclineAll;
        }
        break;
    default:
        break;
    }
    throw std::runtime_error("Unexpected event in the table, including travel or settlement");
}

Key decisions(const Controller &state) {
    const auto rows = state.history().events();
    check(rows.size() >= 6 && rows.size() <= 10, "Invalid number of decisions");
    Key result;
    for (const auto &event : rows.subspan(6)) {
        const int key = int(actionFor(event.command));
        check(std::ranges::find(result, key) == result.end(), "Repeated an accepted action");
        result.push_back(key);
    }
    return result;
}

// Distinguish the SAME page reached from different parents. The public Back
// operation on a copy exposes its entire return path without a test hook.
// Every visited state must also reach Exit without adding a single row.
Key fingerprint(const Controller &state) {
    constexpr int maxDepth = 16;
    auto probe = state;
    Key signature = decisions(state);
    signature.push_back(-1);
    for (int depth = 0; depth <= maxDepth; ++depth) {
        const bool ended = probe.page() == Page::Exit;
        const int count = probe.count();
        check(ended ? count == 0 : (count >= 1 && count <= 2), "Unusable page");
        check(probe.command(-1) == Command::None && probe.command(count) == Command::None,
              "Exposed a hidden command");
        const auto focus = probe.focus();
        signature.insert(signature.end(), {int(probe.page()), focus ? int(focus->action) : 0,
                                           int(probe.command(0)), int(probe.command(1))});
        if (ended) {
            check(!probe.back() && !probe.choose(0), "Left the terminal state");
            coverage.longestBack = (std::max)(coverage.longestBack, depth);
            return signature;
        }
        check(probe.back(), "Back failed before Exit");
        check(std::ranges::equal(probe.history().events(), state.history().events()) &&
                  probe.board().balance == state.board().balance,
              "Back changed accepted choices");
    }
    throw std::runtime_error("No bounded exit from the current state");
}

bool confirms(Command command) {
    return command == Command::Buy || command == Command::Sign || command == Command::DeclineDario ||
           command == Command::DeclineAll;
}

struct Graph {
    Controller root;
    std::set<Key> visited, required, confirmed;
    std::deque<Controller> queue;

    explicit Graph(const Controller &start) : root(start) {}

    void enqueue(Controller state) {
        const auto signature = fingerprint(state);
        if (visited.insert(signature).second) {
            check(visited.size() <= 4096, "Unbounded navigation state growth");
            queue.push_back(std::move(state));
        } else
            ++coverage.returns;
    }

    void invariant(const Controller &state) {
        const auto log = state.history().events();
        check(std::ranges::equal(root.history().events(), log.first(6)), "Replaced opening history");
        const auto current = state.visit();
        const auto &origin = root.opening();
        check(state.opening().balance() == origin.balance() && current.reputation() == origin.reputation() &&
                  current.ninaTrustDelta() == origin.ninaTrustDelta() &&
                  current.owesJo() == origin.owesJo() && current.referral() == origin.referral() &&
                  current.slot() == origin.slot() && current.initialResult() == origin.initialResult(),
              "Table rewrote the performance");
        const auto accepted = decisions(state);
        const auto has = [&](Action key) { return std::ranges::find(accepted, int(key)) != accepted.end(); };
        const auto &board = state.board();
        const bool signedDate = board.selected.has_value();
        check(current.hasPedal() == has(Action::Pedal) && current.hasConnector() == has(Action::Connector),
              "Inventory and decision history differ");
        check(current.date().has_value() == signedDate &&
                  (!signedDate || (current.date()->route() == board.selected && !current.date()->departed() &&
                                   !current.date()->receipt() &&
                                   (state.page() == Page::Closed || state.page() == Page::Exit))),
              "A date travelled, settled or reopened");
        auto balance = root.board().balance;
        for (const auto &initial : root.board().options) {
            const auto item = board.get(initial.action);
            const bool removed = has(Action::DeclineDario) && initial.action == Action::BeloHorizonte;
            const bool eligible = initial.available() && !signedDate && !has(initial.action) && !removed;
            check(item.available() == eligible, "A purchase or refusal removed an unrelated offer");
            if (has(initial.action)) {
                check(initial.available(), "Accepted unavailable action");
                balance -= initial.cost;
            }
            if (eligible) {
                auto next = accepted;
                next.push_back(int(item.action));
                required.insert(next);
            }
        }
        check(balance == board.balance && balance == state.history().balance() &&
                  balance == current.balance(),
              "Unexplained change of cash");
        if (state.page() == Page::Offer) {
            const bool sete = state.focus()->route == Route::SeteLagoas;
            check(state.command(0) == Command::Review &&
                      state.command(1) == (sete ? Command::Simulate : Command::None),
                  "Simulation offered on the wrong date or hidden on Beto's offer");
        }
        if (state.page() == Page::Simulation) {
            const auto quote = state.simulation().projection();
            check(state.count() == 1 && state.command(0) == Command::Back &&
                      state.focus()->route == Route::SeteLagoas && state.focus()->available() &&
                      current.referral() == booking::Referral::Beto && !signedDate &&
                      quote.before == balance && quote.payers == 0 &&
                      quote.bhAvailable == board.get(Action::BeloHorizonte).available(),
                  "Stale or unavailable simulation after a purchase or manager decision");
            ++coverage.simulations;
        }
        if (state.page() == Page::Offers) {
            int shown = 0;
            for (const auto &[key, button] :
                 std::array{std::pair{Action::Divinopolis, Command::Divinopolis},
                            std::pair{Action::SeteLagoas, Command::SeteLagoas},
                            std::pair{Action::BeloHorizonte, Command::BeloHorizonte}}) {
                const bool available = board.get(key).available();
                const bool visible = state.command(0) == button || state.command(1) == button;
                check(visible == available, "Proposal row and referral disagree");
                shown += int(visible);
            }
            check(shown == state.count(), "Hidden or duplicate route");
        }
    }

    void transition(const Controller &state, int row) {
        auto next = state;
        const auto command = state.command(row);
        // Count navigation states only. Change the local hypothesis before
        // leaving to verify its value cannot affect the next offer or sale.
        if (state.page() == Page::Simulation)
            check(next.simulation().set(133), "Missing ticket control");
        check(next.choose(row), "Visible choice failed");
        if (command == Command::Simulate)
            check(next.page() == Page::Simulation && next.simulation().projection().payers == 0,
                  "Simulation did not start with a fresh projection");
        if (state.page() == Page::Simulation)
            check(next.page() == Page::Offer && next.focus()->route == Route::SeteLagoas &&
                      next.command(1) == Command::Simulate && next.board().balance == state.board().balance,
                  "Simulation lost its parent or applied the hypothesis");
        ++coverage.edges;
        const auto before = state.history().events();
        const auto after = next.history().events();
        check(after.size() >= before.size() && std::ranges::equal(before, after.first(before.size())),
              "Choice rewrote a prefix");
        if (confirms(command)) {
            const auto option = state.focus().value();
            check(row == 1 && option.available() && after.size() == before.size() + 1 &&
                      actionFor(after.back().command) == option.action && after.back().delta == -option.cost,
                  "Charge outside a reviewed, available choice");
            check((command == Command::Buy &&
                   (state.page() == Page::Pedal || state.page() == Page::Connector)) ||
                      (command == Command::Sign && state.page() == Page::Confirm) ||
                      (command == Command::DeclineDario && state.page() == Page::RefuseDario) ||
                      (command == Command::DeclineAll && state.page() == Page::RefuseAll),
                  "Skipped a review screen");
            auto retry = next;
            check(!retry.choose(row) && fingerprint(retry) == fingerprint(next),
                  "Stale confirmation still active");
            confirmed.insert(decisions(next));
            ++coverage.choices;
        } else {
            check(before.size() == after.size(), "A navigation click wrote an event");
            if (command == Command::Back || command == Command::Done) {
                auto other = state;
                check(other.back() && fingerprint(other) == fingerprint(next),
                      "Back button disagrees with controller");
            }
        }
        enqueue(std::move(next));
    }

    void run() {
        enqueue(root);
        while (!queue.empty()) {
            const auto node = std::move(queue.front());
            queue.pop_front();
            invariant(node);
            for (int row = 0; row < node.count(); ++row)
                transition(node, row);
            if (node.page() != Page::Exit) {
                auto previous = node;
                check(previous.back(), "Cannot return");
                ++coverage.edges;
                enqueue(std::move(previous));
            }
        }
        // For every ordered purchase/refusal prefix, the UI must be able to
        // confirm every remaining option on the board, including quitting.
        check(required == confirmed, "Reachable confirmation set differs from the board");
        ++coverage.origins;
        coverage.states += int(visited.size());
    }
};

void explore() {
    constexpr std::array<itinerary::Record, 4> records{
        {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    const itinerary::Plan plan(records);
    for (auto transport : {Van, LeaveWithBeto}) {
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (transport == Van && amp == Amp::Jo)
                continue;
            const auto arrival = Visit(plan.choose(transport)).soundcheck(amp);
            for (auto answer : {Reply::PromiseSaturday, Reply::RehearseWithLia}) {
                for (int branch = 0; branch < 3; ++branch) {
                    const auto played = arrival.reply(answer)
                                            .duel(branch == 0 ? Result::Lost : Result::Won,
                                                  branch == 2 ? Slot::Saturday : Slot::Sunday)
                                            .finishOpening();
                    for (auto exit : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio})
                        Graph(Controller(plan, played.leave(exit))).run();
                }
            }
        }
    }
    check(coverage.origins == 36 && coverage.choices > 0 && coverage.simulations > 0 && coverage.returns > 0,
          "Incomplete exploration");
}
} // namespace

int main() {
    try {
        explore();
        std::cout << "Table graph OK: " << coverage.origins << " starts, " << coverage.states << " states, "
                  << coverage.edges << " transitions, " << coverage.choices << " confirmations, "
                  << coverage.simulations << " simulations, " << coverage.returns
                  << " repeated states, max Back " << coverage.longestBack << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
