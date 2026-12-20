#include "../src/stage/betim_departure.h"
#include <array>
#include <iostream>
#include <stdexcept>

namespace {
using namespace career::betim;
using enum career::v1::Event;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;
using namespace riffstorm::stage::betim::departure;
constexpr std::array routes{Route::Divinopolis, Route::SeteLagoas, Route::BeloHorizonte, Route::Decline};
int checks = 0, paths = 0;
void check(bool ok, const char *why) {
    ++checks;
    if (!ok)
        throw std::runtime_error(why);
}
void silent(const Visit &v) {
    for (auto moment : {Moment::Pack, Moment::Confirm, Moment::Arrival, Moment::Garage, Moment::Gear,
                        Moment::Favor, Moment::Saturday})
        check(!line(v, moment), "Dialogue outside the trip");
}
void says(const Visit &v, Moment moment, std::string_view speaker, std::string_view phrase) {
    const auto text = line(v, moment);
    check(text && text.role.starts_with(speaker), "Wrong speaker");
    check(text.speech.starts_with("“") && text.continuation.ends_with("”"), "Missing speech");
    check(text.speech.find(phrase) != text.speech.npos ||
              text.continuation.find(phrase) != text.continuation.npos,
          "Wrong branch");
    for (auto value : {text.speech, text.continuation})
        check(value.find_first_of("\n\r\t%0123456789$") == value.npos, "Terms in dialogue");
    check(text == line(v, moment), "Inconsistent replay");
}
void continuity(const Visit &v) {
    if (v.hasPedal() || v.hasConnector())
        says(v, Moment::Gear, "NINA",
             v.hasPedal() ? v.hasConnector() ? "vai no pedal" : "volume" : "conector");
    else
        check(!line(v, Moment::Gear), "Unpurchased gear");
    if (v.owesJo())
        says(v, Moment::Favor, "NINA", v.date()->route() == Route::Divinopolis ? "passagem extra" : "Sabará");
    else if (v.exitChoice() == Exit::LoadGear)
        says(v, Moment::Favor, "NINA", "Betim");
    else
        check(!line(v, Moment::Favor), "Phantom favor");
    if (v.answer() == Reply::PromiseSaturday)
        says(v, Moment::Saturday, "NINA",
             v.initialResult() == Result::Lost ? "resolvida"
             : v.slot() == Slot::Saturday      ? "por escrito"
                                               : "palavra");
    else
        check(!line(v, Moment::Saturday), "Phantom promise");
}
void trip(const Visit &v, Route route) {
    ++paths;
    const auto signedVisit = v.choose(route);
    continuity(signedVisit);
    check(!line(signedVisit, Moment::Arrival) && signedVisit.balance() == v.balance(), "Premature departure");
    if (route == Route::Decline) {
        says(signedVisit, Moment::Garage, "NINA", "Sabará");
        check(!line(signedVisit, Moment::Pack) && !line(signedVisit, Moment::Confirm),
              "Travel after refusal");
        if (signedVisit.owesJo())
            continuity(signedVisit.helpAtReunion());
        if (signedVisit.initialResult() == Result::Lost) {
            silent(signedVisit.rematch({3, 4}, Result::Won));
            silent(signedVisit.rematch({3, 4}, Result::Lost));
        }
        return;
    }
    check(!line(signedVisit, Moment::Garage), "Garage on signed route");
    const auto at = signedVisit.depart();
    check(!line(at, Moment::Pack) && !line(at, Moment::Confirm) && !line(at, Moment::Garage), "Travel twice");
    continuity(at);
    if (route == Route::Divinopolis) {
        says(signedVisit, Moment::Pack, "NINA", "bumbo");
        says(signedVisit, Moment::Confirm, "NINA", "ida e volta");
        says(at, Moment::Arrival, "JÔ", at.owesJo() ? "montagem" : "refrão");
        if (at.owesJo()) {
            const auto helped = at.helpAtReunion();
            says(helped, Moment::Arrival, "JÔ", "favor pago");
            continuity(helped);
        }
    } else if (route == Route::SeteLagoas) {
        says(signedVisit, Moment::Pack, "NINA", "caderno");
        says(signedVisit, Moment::Confirm, "NINA", "fraca");
        says(at, Moment::Arrival, "NINA", "canhotos");
    } else {
        says(signedVisit, Moment::Pack, "DÁRIO", "casa");
        says(signedVisit, Moment::Confirm, "NINA", "via");
        says(at, Moment::Arrival, "DÁRIO", "sem o solo");
    }
    check(at.balance() == v.balance() - career::booking::quote(route).travel && !at.date()->receipt(),
          "Early settlement");
    silent(route == Route::SeteLagoas ? at.settle(0) : at.settle());
}
void routesFrom(const Visit &v) {
    silent(v);
    for (auto route : routes)
        if (v.canChoose(route)) {
            trip(v, route);
            if (v.benchOpen()) {
                trip(v.buy(Item::Connector), route);
                if (v.hasBlueprint()) {
                    const auto pedal = v.buy(Item::VolumePedal);
                    trip(pedal, route);
                    trip(pedal.buy(Item::Connector), route);
                }
            }
        }
}
} // namespace

int main() {
    try {
        constexpr std::array<Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        const Visit arrival(Plan(first).choose(Transport::LeaveWithBeto));
        silent(arrival);
        for (auto amp : {Amp::Jo, Amp::Own})
            for (auto reply : {Reply::PromiseSaturday, Reply::RehearseWithLia})
                for (auto result : {Result::Won, Result::Lost})
                    for (auto slot : {Slot::Sunday, Slot::Saturday}) {
                        if (result == Result::Lost && slot == Slot::Saturday)
                            continue;
                        const auto opening =
                            arrival.soundcheck(amp).reply(reply).duel(result, slot).finishOpening();
                        silent(opening);
                        routesFrom(opening.leave(Exit::Radio));
                        routesFrom(opening.leave(amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio));
                    }
        std::cout << "Betim departure scene OK: " << paths << " routes, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}