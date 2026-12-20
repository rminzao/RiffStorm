#include "../src/ui/contract_result.h"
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
using betimui::contractResult;
using Show = tour::contract::Visit;
const std::array<std::string, 2> catalog{"Asfalto", "Betim"};

void hidden(const Controller &show) {
    check(contractResult(show, false).empty() && contractResult(show, true).empty(),
          "Result outside active attempt");
}

void inspect(const Controller &show, bool failed, std::string_view expected) {
    const auto before = show.played(), events = show.history().events().size();
    const auto cash = show.history().balance();
    const auto line = contractResult(show, failed);
    check(!line.empty() && line == expected && line.find_first_of(".!?\r\n") == line.size() - 1,
          "Result or line count");
    for (const auto term : {"R$", "recebeu", "pagantes", "pago"})
        check(line.find(term) == std::string::npos, "Premature payment or attendance");
    const auto text = measure(line, 22, false);
    const auto stats = measure("Acerto   100%        Perfeitas   150        Maior combo   150", 26, false);
    const auto left = 800 - text.w / 2, top = 618 - text.h / 2, statsBottom = 576 - stats.h / 2 + stats.h;
    check(text.w <= 820 && left >= 390 && left + text.w <= 1210 && top > statsBottom && top + text.h < 660,
          "Results row collided with stats or buttons");
    longest = std::max(longest, text.w);
    check(show.played() == before && show.phase() == Phase::Playing &&
              show.history().events().size() == events && cash == show.history().balance() && !show.proof() &&
              !show.history().visit()->date()->receipt() && line == contractResult(show, failed),
          "Drawing reported the attempt");
}

void attempt(Show &host, std::string_view retry, std::string_view completed) {
    const auto &show = host.set();
    hidden(show);
    const auto position = show.played();
    const auto failed = host.start(catalog);
    inspect(show, true, retry);
    host.report({failed, failed->id, Outcome::Failed}, catalog);
    check(show.played() == position && !host.hasSettlement(), "Failed song advanced the set");
    hidden(show);

    const auto interrupted = host.start(catalog);
    inspect(show, true, retry);
    host.audioFailed(interrupted);
    hidden(show);
    check(!host.hasSettlement() && show.played() == position, "Interrupted playback advanced");
    const auto paused = host.start(catalog);
    const auto replay = host.restart(catalog);
    check(replay != paused && replay->index == position && host.current() == replay, "Restart changed track");
    inspect(show, false, completed);
    host.report({replay, replay->id, Outcome::Completed}, catalog);
    check(show.played() == position + 1 &&
              host.hasSettlement() == (show.played() == show.set().tracks.size()),
          "Set progress");
    if (host.hasSettlement())
        check(host.settlement().page() == tour::settlement::Page::Review &&
                  !host.settlement().visit().date()->receipt(),
              "Result paid on its own");
    hidden(show);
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

        constexpr auto last = "Repertório concluído — confira o acerto do show.";
        constexpr auto singleRetry = "Tente outra vez na faixa 1 de 1.";
        Show bh(manager);
        attempt(bh, "Tente outra vez na faixa 1 de 2.", "Intervalo em BH antes da segunda faixa.");
        attempt(bh, "Tente outra vez na faixa 2 de 2.", last);
        for (auto choice : {festival::Choice::HelpJo, festival::Choice::ExtraLia}) {
            const auto session = festival::Session(festivalTrip).choose(choice);
            Show festivalShow(session.history(), session.record());
            attempt(festivalShow, singleRetry, last);
        }
        Show longSet(sete, std::nullopt, career::sete::Gate{});
        attempt(longSet, singleRetry, last);

        Controller more(sete,
                        {Route::SeteLagoas, Amplifier::Band, {{"Betim"}, {"Asfalto", Cut::LongFullSolo}}});
        const auto started = more.start(catalog);
        inspect(more, false, "A próxima é a faixa 2 de 2.");
        more.report({started, started->id, Outcome::Abandoned}, catalog);
        hidden(more);
        Show cancelled(manager);
        const auto open = cancelled.start(catalog);
        check(open && cancelled.exit() && !cancelled.current() && !cancelled.hasSettlement(), "Exit");
        hidden(cancelled.set());
        std::cout << "Contract results OK: " << cache.size() << " metrics, max width " << longest << ", "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}