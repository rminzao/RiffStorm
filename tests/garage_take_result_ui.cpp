#include "../src/ui/garage_take_result.h"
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
using namespace tour::garage;
using enum career::v1::Event;
using betimui::garageTakeResult;
using events::Id;
const std::array<std::string, 1> catalog{"Asfalto"};
int chips = 0, results = 0;

void inspect(const Controller &room, Phase expected) {
    const auto before = room.history();
    const auto cut = room.selected();
    const auto attempt = room.current();
    check(room.phase() == expected, "Wrong controller phase");
    for (bool pad : {false, true}) {
        const auto text = garageTakeResult(room, pad);
        if (expected != Phase::Finished && expected != Phase::Failed) {
            check(!text.visible() && text.primary.empty() && text.secondary.empty(), "Stale result");
            continue;
        }
        ++results;
        check(text.visible() &&
                  text.line.starts_with(expected == Phase::Failed ? "Tomada interrompida."
                                                                  : "Tomada concluída.") &&
                  text.line.find("Fita sem envio.") != text.line.npos &&
                  text.line.ends_with(pad ? "Quadrado para repetir." : "R para repetir."),
              "State, upload or retry");
        check(text.primary == (pad ? "X    TROCAR VERSÃO" : "ENTER    TROCAR VERSÃO") &&
                  text.secondary == (pad ? "CÍRCULO    SAIR DO ENSAIO" : "ESC    SAIR DO ENSAIO"),
              "Controller or keyboard labels");
        for (auto term : {"aprovada", "cachê", "R$", "recebido", "show concluído"})
            check(text.line.find(term) == text.line.npos, "Invented payment or approval");

        const auto stats =
            measure("Acerto   100%        Perfeitas   150        Maior combo   150", 26, false);
        const auto line = measure(text.line, 22, false);
        const auto top = 618 - line.h / 2;
        check(line.w <= 820 && top > 576 - stats.h / 2 + stats.h && top + line.h < 660,
              "Result line collides with stats or controls");
        longest = std::max(longest, line.w);
        for (bool left : {false, true}) {
            const auto button = measure(left ? text.primary : text.secondary, left ? 29 : 27, true);
            const int x = left ? 417 : 818, start = x + 365 / 2 - button.w / 2;
            check(button.w <= 365 - 12 && start >= x + 6 && start + button.w <= x + 359 && button.h < 72 &&
                      696 - button.h / 2 > 660,
                  "Result chip overflow");
            chips = std::max(chips, button.w);
        }
    }
    check(std::ranges::equal(room.history().events(), before.events()) &&
              room.history().balance() == before.balance() && room.current() == attempt &&
              room.selected() == cut && room.phase() == expected,
          "Read modified rehearsal");
}

void report(Controller &room, rhythm::Session &game, bool failed) {
    const auto take = room.current();
    const int end = tour::arrangement::milliseconds(bounds(take->cut).outputFrames());
    inspect(room, Phase::Playing);
    if (failed) {
        rhythm::Chart chart;
        for (int ms = 1000; ms < 4000; ms += 200)
            chart.push_back({ms, 0, 0});
        game.reset(chart, 2);
        room.bind(take, game);
        game.step(5000, {});
        check(game.failed && room.report(take, "Asfalto", game, 5000, end, true), "Elimination");
        inspect(room, Phase::Failed);
    } else {
        game.reset({{1000, 1, 300}}, 2);
        room.bind(take, game);
        game.step(1000, {false, true});
        check(!room.report(take, "Asfalto", game, end, end, false), "Unfinished hold");
        game.step(1300, {});
        check(!room.report(take, "Asfalto", game, end - 1, end, false) &&
                  !room.report(take, "Asfalto", game, end, end, true),
              "Early playback completion");
        inspect(room, Phase::Playing);
        check(room.report(take, "Asfalto", game, end, end, false), "Natural end rejected");
        inspect(room, Phase::Finished);
    }
}

void exercise(const History &origin, Cut first, bool failed) {
    Controller room(origin);
    rhythm::Session game; // Reuse the same object across resets like the live host.
    inspect(room, Phase::Ready);
    auto take = room.start(first, catalog);
    report(room, game, failed);
    const auto replay = room.repeat(catalog);
    check(replay != take && replay->cut == first, "Retry changed version or reused attempt");
    report(room, game, !failed);
    check(room.back() && !room.selected(), "Change cut");
    inspect(room, Phase::Ready);

    const auto other = first == Cut::LongFullSolo ? Cut::ShortNoLongSolo : Cut::LongFullSolo;
    take = room.start(other, catalog);
    room.cancel(take);
    inspect(room, Phase::Ready);
    take = room.start(other, catalog);
    check(take->cut == other, "Cut remained selected");
    report(room, game, failed);
    check(room.exit() && !room.current(), "Leave result");
    inspect(room, Phase::Exited);
    check(std::ranges::equal(room.history().events(), origin.events()) && room.history().visit()->owesJo() &&
              room.history().visit()->liaWantsWrittenDeal() && !room.history().visit()->date()->departed() &&
              !room.history().visit()->date()->receipt(),
          "Take credited a show or erased the previous decision");
}
} // namespace

int main() {
    try {
        constexpr std::array<career::itinerary::Record, 3> records{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        const career::itinerary::Plan plan(records);
        const auto band = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                              .soundcheck(Amp::Jo)
                              .reply(Reply::PromiseSaturday)
                              .duel(Result::Won, Slot::Saturday)
                              .finishOpening()
                              .leave(Exit::Radio);
        const auto home =
            recap::evidence(plan, band).record({Id::Contract, int(career::booking::Route::Decline)});
        for (auto cut : {Cut::ShortNoLongSolo, Cut::LongFullSolo})
            for (bool failed : {false, true})
                exercise(home, cut, failed);
        std::cout << "Garage results OK: " << results << " layouts, " << cache.size() << " metrics, max "
                  << longest << " line, " << chips << " chip, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}