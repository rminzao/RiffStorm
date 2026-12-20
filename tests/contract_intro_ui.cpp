// UI contract only. Instrument the chapter's real draw calls without a window.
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
int checks = 0, drawings = 0, selectedY = -1;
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

struct Label {
    std::string text;
    int x, y, w, h;
};
std::vector<Label> labels;
enum C { black, white, dim, cyan, yellow };
bool pad = false;
constexpr int menuArt = 0;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int x, int y, int w, int h, C) {
    check(x >= 0 && y >= 0 && x + w <= 1600 && y + h <= 900, "Panel outside canvas");
}
void tape(int x, int y, int w, int h) {
    box(x, y, w, h, yellow);
}
void txt(const std::string &s, int x, int y, int size, C, bool centered, int limit, bool heavy = true) {
    const auto [w, h] = measure(s, size, heavy);
    if (w > limit)
        throw std::runtime_error(s + " too wide: " + std::to_string(w) + " > " + std::to_string(limit));
    x -= centered ? w / 2 : 0;
    y -= h / 2;
    for (const auto &other : labels)
        if (x < other.x + other.w && other.x < x + w && y < other.y + other.h && other.y < y + h)
            throw std::runtime_error("Text overlap: " + s + " / " + other.text);
    labels.push_back({s, x, y, w, h});
}
void small(const std::string &s, int x, int y, int size, C c, bool centered, int limit) {
    txt(s, x, y, size, c, centered, limit, false);
}
void chip(int x, int y, int w, int h, const std::string &s, bool active, int size) {
    check(x == 96 && (y == 577 || y == 668) && w == 758 && h == 76, "Button geometry");
    txt(s, x + w / 2, y + h / 2, size, white, true, w - 12);
    check(labels.back().h < h, "Button height");
    if (active)
        selectedY = y;
}
} // namespace

#include "../src/ui/contract_intro.h"
#include "../src/career/betim_recap.h"
#include "../src/game/contract_visit.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using career::betim::events::History;
using career::betim::events::Id;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;
using namespace tour::setlist;
using betimui::money;
using betimui::Panel;

using Show = tour::contract::Visit;
const std::array<std::string, 2> catalog{"Asfalto", "Betim"};
int widest = 0;

Panel inspect(const Controller &show, std::string_view id, std::string_view title, Catalog audio, int rows,
              bool speech) {
    const auto card = betimui::contractIntroPanel(show, id, title, audio);
    const auto base = betimui::contractSetPanel(show, title, audio);
    check(card.count() == rows, "Menu shape");
    if (!rows) {
        labels.clear();
        betimui::draw(card, 0);
        check(labels.empty() && card.hit(96, 577) == Panel::noHit, "Overlay outside set menu");
        return card;
    }
    check(card.title == base.title && card.role == base.role && card.place == base.place &&
              card.cash == base.cash && card.context == base.context && card.notice == base.notice &&
              card.guitar == base.guitar && card.amp == base.amp,
          "Intro changed set metadata");
    if (show.set().tracks[show.played()].id == id)
        check(card.speech == base.speech && card.detail == base.detail && card.count() == base.count(),
              "Title or availability changed");
    const auto line = riffstorm::stage::contractIntro(show, id, title, audio);
    if (speech) {
        check(!line.empty() && card.continuation == "“" + std::string(line) + "”", "Call not quoted");
        check(base.continuation.empty(), "Call replaced second title line");
    } else
        check(!card.continuation.starts_with("“"), "Call appeared over a warning or long title");
    check(card.command(Panel::back) == betimui::Command::Back && card.hit(95, 773) == Panel::back &&
              card.command(rows - 1) == betimui::Command::Back && card.hit(96, 577) == 0 &&
              card.hit(96, 668) == (rows == 2 ? 1 : Panel::noHit),
          "Back or selection moved");
    for (bool controller : {false, true}) {
        pad = controller;
        selectedY = -1;
        labels.clear();
        betimui::draw(card, controller ? 1 : 0, controller ? 2 : 0);
        ++drawings;
        check(selectedY == (controller && rows == 2 ? 668 : 577), "Focus row");
        auto verify = [&](const std::string &text, int center) {
            const auto found = std::ranges::find(labels, text, &Label::text);
            check(found != labels.end(), "Missing row");
            const auto &label = *found;
            check(label.x == 99 && label.y + label.h / 2 == center && label.w <= 754, "Caption moved");
            if (center == 375 && speech)
                widest = std::max(widest, label.w);
        };
        verify(card.speech, 336);
        if (!card.continuation.empty())
            verify(card.continuation, 375);
        verify(card.context, 451);
        verify(card.detail, 492);
        verify(card.notice, 536);
    }
    return card;
}

void exercise(Show &host) {
    const auto &show = host.set();
    const auto balance = show.history().balance();
    while (show.phase() == Phase::Ready) {
        const auto position = show.played();
        const auto &id = show.set().tracks.at(position).id;
        const auto title = id == "Betim" ? "Deixa o três vazio" : "Asfalto";
        const auto normal = inspect(show, id, title, catalog, 2, true);
        check(normal.speech == title && normal.buttons[0].text == "INICIAR FAIXA", "Lost play command");
        const auto longTitle = std::string(97, 'W');
        const auto split = inspect(show, id, longTitle, catalog, 2, false);
        check(split.continuation == betimui::contractSetPanel(show, longTitle, catalog).continuation &&
                  split.continuation.ends_with("…"),
              "Long title lost priority");
        const std::array<std::string, 3> duplicate{"Asfalto", "Betim", id};
        check(inspect(show, id, title, {}, 1, false).detail.starts_with("Áudio indisponível") &&
                  inspect(show, id, title, duplicate, 1, false).detail.starts_with("Áudio indisponível"),
              "Audio warning lost");
        for (auto key : {"", id == "Betim" ? "Asfalto" : "Betim"})
            check(inspect(show, key, title, catalog, 1, false).speech == "Título indisponível",
                  "Stale title");
        check(inspect(show, id, "  ", catalog, 1, false).detail.starts_with("Confira o título"), "No title");
        check(show.played() == position && show.history().balance() == balance, "Redraw changed set");
        auto attempt = host.start(catalog);
        inspect(show, id, title, catalog, 0, false);
        host.audioFailed(attempt);
        check(inspect(show, id, title, catalog, 2, true).continuation == normal.continuation, "Retry intro");
        attempt = host.start(catalog);
        host.report({attempt, id, Outcome::Completed}, catalog);
    }
    check(show.phase() == Phase::Complete, "Incomplete show");
    inspect(show, "Asfalto", "Asfalto", catalog, 0, false);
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

        Show bh(manager), door(sete, std::nullopt, career::sete::Gate{});
        exercise(bh);
        exercise(door);
        for (auto option : {festival::Choice::HelpJo, festival::Choice::ExtraLia}) {
            const auto chosen = festival::Session(festivalTrip).choose(option);
            Show show(chosen.history(), chosen.record());
            exercise(show);
        }
        Show cancelled(manager);
        check(cancelled.exit(), "Cancelled show");
        inspect(cancelled.set(), "Asfalto", "Asfalto", catalog, 0, false);
        std::cout << "Intro UI OK: " << drawings << " layouts, " << cache.size() << " labels, widest call "
                  << widest << ", " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}