#include "../src/game/visit_gear.h"
#include "../src/game/contract_arrangement.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Route;
using events::History;
using events::Id;
using tour::gear::Favor;
using tour::gear::project;
using tour::gear::View;
using tour::setlist::Amplifier;
using enum itinerary::Transport;
using enum v1::Event;
constexpr std::array<itinerary::Record, 3> chapter{
    {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const itinerary::Plan plan(chapter);
int checks = 0, openings = 0, tables = 0, dates = 0, tapes = 0, setups = 0, later = 0;

void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}

void verify(const History &history, View expected) {
    check(project(history.visit().value()) == expected, "Wrong equipment, priority or favor");
    const auto restored = History(plan).resume(history.events());
    check(project(restored.visit().value()) == expected && restored.balance() == history.balance(),
          "Equipment projection changed on replay");
}

void travel(const History &table, Route route, View expected) {
    const auto signedDate = table.record({Id::Contract, int(route)});
    if (route == Route::Decline) {
        ++tapes;
        verify(signedDate, expected); // The selection tape has no confirmed stage.
        return;
    }

    ++dates;
    // An explicitly checked, empty house in the Sete test only. The projection
    // must also work before a gate or an arrangement can be supplied.
    const sete::Gate empty;
    const bool sete = route == Route::SeteLagoas;
    const auto program = tour::arrangement::program(route, sete ? &empty : nullptr);
    expected.contract = program.amplifier;
    const auto laterLabel = expected.label;
    if (expected.label.empty())
        expected.label = route == Route::BeloHorizonte ? "AMPLIFICADOR DA CASA" : "AMPLIFICADOR DA BANDA";
    verify(signedDate, expected);
    const auto arrived = signedDate.record({Id::Depart});
    verify(arrived, expected);

    if (route == Route::Divinopolis) {
        const festival::Session afternoon(arrived);
        verify(afternoon.choose(festival::Choice::ExtraLia).history(), expected);
        if (expected.favor == Favor::Pending) {
            ++setups;
            const auto helped = afternoon.choose(festival::Choice::HelpJo);
            const View paid{Amp::Jo, Amplifier::Band, Favor::Paid, false, false, "FAVOR A JÔ PAGO"};
            verify(helped.history(), paid);
            verify(helped.history().record({Id::Settlement}), paid);
        }
    }
    const auto receipt =
        arrived.record({Id::Settlement, sete ? std::optional(empty.tally().payers) : std::nullopt});
    expected.label = laterLabel;
    verify(receipt, expected);
    if (expected.favor == Favor::Pending && !sete) {
        ++later;
        expected.favor = Favor::Paid;
        expected.label = "FAVOR A JÔ PAGO";
        verify(receipt.record({Id::Reunion}), expected);
    }
}

void workshop(const Visit &band) {
    ++openings;
    const auto source = recap::evidence(plan, band);
    constexpr std::array<std::string_view, 4> parts{"", "PEDAL DE VOLUME", "CABO COM FITA VERMELHA",
                                                    "PEDAL DE VOLUME   /   CABO REFORMADO"};
    for (unsigned purchase = 0; purchase < parts.size(); ++purchase) {
        const bool pedal = (purchase & 1) != 0, cable = (purchase & 2) != 0;
        if ((purchase && !band.benchOpen()) || (pedal && !band.hasBlueprint()))
            continue;
        ++tables;
        auto table = source;
        if (pedal)
            table = table.record({Id::Pedal});
        if (cable)
            table = table.record({Id::Connector});
        View expected{band.amp(), Amplifier::Unknown, Favor::None, pedal, cable, parts[purchase]};
        if (band.exitChoice() == Exit::LoadGear) {
            expected.favor = Favor::Paid;
            if (!purchase)
                expected.label = "FAVOR A JÔ PAGO";
        } else if (band.amp() == Amp::Jo) {
            expected.favor = Favor::Pending;
            expected.label = "FAVOR A JÔ PENDENTE";
        }
        auto bench = expected;
        if (bench.label.empty())
            bench.label = "AMPLIFICADOR DA BANDA";
        verify(table, bench);
        for (const auto route : {Route::Divinopolis, Route::SeteLagoas, Route::BeloHorizonte, Route::Decline})
            if (table.visit()->canChoose(route))
                travel(table, route, expected);
    }
}

void opening(itinerary::Transport ride, Amp amp) {
    const Visit arrival(plan.choose(ride));
    check(project(arrival) == View{}, "Offer was mistaken for accepted equipment");
    const auto checked = arrival.soundcheck(amp);
    const bool jo = amp == Amp::Jo;
    const View setup{amp,
                     Amplifier::Unknown,
                     jo ? Favor::Pending : Favor::None,
                     false,
                     false,
                     jo ? "AMPLIFICADOR DE JÔ" : "AMPLIFICADOR DA BANDA"};
    check(project(checked) == setup, "Wrong soundcheck");
    for (auto reply : {Reply::PromiseSaturday, Reply::RehearseWithLia})
        for (auto result : {Result::Lost, Result::Won})
            for (auto slot : {Slot::Saturday, Slot::Sunday}) {
                if (result == Result::Lost && slot == Slot::Saturday)
                    continue;
                const auto show = checked.reply(reply).duel(result, slot).finishOpening();
                check(project(show) == setup, "Opening receipt lost the Betim amp");
                workshop(show.leave(Exit::Radio));
                workshop(show.leave(jo ? Exit::LoadGear : Exit::SkipRadio));
            }
}
} // namespace

int main() try {
    opening(Van, Amp::Own);
    opening(LeaveWithBeto, Amp::Own);
    opening(LeaveWithBeto, Amp::Jo);
    check(openings == 36 && setups && later && tapes, "Incomplete route matrix");
    std::cout << "Visit gear OK: " << openings << " openings, " << tables << " workshops, " << dates
              << " dates, " << tapes << " tapes, " << setups << " setups, " << later << " reunions, "
              << checks << " checks\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
