#include "../src/stage/garage_tape.h"
#include "../src/game/contract_arrangement.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifdef small
#undef small
#endif
#pragma comment(lib, "gdi32.lib")
#endif

namespace {
int checks = 0, longest = 0;
void check(bool condition, const char *what) {
    ++checks;
    if (!condition)
        throw std::runtime_error(what);
}
struct Extent {
    int w, h;
};
std::map<std::tuple<std::string, int, bool>, Extent> cache;
Extent measure(const std::string &s, int size, bool heavy) {
    const auto key = std::tuple{s, size, heavy};
    if (auto found = cache.find(key); found != cache.end())
        return found->second;
    Extent result{0, size};
#ifdef _WIN32
    const auto n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, nullptr, 0);
    check(n > 1, "Invalid label");
    std::wstring wide(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.c_str(), -1, wide.data(), n);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-size * 2, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE e{};
    const bool ok = font && old && GetTextExtentPoint32W(dc, wide.c_str(), n - 1, &e);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    check(ok, "GDI text measurement");
    result = {int((e.cx + size + 1) / 2), int((e.cy + 5) / 2)};
#endif
    cache.emplace(key, result);
    return result;
}

using namespace career::betim;
using namespace riffstorm::stage::betim::tape;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Transport;
using events::Id;
using enum career::v1::Event;
int tapes = 0, hidden = 0;

bool says(Line line, std::string_view word) {
    return line.speech.find(word) != line.speech.npos ||
           line.continuation.find(word) != line.continuation.npos;
}
void absent(const History &history) {
    ++hidden;
    const auto scene = prepare(history);
    check(!scene.visible() && scene == Scene{} && !scene.take(Cut::ShortNoLongSolo) &&
              !scene.take(Cut::LongFullSolo),
          "A non-declined date led to the tape");
}
void fit(std::string_view text) {
    const auto size = measure(std::string(text), 24, false);
    check(size.w <= 754 && size.h < 39, "Dialogue does not fit a caption row");
    longest = std::max(longest, size.w);
}

