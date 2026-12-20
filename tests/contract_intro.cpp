#include "../src/stage/contract_intro.h"
#include "../src/game/contract_visit.h"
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
using enum career::v1::Event;
using career::betim::events::History;
using career::betim::events::Id;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;

using namespace tour::setlist;
using riffstorm::stage::contractIntro;
using Show = tour::contract::Visit;
const std::array<std::string, 2> catalog{"Asfalto", "Betim"};

void inspect(Show &host, std::string_view keyword) {
    const auto &show = host.set();
    const auto position = show.played();
    const auto &id = show.set().tracks.at(position).id;
    const auto title = id == "Betim" ? "Deixa o três vazio" : "Asfalto";
    const auto balance = show.history().balance();
    const auto events = show.history().events().size();
    const auto line = contractIntro(show, id, title, catalog);
    check(line.find(keyword) != line.npos && !line.empty() && line.back() == '!', "Wrong line");
    check(line.size() <= 65 && line.find_first_of(".!?\n") == line.size() - 1, "Long or multiple lines");
    for (const auto term : {"Jô", "Lia", "sábado", "ampli", "público", "cachê", "R$"})
        check(line.find(term) == line.npos, "Unconfirmed story detail");
    const auto size = measure(std::string(line), 24, false);
    check(size.w <= 754 && size.h < 39, "Caption exceeds a career row");
    longest = std::max(longest, size.w);
    check(contractIntro(show, "", title, catalog).empty() &&
              contractIntro(show, id == "Betim" ? "Asfalto" : "Betim", title, catalog).empty(),
          "Stale ID");
    for (const auto &bad : {std::string{}, std::string("   "), std::string("A\nB"), std::string("A\0B", 3)})
        check(contractIntro(show, id, bad, catalog).empty(), "Missing title");
    const std::array<std::string, 3> duplicate{"Asfalto", "Betim", id};
    check(contractIntro(show, id, title, {}).empty() && contractIntro(show, id, title, duplicate).empty(),
          "Missing or duplicate source");
    if (show.set().route == Route::BeloHorizonte)
        check(contractIntro(show, id, title, Catalog(catalog).subspan(position, 1)).empty(),
              "Partial set allowed");
    check(show.played() == position && show.phase() == Phase::Ready && show.history().balance() == balance &&
              show.history().events().size() == events && !host.current(),
          "Intro changed the show");
    auto attempt = host.start(catalog);
    check(contractIntro(show, id, title, catalog).empty(), "Caption during song");
    host.audioFailed(attempt);
    check(contractIntro(show, id, title, {}).empty() && contractIntro(show, id, title, catalog) == line,
          "Missing audio or retry");
    attempt = host.start(catalog);
    host.report({attempt, id, Outcome::Failed}, catalog);
    check(contractIntro(show, id, title, catalog) == line, "Failed song skipped the intro");
    attempt = host.start(catalog);
    host.report({attempt, id, Outcome::Completed}, catalog);
    check(contractIntro(show, id, title, catalog).empty(), "Previous subtitle lingered");
    if (host.hasSettlement())
        check(!host.settlement().visit().date()->receipt() && host.settlement().balance() == balance,
              "Announcement credited the band");
}

void otherCuts(const History &here, const festival::Session &session) {
    // A different running order must not call the long solo over its opener
    // or repeat the festival call on a later song.
    const std::array<std::string, 3> ids{"a", "b", "c"};
    Controller sete(
        here,
        {Route::SeteLagoas, Amplifier::Band, {{"a"}, {"b", Cut::LongFullSolo}, {"c", Cut::LongFullSolo}}});
    Controller div(session.history(), {Route::Divinopolis, Amplifier::Band, {{"a", Cut::Other, true}, {"b"}}},
                   session.record());
    for (auto *show : {&sete, &div}) {
        while (show->phase() == Phase::Ready) {
            const auto &id = ids.at(show->played());
            const auto line = contractIntro(*show, id, id, ids);
            check(line.empty() == (show == &sete ? id != "b" : id != "a"), "Intro announced the wrong cut");
            const auto attempt = show->start(ids);
            show->report({attempt, id, Outcome::Completed}, ids);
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
        const Plan a(first), b(second);
        auto opening = [](const Plan &plan, Slot slot) {
            const auto visit = Visit(plan.choose(Transport::LeaveWithBeto))
                                   .soundcheck(Amp::Jo)
                                   .reply(Reply::RehearseWithLia)
                                   .duel(Result::Won, slot)
                                   .finishOpening()
                                   .leave(Exit::Radio);
            return recap::evidence(plan, visit);
        };
        const auto festivalTrip =
            opening(a, Slot::Sunday).record({Id::Contract, int(Route::Divinopolis)}).record({Id::Depart});
        const auto manager =
            opening(b, Slot::Saturday).record({Id::Contract, int(Route::BeloHorizonte)}).record({Id::Depart});
        const auto signedDate = opening(b, Slot::Saturday).record({Id::Contract, int(Route::SeteLagoas)});
        const auto sete = signedDate.record({Id::Depart});

        Show bh(manager);
        inspect(bh, "Contagem");
        inspect(bh, "saideira");
        for (auto choice : {festival::Choice::HelpJo, festival::Choice::ExtraLia}) {
            const auto session = festival::Session(festivalTrip).choose(choice);
            Show festivalShow(session.history(), session.record());
            inspect(festivalShow, "refrão da garagem");
            otherCuts(sete, session);
        }
        Show longSet(sete, std::nullopt, career::sete::Gate{});
        inspect(longSet, "solo vai até o fim");
        Show exit(manager);
        check(exit.exit() && contractIntro(exit.set(), "Asfalto", "Asfalto", catalog).empty(),
              "Exited intro");
        check(cache.size() == 4, "Reused the same call");
        std::cout << "Contract intro OK: " << cache.size() << " captions, max width " << longest << ", "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}