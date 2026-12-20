#include "../src/career/betim_workshop.h"
#include <algorithm>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using namespace career::betim::workshop;
using booking::Route;
using events::History;
using events::Id;
using itinerary::Plan;
using itinerary::Record;
using enum itinerary::Transport;
using enum v1::Event;

constexpr std::array<Record, 4> rehearsal{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
constexpr std::array<Record, 3> promotion{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
constexpr std::array actions{Action::Pedal,      Action::Connector,     Action::Divinopolis,
                             Action::SeteLagoas, Action::BeloHorizonte, Action::DeclineDario,
                             Action::DeclineAll};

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

void same(const History &left, const History &right) {
    require(left.balance() == right.balance() && std::ranges::equal(left.events(), right.events()),
            "A repeated action changed the history");
}

History opening(const Plan &source, itinerary::Transport transport, Amp amp, Reply answer, Result result,
                Slot slot) {
    return History(source)
        .record({Id::Transport, int(transport)})
        .record({Id::Amp, int(amp)})
        .record({Id::Reply, int(answer)})
        .record({Id::Duel, int(result), int(slot)})
        .record({Id::Opening});
}

History jo() {
    return opening(Plan(rehearsal), Van, Amp::Own, Reply::PromiseSaturday, Result::Won, Slot::Sunday)
        .record({Id::Exit, int(Exit::SkipRadio)});
}

History beto() {
    return opening(Plan(promotion), LeaveWithBeto, Amp::Jo, Reply::RehearseWithLia, Result::Won,
                   Slot::Saturday)
        .record({Id::Exit, int(Exit::Radio)});
}

void matrix() {
    int count = 0;
    for (auto transport : {Van, LeaveWithBeto}) {
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (transport == Van && amp == Amp::Jo)
                continue;
            for (auto answer : {Reply::PromiseSaturday, Reply::RehearseWithLia}) {
                for (int variant = 0; variant < 3; ++variant) {
                    const auto result = variant == 0 ? Result::Lost : Result::Won;
                    const auto slot = variant == 2 ? Slot::Saturday : Slot::Sunday;
                    const auto show = opening(Plan(promotion), transport, amp, answer, result, slot);
                    for (auto exit : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio}) {
                        const auto atTable = show.record({Id::Exit, int(exit)});
                        const auto before = atTable;
                        const auto board = preview(atTable);
                        const auto visit = atTable.visit().value();
                        require(!board.selected && board.balance == atTable.balance(),
                                "Preview prepaid a contract");
                        for (std::size_t i = 0; i < actions.size(); ++i) {
                            const auto action = actions[i];
                            const auto option = board.get(action);
                            require(int(action) == int(i) + 1 && option.action == action,
                                    "Unstable UI action");
                            if (option.route)
                                require(option.available() == visit.canChoose(*option.route) &&
                                            option.terms == booking::quote(*option.route),
                                        "Route availability or price drift");
                            if (!option.available()) {
                                rejects([&] { (void)confirm(atTable, action); }, "Confirmed blocked action");
                                continue;
                            }
                            const auto next = confirm(atTable, action);
                            same(confirm(next, action), next);
                            require(next.events().size() == atTable.events().size() + 1 &&
                                        next.balance() == board.balance - option.cost,
                                    "Confirmation did not match the preview");
                            if (option.route) {
                                const auto closed = preview(next);
                                require(closed.selected == option.route && option.cost == 0 &&
                                            !next.visit()->date()->departed() &&
                                            !next.visit()->date()->receipt(),
                                        "Signed date travelled, paid or disappeared");
                                for (const auto &row : closed.options)
                                    require(!row.available() && row.block == Block::Closed,
                                            "Table stayed open");
                            }
                        }
                        same(before, atTable);
                        ++count;
                    }
                }
            }
        }
    }
    require(count == 36, "Skipped workshop branches");
}