void inspect(const Plan &plan, const History &table, bool declinedDario) {
    const auto before = table.visit().value();
    absent(table);
    const auto home = table.record({Id::Contract, int(Route::Decline)});
    const auto scene = prepare(home);
    ++tapes;
    check(scene.visible() && scene.title == "Asfalto" && scene.prompt.role.ends_with("CONTAGEM") &&
              says(scene.prompt, "Asfalto") && says(scene.repeat, "repetir"),
          "Missing track, origin or retry");
    check(scene.terms.find("sem cachê") != scene.terms.npos &&
              scene.terms.find("Não conta como show") != scene.terms.npos &&
              scene.terms.find("revanche") != scene.terms.npos && says(scene.selection, "Se a fita passar") &&
              says(scene.selection, "sem bis"),
          "Invented gig, payment or approval");
    fit(scene.terms);
    const auto shortTake = scene.take(Cut::ShortNoLongSolo), fullTake = scene.take(Cut::LongFullSolo);
    check(says(shortTake, "BH") && says(shortTake, "solo fica de fora") && says(fullTake, "solo inteiro") &&
              !scene.take(Cut::Other) && !scene.take(Cut(777)),
          "Cut mismatch");
    check(bool(scene.manager) == declinedDario && (!declinedDario || says(scene.manager, "Primeiro")),
          "Dario refusal order");
    switch (before.referral()) {
    case career::booking::Referral::Jo:
        check(says(scene.refusal, "Jô") && says(scene.refusal, "Divinópolis"), "Missing Jo referral");
        break;
    case career::booking::Referral::Beto:
        check(says(scene.refusal, "Beto") && says(scene.refusal, "Sete Lagoas"), "Missing Beto referral");
        break;
    case career::booking::Referral::None:
        check(says(scene.refusal,
                   before.initialResult() == Result::Lost ? "ganhou o sábado" : "indicação caiu"),
              "Confused defeat and broken promise");
        break;
    }
    if (before.liaWantsWrittenDeal())
        check(says(scene.promise, "por escrito"), "Lia forgot Saturday");
    else if (before.ninaTrustDelta() > 0)
        check(says(scene.promise, "cumpriu"), "Promise forgotten");
    else if (before.answer() == Reply::PromiseSaturday)
        check(says(scene.promise, "acabou") && before.initialResult() == Result::Lost,
              "Unresolved promise after loss");
    else
        check(!scene.promise, "Invented promise");
    if (before.owesJo())
        check(says(scene.loan, "falta ajudar") && says(scene.loan, "rádio"), "Lost debt");
    else if (before.exitChoice() == Exit::LoadGear)
        check(says(scene.loan, "acertou"), "Paid debt repeated");
    else
        check(!scene.loan, "Invented loan");
    for (auto line : {scene.prompt, scene.refusal, scene.manager, scene.promise, scene.loan, scene.selection,
                      scene.repeat, shortTake, fullTake}) {
        if (!line)
            continue;
        check(line.role.starts_with("NINA") && line.speech.starts_with("“") &&
                  line.continuation.ends_with("”") && !says(line, "R$") && !says(line, "aprovada") &&
                  !says(line, "enviada"),
              "Invalid dialogue");
        for (auto label : {line.role, line.speech, line.continuation})
            fit(label);
    }
    check(prepare(home) == scene && prepare(History(plan).resume(home.events())) == scene &&
              scene.take(Cut::ShortNoLongSolo) == shortTake && scene.take(Cut::LongFullSolo) == fullTake,
          "Rereading changed the tape");
    const auto band = home.visit().value();
    check(home.balance() == table.balance() && home.events().size() == table.events().size() + 1 &&
              home.events().back().delta == 0 && !band.date()->departed() && !band.date()->receipt() &&
              band.ninaTrustDelta() == before.ninaTrustDelta() && band.exitChoice() == before.exitChoice() &&
              band.reputation() == before.reputation() && band.owesJo() == before.owesJo() &&
              band.liaWantsWrittenDeal() == before.liaWantsWrittenDeal() && !band.invitedByLia(),
          "Rehearsal changed the career");

    for (auto route : {Route::BeloHorizonte, Route::Divinopolis, Route::SeteLagoas}) {
        if (!before.canChoose(route))
            continue;
        const auto booking = table.record({Id::Contract, int(route)});
        absent(booking);
        const auto arrival = booking.record({Id::Depart});
        absent(arrival);
        absent(route == Route::SeteLagoas ? arrival.record({Id::Settlement, 0})
                                          : arrival.record({Id::Settlement}));
    }
}

void paths(const Plan &plan) {
    absent(History(plan));
    for (auto amp : {Amp::Own, Amp::Jo})
        for (auto exit : {Exit::Radio, amp == Amp::Own ? Exit::SkipRadio : Exit::LoadGear})
            for (auto answer : {Reply::PromiseSaturday, Reply::RehearseWithLia})
                for (auto result : {Result::Won, Result::Lost})
                    for (auto slot : {Slot::Saturday, Slot::Sunday}) {
                        if (result == Result::Lost && slot == Slot::Saturday)
                            continue;
                        const auto visit = Visit(plan.choose(Transport::LeaveWithBeto))
                                               .soundcheck(amp)
                                               .reply(answer)
                                               .duel(result, slot)
                                               .finishOpening()
                                               .leave(exit);
                        const auto table = recap::evidence(plan, visit);
                        inspect(plan, table, false);
                        inspect(plan, table.record({Id::DeclineDario}), true);
                    }
}
} // namespace

int main() {
    try {
        constexpr std::array<career::itinerary::Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        constexpr std::array<career::itinerary::Record, 3> second{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        const auto shortTake = tour::arrangement::bounds(Route::BeloHorizonte, 0);
        const auto fullTake = tour::arrangement::bounds(Route::SeteLagoas, 0);
        check(shortTake.id == "Asfalto" && shortTake.id == fullTake.id && !shortTake.beginFrame &&
                  !fullTake.beginFrame && shortTake.endFrame < fullTake.endFrame &&
                  fullTake.endFrame == fullTake.sourceFrames,
              "Arrangement fixture changed");
        paths(Plan(first));
        paths(Plan(second));
        std::cout << "Garage tape OK: " << tapes << " paths, " << hidden << " hidden, " << cache.size()
                  << " metrics, max width " << longest << ", " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}