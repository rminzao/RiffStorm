#include "../src/stage/betim_contract.h"
#include <array>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#pragma comment(lib, "gdi32.lib")
#endif

namespace {
using namespace career::betim;
using career::booking::Referral;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;
using enum career::v1::Event;
namespace dialog = riffstorm::stage::betim::contract;
using dialog::Line;
using dialog::line;
using dialog::Moment;
using dialog::offer;

int checks = 0, paths = 0;
std::set<std::string_view> labels;
constexpr std::array routes{Route::BeloHorizonte, Route::Divinopolis, Route::SeteLagoas, Route::Decline};

void check(bool ok, const char *reason) {
    ++checks;
    if (!ok)
        throw std::runtime_error(reason);
}

// Same Segoe UI face, weight, two-times pixel height and padding as
// ui.h::makeLabel. No renderer, SDL, profile or audio device.
void measure(std::string_view text) {
    if (text.empty() || !labels.insert(text).second)
        return;
    check(text.find_first_of("\n\r\t%0123456789") == text.npos && text.find("R$") == text.npos,
          "Terms are owned by the board, not the dialogue");
#ifdef _WIN32
    constexpr int size = 24;
    const int count =
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), nullptr, 0);
    check(count > 0, "Invalid UTF-8");
    std::wstring word(count, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), word.data(), count);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-2 * size, 0, 0, 0, 700, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                            L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE extent{};
    const bool measured = font && old && GetTextExtentPoint32W(dc, word.data(), count, &extent);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    check(measured, "GDI text measurement");
    // Caption rows of betimui::draw at y285, y336 and y375, x99..853.
    if (extent.cx + size > 754 * 2 || extent.cy + 4 > 39 * 2)
        throw std::runtime_error("Caption outside career layout: " + std::string(text));
#endif
}

bool says(Line text, std::string_view phrase) {
    return text.speech.find(phrase) != text.speech.npos ||
           text.continuation.find(phrase) != text.continuation.npos;
}

Line inspect(Line text, std::string_view speaker, std::string_view phrase) {
    check(text && text.role.starts_with(speaker) && says(text, phrase), "Wrong speaker or branch");
    check(text.speech.starts_with("“") &&
              (text.continuation.empty() ? text.speech : text.continuation).ends_with("”"),
          "Unclosed speech");
    for (auto value : {text.role, text.speech, text.continuation})
        measure(value);
    return text;
}

void unavailable(const Visit &v) {
    for (auto route : routes)
        check(!offer(v, route), "Unexpected contract");
    for (auto moment :
         {Moment::Table, Moment::Garage, Moment::Saturday, Moment::Lia, Moment::Bench, Moment::Pedal,
          Moment::Connector, Moment::Dario, Moment::DeclineDario, Moment::DeclinedDario})
        check(!line(v, moment), "Workshop dialogue outside the visit");
}

void reunion(const Visit &v) {
    auto later = v;
    if (later.owesJo()) {
        inspect(line(later, Moment::Reunion), "JÔ", "alças");
        later = later.helpAtReunion();
        check(!later.owesJo() && later.reputation() == v.reputation() &&
                  later.ninaTrustDelta() == v.ninaTrustDelta() && later.balance() == v.balance() &&
                  later.liaWantsWrittenDeal() == v.liaWantsWrittenDeal(),
              "Favor erased another decision");
    }
    if (later.liaWantsWrittenDeal())
        inspect(line(later, Moment::Reunion), "LIA", "papel");
    else if (later.date()->route() == Route::Decline)
        inspect(line(later, Moment::Reunion), "NINA", "Sem bis");
    else
        inspect(line(later, Moment::Reunion), "LIA", "baixo");
}

void date(const Visit &v, Route route) {
    const auto signedVisit = v.choose(route);
    unavailable(signedVisit);
    check(signedVisit.balance() == v.balance() && !line(signedVisit, Moment::Setup) &&
              !line(signedVisit, Moment::Settled),
          "Signature advanced the show");
    const auto signedLine = line(signedVisit, Moment::Signed);
    if (route == Route::Decline) {
        inspect(signedLine, "NINA", "aluguel");
        reunion(signedVisit);
        return;
    }
    check(!line(signedVisit, Moment::Reunion), "Early reunion");
    const auto arrived = signedVisit.depart();
    check(!line(arrived, Moment::Signed) && !line(arrived, Moment::Settled), "Show receipt on departure");
    const auto setup = line(arrived, Moment::Setup);
    if (route == Route::Divinopolis) {
        inspect(signedLine, "NINA", "ampli da banda");
        if (arrived.owesJo()) {
            inspect(setup, "JÔ", "passagem extra");
            const auto helped = arrived.helpAtReunion();
            inspect(line(helped, Moment::Setup), "JÔ", "liberada");
            check(helped.benchOpen() && helped.balance() == arrived.balance(), "Stage setup changed cash");
        } else
            inspect(setup, "LIA", "passagem");
        const auto paid = arrived.settle();
        inspect(line(paid, Moment::Settled), "NINA", "festival acertou");
        reunion(paid);
    } else if (route == Route::SeteLagoas) {
        inspect(signedLine, "NINA", "canhotos");
        inspect(setup, "NINA", "solo");
        for (int audience : {0, 32, 150}) {
            const auto paid = arrived.settle(audience);
            const auto net = paid.date()->receipt()->result();
            inspect(line(paid, Moment::Settled), "NINA",
                    net < 0    ? "garantia"
                    : net == 0 ? "bumbo"
                               : "sobrou");
            reunion(paid);
        }
    } else {
        inspect(signedLine, "NINA", "via");
        inspect(setup, "DÁRIO", "Duas curtas");
        const auto paid = arrived.settle();
        inspect(line(paid, Moment::Settled), "NINA", "Dário");
        reunion(paid);
    }
}