void shop() {
    const auto table = jo();
    const auto board = preview(table);
    require(board.balance == 78'900 && board.get(Action::Pedal).cost == 9'000 &&
                board.get(Action::Connector).cost == 2'500,
            "Workshop price mismatch");
    const auto bought = confirm(table, Action::Pedal);
    require(bought.balance() == 69'900 && bought.visit()->hasPedal() &&
                preview(bought).get(Action::Pedal).block == Block::Owned,
            "Pedal purchase");
    const auto both = confirm(bought, Action::Connector);
    require(both.balance() == 67'400 && both.visit()->hasConnector() &&
                preview(both).get(Action::Connector).block == Block::Owned,
            "Connector purchase");
    same(confirm(confirm(both, Action::Connector), Action::Pedal), both);
    const auto reverse = confirm(confirm(table, Action::Connector), Action::Pedal);
    require(reverse.balance() == both.balance() && reverse.visit()->hasConnector() &&
                reverse.visit()->hasPedal(),
            "Order changed the cost");
    const auto declined = confirm(bought, Action::DeclineDario);
    const auto independent = preview(declined);
    require(!independent.selected && independent.get(Action::Divinopolis).available() &&
                independent.get(Action::BeloHorizonte).block == Block::Declined &&
                independent.get(Action::DeclineDario).block == Block::Declined &&
                independent.get(Action::DeclineAll).available() && declined.balance() == bought.balance(),
            "Rejecting Dario also lost Jo");
    rejects([&] { (void)confirm(declined, Action::BeloHorizonte); }, "Signed with rejected manager");
    const auto festival = independent.get(Action::Divinopolis);
    require(festival.minNet == 27'000 && festival.maxNet == 27'000 && festival.terms.travel == 8'000,
            "Divinopolis net preview");
    const auto signedDate = confirm(declined, Action::Divinopolis);
    const auto away = signedDate.record({Id::Depart});
    const auto paid = away.record({Id::Settlement});
    require(signedDate.balance() == 69'900 && away.balance() == 61'900 && paid.balance() == 96'900,
            "Divinopolis timing");
    same(confirm(confirm(confirm(paid, Action::Pedal), Action::DeclineDario), Action::Divinopolis), paid);
    rejects([&] { (void)confirm(paid, Action::Connector); }, "Retroactive purchase");
    rejects([&] { (void)confirm(paid, Action::DeclineAll); }, "Cancelled paid show");
}

