#include "../src/stage/sabara.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career::betim;
using career::itinerary::Plan;
using career::itinerary::Transport;
using events::History;
using events::Id;
using enum career::v1::Event;
using namespace riffstorm::stage::betim::sabara;
using enum festival::Choice;

constexpr std::array<career::itinerary::Record, 3> records{
    {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const Plan plan(records);
int checks = 0, preparations = 0;
void check(bool ok, const char *why) {
    ++checks;
    if (!ok)
        throw std::runtime_error(why);
}
bool says(Line line, std::string_view word) {
    return line.speech.find(word) != line.speech.npos ||
           line.continuation.find(word) != line.continuation.npos;
}
Scene inspect(const History &h, const std::optional<Record> &memory = std::nullopt) {
    ++preparations;
    const auto before = h;
    const auto scene = prepare(h, memory);
    check(scene.visible() && scene.entrance && scene.road && scene == prepare(h, memory),
          "Missing or unstable scene");
    check(before.balance() == h.balance() && std::ranges::equal(before.events(), h.events()),
          "Scene wrote history");
    check(scene.origin == h.visit()->date()->route() && scene.previous == h.visit()->date()->receipt(),
          "Wrong contract");
    check(bool(scene.promise) == h.visit()->liaWantsWrittenDeal() &&
              bool(scene.pedal) == h.visit()->hasPedal() && bool(scene.cable) == h.visit()->hasConnector(),
          "Lost Saturday or gear");
    for (auto line : {scene.entrance, scene.road, scene.terms, scene.rehearsal, scene.favor, scene.promise,
                      scene.pedal, scene.cable}) {
        if (!line)
            continue;
        check(!line.role.empty() && line.speech.starts_with("“") && line.continuation.ends_with("”"),
              "Incomplete dialogue");
        check(!says(line, "R$") && !says(line, "pagantes") && !says(line, "convite"),
              "Invented pay, audience or rematch");
    }
    return scene;
}
History table(Slot slot, Reply reply, bool loan = true, Result result = Result::Won) {
    const auto opening = Visit(plan.choose(Transport::LeaveWithBeto))
                             .soundcheck(loan ? Amp::Jo : Amp::Own)
                             .reply(reply)
                             .duel(result, slot)
                             .finishOpening()
                             .leave(Exit::Radio);
    return recap::evidence(plan, opening);
}
History trip(const History &h, Route route) {
    check(!prepare(h).visible(), "Before signing");
    const auto contract = h.record({Id::Contract, int(route)});
    check(!prepare(contract).visible(), "Signature treated as settlement");
    const auto arrived = contract.record({Id::Depart});
    check(!prepare(arrived).visible(), "Travel treated as settlement");
    return arrived;
}

void divinopolis() {
    const auto arrival = trip(table(Slot::Sunday, Reply::PromiseSaturday), Route::Divinopolis);
    const festival::Session session(arrival);
    const auto lia = session.choose(ExtraLia), jo = session.choose(HelpJo);
    check(!prepare(jo.history(), jo.record()).visible() && !prepare(lia.history(), lia.record()).visible(),
          "Festival still pending");

    const auto paid = arrival.record({Id::Settlement});
    const auto pending = inspect(paid);
    check(pending.afternoon == Afternoon::Pending && !pending.rehearsal && !pending.rejectedMemory &&
              pending.previous->gross == 35000 && pending.previous->result() == 27000 &&
              says(pending.road, "combinado"),
          "Fixed fee or missing rehearsal");
    const auto extra = inspect(paid, lia.record());
    check(extra.afternoon == Afternoon::ExtraLia && !extra.rejectedMemory && says(extra.rehearsal, "baixo") &&
              says(extra.favor, "montagem"),
          "Extra erased the loan");
    const auto helped = paid.record({Id::Reunion});
    const auto later = inspect(helped, lia.record());
    check(later.afternoon == Afternoon::ExtraLia && later.rehearsal == extra.rehearsal &&
              says(later.favor, "Bancada aberta") && helped.balance() == paid.balance(),
          "Late help overwrote Lia");
    check(inspect(helped).afternoon == Afternoon::Pending, "Late help mistaken for early help");
    const auto invalid = inspect(helped, jo.record());
    check(invalid.rejectedMemory && invalid.afternoon == Afternoon::Pending && !invalid.rehearsal,
          "Incompatible setup accepted");

    const auto mounted = jo.history().record({Id::Settlement});
    const auto setup = inspect(mounted, jo.record());
    check(setup.afternoon == Afternoon::HelpedJo && says(setup.rehearsal, "bancada") && !setup.favor &&
              setup == inspect(mounted),
          "Early reunion ignored");
    const auto wrong = inspect(mounted, lia.record());
    check(wrong.rejectedMemory && wrong.afternoon == Afternoon::HelpedJo &&
              wrong.rehearsal == setup.rehearsal,
          "Contradiction erased confirmed event");
    check(inspect(History(plan).resume(mounted.events()), jo.record()) == setup &&
              inspect(History(plan).resume(helped.events()), lia.record()) == later,
          "Replay chose the wrong city");
    const auto other =
        trip(table(Slot::Sunday, Reply::RehearseWithLia), Route::Divinopolis).record({Id::Settlement});
    check(other.balance() == paid.balance() && inspect(other, lia.record()).rejectedMemory,
          "Same cash bound another band's rehearsal");
    const auto gear =
        table(Slot::Sunday, Reply::RehearseWithLia, false).record({Id::Pedal}).record({Id::Connector});
    const auto own = trip(gear, Route::Divinopolis);
    const auto memory = festival::Session(own).choose(ExtraLia).record();
    const auto noLoan = inspect(own.record({Id::Settlement}), memory);
    check(noLoan.afternoon == Afternoon::ExtraLia && !noLoan.favor && says(noLoan.pedal, "pedal de volume") &&
              says(noLoan.cable, "fita vermelha"),
          "Own amp or workshop forgotten");
}

void tickets() {
    const auto h = trip(table(Slot::Saturday, Reply::RehearseWithLia), Route::SeteLagoas);
    struct Example {
        int count, net;
        const char *memory;
    };
    for (auto sample : std::array<Example, 5>{{{0, -8000, "garantia"},
                                               {32, 0, "bumbo"},
                                               {132, 25000, "porta"},
                                               {133, 25250, "porta"},
                                               {200, 42000, "porta"}}}) {
        const auto paid = h.record({Id::Settlement, sample.count});
        const auto each = inspect(paid);
        check(each.previous->payers == sample.count && each.previous->result() == sample.net &&
                  says(each.road, "solo foi inteiro") && says(each.terms, sample.memory),
              "Door receipts mixed");
        check(says(each.road, "um canhoto pago") == !sample.count &&
                  each.afternoon == Afternoon::NotApplicable && !each.rehearsal &&
                  says(each.favor, "montagem"),
              "Invented ticket or festival");
        const auto later = inspect(paid.record({Id::Reunion}));
        check(later.terms == each.terms && later.previous == each.previous && says(later.favor, "Sabará"),
              "Loan altered ticket settlement");
    }
}

void bhAndGarage() {
    const auto broken = table(Slot::Saturday, Reply::PromiseSaturday);
    const auto bh = trip(broken, Route::BeloHorizonte).record({Id::Settlement});
    const auto paid = inspect(bh);
    check(says(paid.road, "garantido") && says(paid.terms, "sem o solo") && says(paid.terms, "só em BH") &&
              paid.previous->payout() == 25200 && !paid.previous->payers && !paid.rehearsal,
          "BH terms or long solo");
    const auto home = broken.record({Id::Contract, int(Route::Decline)});
    const auto garage = inspect(home);
    check(garage.tapePending() && !garage.previous && says(garage.road, "Se a fita") &&
              says(garage.road, "sem bis") && !garage.terms && !garage.rehearsal &&
              home.balance() == broken.balance(),
          "Invented tape selection");
    for (const auto &h : {bh, home}) {
        const auto first = inspect(h);
        const auto last = inspect(h.record({Id::Reunion}));
        check(says(first.promise, "quero por escrito") && first.promise == last.promise &&
                  says(first.favor, "montagem") && says(last.favor, "aberta"),
              "Debt changed promise");
    }
    const auto defeated = table(Slot::Sunday, Reply::PromiseSaturday, false, Result::Lost)
                              .record({Id::Contract, int(Route::Decline)});
    const auto invited = defeated.record({Id::Rematch, 3, 4, int(Result::Won)});
    check(invited.visit()->invitedByLia() && inspect(invited) == inspect(defeated),
          "Rematch invented an encore");
}
} // namespace

int main() {
    try {
        check(!prepare(History(plan)).visible(), "Scene before Betim");
        divinopolis();
        tickets();
        bhAndGarage();
        std::cout << "Sabara scene OK: " << preparations << " histories, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}