void workshop(const Visit &v) {
    inspect(line(v, Moment::Bench), "JÔ",
            v.owesJo()                         ? "alças"
            : v.exitChoice() == Exit::LoadGear ? "força"
                                               : "banco");
    inspect(line(v, Moment::Pedal), "JÔ",
            !v.hasBlueprint() ? "primeiro"
            : v.owesJo()      ? "desenho é teu"
                              : "fininho");
    if (v.owesJo()) {
        inspect(line(v, Moment::Connector), "JÔ", "plugue espera");
        return;
    }
    inspect(line(v, Moment::Connector), "NINA", "conector");
    auto assembled = v.buy(Item::Connector);
    inspect(line(assembled, Moment::Connector), "NINA", "fita vermelha");
    if (v.hasBlueprint()) {
        assembled = assembled.buy(Item::VolumePedal);
        inspect(line(assembled, Moment::Pedal), "JÔ", "nota crescer");
    }
    check(line(assembled, Moment::Saturday) == line(v, Moment::Saturday) &&
              line(assembled, Moment::Garage) == line(v, Moment::Garage),
          "Equipment rewrote earlier choices");
}

void table(const Visit &v, bool promoted) {
    ++paths;
    const auto before = v.balance();
    inspect(line(v, Moment::Table), "NINA", "caixa");
    inspect(line(v, Moment::Garage), "NINA", promoted ? "cartaz" : "pausa");
    const auto note = line(v, Moment::Saturday);
    if (v.referral() == Referral::Jo)
        inspect(note, "JÔ", v.answer() == Reply::PromiseSaturday ? "cumpriu" : "palheta");
    else if (v.referral() == Referral::Beto)
        inspect(note, "BETO", "Sete Lagoas");
    else if (v.liaWantsWrittenDeal())
        inspect(note, "NINA", "sozinho");
    else
        inspect(note, "JÔ", "A Lia tocou");
    inspect(line(v, Moment::Lia), "LIA",
            v.liaWantsWrittenDeal() ? "por escrito"
            : v.liaDebuts()         ? "estreia"
                                    : "plantão");
    workshop(v);
    inspect(line(v, Moment::Carbon), "NINA", "carbono");
    inspect(line(v, Moment::Dario), "DÁRIO", "tesoureira");
    inspect(line(v, Moment::Nina), "NINA", "empregos");
    inspect(line(v, Moment::DeclineDario), "VOCÊ", "Dário");
    check(!line(v, Moment::DeclinedDario) && !line(v, Moment::Signed), "Unconfirmed decision");
    const auto refused = v.declineDario();
    inspect(line(refused, Moment::DeclinedDario), "NINA",
            v.referral() == Referral::Jo     ? "Jô"
            : v.referral() == Referral::Beto ? "Beto"
                                             : "talão");
    check(!line(refused, Moment::Dario) && !line(refused, Moment::DeclineDario) &&
              !offer(refused, Route::BeloHorizonte),
          "Manager returned");
    for (auto route : routes) {
        const auto pitch = offer(v, route);
        check(bool(pitch) == v.canChoose(route) && bool(offer(refused, route)) == refused.canChoose(route),
              "Proposal mismatch");
        if (!pitch)
            continue;
        if (route == Route::BeloHorizonte)
            inspect(pitch, "DÁRIO", "dessa noite");
        else {
            check(offer(refused, route) == pitch, "Manager refusal removed another route");
            if (route == Route::Divinopolis)
                inspect(pitch, "JÔ", "garante");
            else if (route == Route::SeteLagoas)
                inspect(pitch, "NINA", "ingresso");
            else
                inspect(pitch, "VOCÊ", "fita");
        }
        date(v, route);
    }
    check(v.balance() == before && !v.date() && !v.hasConnector() && !v.hasPedal(),
          "Dialogue wrote to the visit");
}

void pathsFrom(const Plan &plan) {
    const bool promoted = plan.chapter().choice == career::Choice::Promote;
    for (auto route : {Transport::Van, Transport::LeaveWithBeto}) {
        const auto journey = plan.choose(route);
        const Visit arrival(journey);
        unavailable(arrival);
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (amp == Amp::Jo && !journey.transport()->loanOffered())
                continue;
            for (auto reply : {Reply::PromiseSaturday, Reply::RehearseWithLia})
                for (auto result : {Result::Won, Result::Lost})
                    for (auto slot : {Slot::Saturday, Slot::Sunday}) {
                        if (result == Result::Lost && slot == Slot::Saturday)
                            continue;
                        auto v = arrival.soundcheck(amp).reply(reply).duel(result, slot);
                        unavailable(v);
                        v = v.finishOpening();
                        unavailable(v);
                        table(v.leave(amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio), promoted);
                        table(v.leave(Exit::Radio), promoted);
                    }
        }
    }
}
} // namespace

int main() {
    try {
        constexpr std::array<Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        constexpr std::array<Record, 3> second{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        pathsFrom(Plan(first));
        pathsFrom(Plan(second));
        std::cout << "Betim contract OK: " << paths << " visits, " << labels.size() << " labels, " << checks
                  << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