void gate() {
    const auto table = beto();
    const auto board = preview(table);
    require(board.balance == 102'000 && table.visit()->owesJo() && table.visit()->hasBlueprint() &&
                board.get(Action::Pedal).block == Block::Favor &&
                board.get(Action::Connector).block == Block::Favor,
            "Accessed Jo's workshop on credit");
    const auto offer = board.get(Action::SeteLagoas);
    require(offer.available() && offer.cost == 0 && offer.terms.travel == 8'000 &&
                offer.terms.capacity == 200 && offer.terms.perPayer == 250 && offer.terms.guarantee == 0 &&
                offer.minNet == -8'000 && offer.maxNet == 42'000 && offer.breakEven == 32,
            "Gate economics");
    const auto agreed = confirm(confirm(table, Action::DeclineDario), Action::SeteLagoas);
    require(agreed.balance() == board.balance && !agreed.visit()->date()->receipt(), "Invented an audience");
    const auto road = agreed.record({Id::Depart});
    require(road.balance() == 94'000 && !road.visit()->date()->receipt(), "Paid before performance");
    rejects([&] { (void)road.record({Id::Settlement}); }, "Treated unknown public as zero");
    for (int n = 0; n <= offer.terms.capacity; ++n) {
        const auto paid = road.record({Id::Settlement, n});
        const auto net = paid.balance() - board.balance;
        require(net == offer.minNet + n * offer.terms.perPayer && (net == 0) == (n == offer.breakEven) &&
                    net <= offer.maxNet,
                "Sete Lagoas preview differs from actual payout");
        if (n == 133)
            require(paid.balance() == 127'250, "Lost half a real");
        same(confirm(paid, Action::SeteLagoas), paid);
    }
    const auto dario = board.get(Action::BeloHorizonte);
    require(dario.terms.guarantee == 28'000 && dario.terms.commission == 2'800 && dario.terms.travel == 0 &&
                dario.minNet == 25'200 && dario.maxNet == 25'200 && dario.breakEven == 0,
            "Manager cut");
    const auto bh = confirm(table, Action::BeloHorizonte);
    const auto settled = bh.record({Id::Depart}).record({Id::Settlement});
    require(bh.balance() == board.balance && settled.balance() == 127'200, "BH paid early or took two cuts");
    same(confirm(settled, Action::BeloHorizonte), settled);
    const auto tape = confirm(table, Action::DeclineAll);
    require(preview(tape).selected == Route::Decline && tape.balance() == board.balance &&
                tape.visit()->owesJo() && !tape.visit()->date()->receipt(),
            "Refusal paid or erased a favor");
    rejects([&] { (void)confirm(tape, Action::SeteLagoas); }, "Reversed refusal");
}

void blocked() {
    const auto show =
        opening(Plan(rehearsal), Van, Amp::Own, Reply::PromiseSaturday, Result::Won, Slot::Saturday);
    rejects([&] { (void)preview(History(Plan(rehearsal))); }, "Opened before Betim");
    rejects([&] { (void)preview(show); }, "Opened before exit");
    rejects([&] { (void)confirm(show, Action::DeclineAll); }, "Choice before exit");
    const auto broken = show.record({Id::Exit, int(Exit::SkipRadio)});
    const auto offers = preview(broken);
    require(offers.get(Action::Divinopolis).block == Block::BrokenPromise &&
                offers.get(Action::SeteLagoas).block == Block::BrokenPromise &&
                offers.get(Action::BeloHorizonte).available() && broken.visit()->ninaTrustDelta() == -10,
            "Broken promise still produced a referral");
    const auto lost =
        opening(Plan(rehearsal), Van, Amp::Own, Reply::PromiseSaturday, Result::Lost, Slot::Sunday)
            .record({Id::Exit, int(Exit::SkipRadio)});
    const auto bothBlocked = preview(
        opening(Plan(promotion), LeaveWithBeto, Amp::Jo, Reply::PromiseSaturday, Result::Lost, Slot::Sunday)
            .record({Id::Exit, int(Exit::Radio)}));
    require(bothBlocked.get(Action::Pedal).block == Block::Blueprint &&
                bothBlocked.get(Action::Connector).block == Block::Favor,
            "Pedal hint should explain the missing design when both requirements are missing");
    const auto after = preview(lost);
    require(after.get(Action::Pedal).block == Block::Blueprint && after.get(Action::Connector).available() &&
                after.get(Action::Divinopolis).block == Block::NoReferral &&
                after.get(Action::SeteLagoas).block == Block::NoReferral,
            "Loss got blueprint or sponsor");
    rejects([&] { (void)after.get(Action(0)); }, "Unknown menu key");
    rejects([&] { (void)confirm(lost, Action(55)); }, "Unknown confirmation");
}

void budget() {
    // The cheapest legal chapter with an upgraded pickup can still fund both
    // purchases and a van. Never manufacture an overdraft in the campaign.
    constexpr std::array<Record, 4> low{
        {{Decision, int(Choice::Promote)}, {Garage, 25}, {Upgrade, 150}, {Club, 0}}};
    const auto table = opening(Plan(low), Van, Amp::Own, Reply::PromiseSaturday, Result::Won, Slot::Sunday)
                           .record({Id::Exit, int(Exit::SkipRadio)});
    const auto bought = confirm(confirm(table, Action::Connector), Action::Pedal);
    const auto option = preview(bought).get(Action::Divinopolis);
    require(bought.balance() == 40'200 && option.available(), "Unexpected lack of funds");
    const auto travel = option.terms.travel;
    require(!booking::Date(travel - 1, booking::Referral::Jo).canChoose(Route::Divinopolis) &&
                booking::Date(travel, booking::Referral::Jo).canChoose(Route::Divinopolis),
            "Travel threshold lost one cent");
}
} // namespace

int main() {
    try {
        matrix();
        shop();
        gate();
        blocked();
        budget();
        std::cout << "Betim workshop OK: 36 branches, 7 keys, 201 gate sizes, purchases and refusals\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
