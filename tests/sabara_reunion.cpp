#include "../src/stage/sabara_reunion.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career::betim;
using namespace riffstorm::stage::betim::sabara;
using events::Id;
using enum career::v1::Event;
using enum festival::Choice;
using career::itinerary::Transport;

constexpr std::array<career::itinerary::Record, 3> records{
    {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const career::itinerary::Plan plan(records);
int calls = 0, checks = 0;
void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}
bool says(Line line, std::string_view word) {
    return line.speech.find(word) != line.speech.npos ||
           line.continuation.find(word) != line.continuation.npos;
}

History opening(Slot slot, Reply reply, Amp amp = Amp::Jo, Exit exit = Exit::Radio,
                Result result = Result::Won) {
    const auto visit = Visit(plan.choose(Transport::LeaveWithBeto))
                           .soundcheck(amp)
                           .reply(reply)
                           .duel(result, slot)
                           .finishOpening()
                           .leave(exit);
    return recap::evidence(plan, visit);
}

Reunion inspect(const History &history, Favor expected, const std::optional<Record> &record = {}) {
    ++calls;
    const auto before = history;
    const auto script = reunion(history, record);
    check(script.status == expected && script == reunion(history, record) &&
              script == reunion(History(plan).resume(history.events()), record),
          "Wrong or unstable memory");
    check(history.balance() == before.balance() && std::ranges::equal(history.events(), before.events()),
          "Reading conversation changed history");
    check(script.help().has_value() == (expected == Favor::Pending), "Action available at wrong time");
    if (expected == Favor::BeforeShow || expected == Favor::TapePending) {
        check(!script.visible() && !script.jo && !script.lia && !script.context && script.consequence.empty(),
              "Premature visit to Sabará");
        return script;
    }
    const auto band = history.visit().value();
    check(script.visible() && script.jo.role.starts_with("JÔ VIANA") &&
              script.help().has_value() == band.owesJo() && script.consequence.empty() == band.benchOpen(),
          "Debt or bench mismatch");
    check(bool(script.lia) == band.liaWantsWrittenDeal(), "Saturday promise changed");
    for (const auto &line : {script.context, script.jo, script.lia}) {
        if (!line)
            continue;
        check(!line.role.empty() && line.speech.starts_with("“") && line.continuation.ends_with("”"),
              "Broken dialogue");
        for (const auto word : {"R$", "bis", "confiança", "convite", "cachê"})
            check(!says(line, word), "Promised a new reward");
    }
    return script;
}

History arrive(const History &table, Route route) {
    inspect(table, Favor::BeforeShow);
    const auto date = table.record({Id::Contract, int(route)});
    inspect(date, Favor::BeforeShow);
    const auto arrival = date.record({Id::Depart});
    inspect(arrival, Favor::BeforeShow);
    return arrival;
}

History confirm(const History &paid, const std::optional<Record> &record = {}) {
    const auto pending = inspect(paid, Favor::Pending, record);
    const auto command = pending.help().value();
    check(command == events::Command{Id::Reunion} && says(pending.jo, "alça") &&
              pending.consequence.find("Adiar") != pending.consequence.npos,
          "Missing terms");
    // Deferral and a second reading never accept the action.
    check(reunion(paid, record) == pending && paid.visit()->owesJo() && !paid.visit()->benchOpen(),
          "Deferring repaid a debt");
    const auto helped = paid.record(command);
    const auto done = inspect(helped, Favor::PaidSabara, record);
    check(says(done.jo, "Sabará") && done.context == pending.context && done.lia == pending.lia &&
              done.afternoon == pending.afternoon,
          "Late help changed an earlier scene");
    const auto first = paid.visit().value(), last = helped.visit().value();
    check(!last.owesJo() && last.benchOpen() && helped.balance() == paid.balance() &&
              last.reputation() == first.reputation() && last.ninaTrustDelta() == first.ninaTrustDelta() &&
              last.exitChoice() == first.exitChoice() && last.date() == first.date() &&
              last.hasPedal() == first.hasPedal() && last.hasConnector() == first.hasConnector() &&
              last.invitedByLia() == first.invitedByLia() && last.liaDebuts() == first.liaDebuts() &&
              last.liaWantsWrittenDeal() == first.liaWantsWrittenDeal(),
          "Invented reward or erased choice");
    check(helped.events().size() == paid.events().size() + 1 && helped.events().back().delta == 0,
          "Unexpected event or payment");
    const auto repeated = helped.record(command);
    check(std::ranges::equal(repeated.events(), helped.events()), "Replayed favour twice");
    return helped;
}

void festivalOrder() {
    const auto arrival = arrive(opening(Slot::Sunday, Reply::PromiseSaturday), Route::Divinopolis);
    const festival::Session choosing(arrival);
    const auto jo = choosing.choose(HelpJo), lia = choosing.choose(ExtraLia);
    inspect(jo.history(), Favor::BeforeShow, jo.record());
    inspect(lia.history(), Favor::BeforeShow, lia.record());

    const auto early = jo.history().record({Id::Settlement});
    const auto setup = inspect(early, Favor::PaidDivinopolis, jo.record());
    check(setup.afternoon == Afternoon::HelpedJo && says(setup.jo, "Divinópolis") && !setup.context &&
              setup == inspect(early, Favor::PaidDivinopolis),
          "Festival setup forgotten");
    check(inspect(early, Favor::PaidDivinopolis, lia.record()).rejectedMemory, "Overlapping soundcheck");
    const auto paid = lia.history().record({Id::Settlement});
    check(inspect(paid, Favor::Pending).afternoon == Afternoon::Pending, "Invented rehearsal");
    check(inspect(paid, Favor::Pending, jo.record()).rejectedMemory, "Fabricated early repayment");
    const auto late = confirm(paid, lia.record());
    const auto result = inspect(late, Favor::PaidSabara, lia.record());
    check(result.afternoon == Afternoon::ExtraLia && says(result.context, "baixo") &&
              late.balance() == early.balance() && early.visit()->ninaTrustDelta() == 5 &&
              late.visit()->ninaTrustDelta() == 5,
          "Late help erased rehearsal or altered trust");
    check(inspect(late, Favor::PaidSabara).afternoon == Afternoon::Pending &&
              inspect(late, Favor::PaidSabara, jo.record()).rejectedMemory,
          "Wrong festival memory");
    for (auto amp : {Amp::Own, Amp::Jo}) {
        const auto trip = arrive(opening(Slot::Sunday, Reply::RehearseWithLia, amp,
                                         amp == Amp::Own ? Exit::Radio : Exit::LoadGear),
                                 Route::Divinopolis);
        const auto soundcheck = festival::Session(trip).choose(ExtraLia);
        const auto free = inspect(trip.record({Id::Settlement}),
                                  amp == Amp::Own ? Favor::OwnGear : Favor::PaidBetim, soundcheck.record());
        check(says(free.context, "baixo") && !free.help(), "Lia created a loan");
    }
}
void otherCities() {
    const auto broken = opening(Slot::Saturday, Reply::PromiseSaturday);
    const auto bh = arrive(broken, Route::BeloHorizonte).record({Id::Settlement});
    const auto last = confirm(bh);
    const auto scene = inspect(last, Favor::PaidSabara);
    check(says(scene.context, "BH") && says(scene.lia, "papel") && last.visit()->ninaTrustDelta() == -10 &&
              last.visit()->date()->receipt()->result() == 25200,
          "Commission, trust or written deal");
    const auto sete = arrive(opening(Slot::Saturday, Reply::RehearseWithLia), Route::SeteLagoas);
    for (auto count : {0, 32, 133, 200}) {
        const auto later = confirm(sete.record({Id::Settlement, count}));
        check(says(reunion(later).context, "Sete") && later.visit()->date()->receipt()->payers == count,
              "Tickets changed");
    }
    const auto lost = opening(Slot::Sunday, Reply::PromiseSaturday, Amp::Jo, Exit::Radio, Result::Lost);
    const auto later = arrive(lost, Route::BeloHorizonte).record({Id::Settlement});
    const auto invited = later.record({Id::Rematch, 3, 4, int(Result::Won)});
    check(confirm(invited).visit()->invitedByLia(), "Rematch invitation lost");
    const auto tape = broken.record({Id::Contract, int(Route::Decline)});
    inspect(tape, Favor::TapePending);
    inspect(tape.record({Id::Reunion}), Favor::TapePending);
}
} // namespace
int main() {
    try {
        inspect(History(plan), Favor::BeforeShow);
        festivalOrder();
        otherCities();
        std::cout << "Sabara reunion OK: " << calls << " frames, " << checks << " checks\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}