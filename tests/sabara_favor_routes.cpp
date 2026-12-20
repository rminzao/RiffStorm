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

#include "../src/ui/sabara_favor.h"
#include "../src/career/betim_recap.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using career::betim::events::History;
using career::betim::events::Id;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;

using betimui::Panel;
using tour::sabara::Menu;
using tour::sabara::Page;
using enum festival::Choice;
using Memory = std::optional<festival::Record>;
using Afternoon = riffstorm::stage::betim::sabara::Afternoon;

Panel inspect(const Menu &menu, Page expected) {
    const auto before = menu.history();
    const auto p = betimui::sabaraFavorPanel(menu);
    const int count = expected == Page::Exit ? 0 : expected == Page::Done ? 1 : 2;
    check(menu.page() == expected && p.count() == count && menu.count() == count, "Menu shape");
    if (!count) {
        labels.clear();
        betimui::draw(p, 0);
        check(labels.empty() && menu.finished() && p.hit(96, 577) == Panel::noHit, "Hidden menu");
        return p;
    }
    const auto &line = menu.scene();
    check(p.cash == betimui::money(before.balance()) && p.place.starts_with("SABARÁ"),
          "Wrong balance or venue");
    check(
        p.guitar.starts_with(before.visit()->journey().chapter().guitar == 2 ? "Guitarra 02" : "Guitarra 01"),
        "Changed guitar");
    check(p.notice.find(line.afternoon == Afternoon::Pending ? "sem registro" : "carreira salva") !=
              p.notice.npos,
          "Lost save or missing-record notice");
    if (expected == Page::Review) {
        if (line.lia)
            check(p.context.starts_with("LIA") && p.detail == line.lia.continuation, "Written deal missing");
        else if (line.context)
            check(p.context.ends_with(line.context.speech) && p.detail == line.context.continuation,
                  "Lost previous city");
    } else {
        check(p.role == line.jo.role && p.speech == line.jo.speech && p.continuation == line.jo.continuation,
              "Changed Jo's words");
        if (line.afternoon == Afternoon::ExtraLia)
            check(p.detail.find("Lia") != p.detail.npos, "Forgot Lia");
        if (line.lia)
            check(p.detail.find("por escrito") != p.detail.npos, "Saturday erased");
    }
    check(p.hit(95, 773) == Panel::back && p.move(0, -1) == count - 1 && p.move(count - 1, 1) == 0,
          "Back and navigation");
    check(p.hit(96, 577) == 0 && p.hit(853, 652) == 0 && p.hit(96, 653) == Panel::noHit &&
              p.hit(96, 668) == (count == 1 ? Panel::noHit : 1) && p.hit(96, 744) == Panel::noHit,
          "Click boundaries");
    for (bool controller : {false, true}) {
        pad = controller;
        selectedY = -1;
        labels.clear();
        betimui::draw(p, controller ? 1 : 0, controller ? 2 : 0);
        ++drawings;
        check(selectedY == (controller && count == 2 ? 668 : 577), "Selected button");
        check(labels.at(2).text == p.title && labels.at(3).text == p.role && labels.at(4).text == p.speech,
              "Dialogue order");
        std::size_t index = 5;
        for (const auto *text : {&p.continuation, &p.context, &p.detail, &p.notice})
            if (!text->empty())
                check(labels.at(index++).text == *text, "Quote or terms missing");
        for (int row = 0; row < count; ++row)
            check(labels.at(labels.size() - 2 - count + row).text == p.buttons[row].text &&
                      !p.buttons[row].text.empty(),
                  "Option label");
        check(labels.back().text.find(controller ? "X para" : "Enter para") != std::string::npos,
              "Input prompt");
    }

    check(menu.history().balance() == before.balance() &&
              std::ranges::equal(menu.history().events(), before.events()),
          "Read changed memory");
    return p;
}

void rejected(const History &trip, const Memory &memory) {
    const auto rows = trip.events().size();
    try {
        const Menu invalid(trip, memory);
        (void)invalid;
    } catch (const std::invalid_argument &) {
        check(trip.events().size() == rows, "Rejected memory changed history");
        return;
    }
    throw std::runtime_error("Foreign festival record accepted");
}

void exercise(const History &paid, const Memory &memory = {}) {
    Menu menu(paid, memory);
    const auto before = paid.visit().value();
    const auto offer = inspect(menu, Page::Offer);
    for (bool footer : {false, true}) {
        auto postpone = menu;
        check(footer ? postpone.back() : postpone.choose(offer.hit(96, 668)), "Defer");
        inspect(postpone, Page::Exit);
        check(!postpone.choose(1) && !postpone.back() && postpone.history().balance() == paid.balance() &&
                  postpone.history().visit()->owesJo() && !postpone.history().visit()->benchOpen() &&
                  std::ranges::equal(postpone.history().events(), paid.events()),
              "Deferred action changed debt");
        inspect(Menu(postpone.history(), memory), Page::Offer);
    }

    check(menu.choose(offer.hit(96, 577)), "Review");
    const auto review = inspect(menu, Page::Review);
    for (bool footer : {false, true}) {
        auto back = menu;
        check(footer ? back.back() : back.choose(review.hit(96, 577)), "Cancel");
        const auto reopened = inspect(back, Page::Offer);
        check(reopened.speech == offer.speech && back.history().visit()->owesJo() &&
                  std::ranges::equal(back.history().events(), paid.events()),
              "Cancel repaid debt");
    }
    check(menu.choose(review.hit(96, 668)) && !menu.choose(1), "Double confirmation");
    const auto done = inspect(menu, Page::Done);
    const auto &after = menu.history();
    const auto band = after.visit().value();
    check(after.events().size() == paid.events().size() + 1 &&
              after.events().back().command.id == Id::Reunion && after.events().back().delta == 0 &&
              !band.owesJo() && band.benchOpen() && done.cash == offer.cash,
          "Confirmation and balance");
    check(band.balance() == before.balance() && band.date() == before.date() &&
              band.ninaTrustDelta() == before.ninaTrustDelta() && band.reputation() == before.reputation() &&
              band.liaWantsWrittenDeal() == before.liaWantsWrittenDeal() &&
              band.invitedByLia() == before.invitedByLia(),
          "New reward or broken promise");
    if (memory)
        check(festival::Session::resume(after, *memory).choice() == ExtraLia, "Lost afternoon record");
    inspect(Menu(after, memory), Page::Exit);
    for (bool footer : {false, true}) {
        auto close = menu;
        check(footer ? close.back() : close.choose(0), "Exit");
        inspect(close, Page::Exit);
        check(std::ranges::equal(close.history().events(), after.events()), "Exit changed decision");
    }
}

void tourDates(const Plan &plan) {
    auto opening = [&](Slot slot, Reply reply, Amp amp = Amp::Jo, Exit exit = Exit::Radio) {
        const auto band = Visit(plan.choose(Transport::LeaveWithBeto))
                              .soundcheck(amp)
                              .reply(reply)
                              .duel(Result::Won, slot)
                              .finishOpening()
                              .leave(exit);
        return recap::evidence(plan, band);
    };
    inspect(Menu(History(plan)), Page::Exit);
    const auto table = opening(Slot::Saturday, Reply::PromiseSaturday);
    inspect(Menu(table), Page::Exit);
    inspect(Menu(table.record({Id::Contract, int(Route::Decline)})), Page::Exit);
    const auto bh = table.record({Id::Contract, int(Route::BeloHorizonte)});
    inspect(Menu(bh), Page::Exit);
    const auto arrival = bh.record({Id::Depart});
    inspect(Menu(arrival), Page::Exit);
    const auto paid = arrival.record({Id::Settlement});
    check(paid.balance() == table.balance() + 25200 && paid.visit()->liaWantsWrittenDeal(),
          "BH payoff or promise");
    exercise(paid);
    const auto plain = opening(Slot::Saturday, Reply::RehearseWithLia);
    exercise(plain.record({Id::Contract, int(Route::BeloHorizonte)})
                 .record({Id::Depart})
                 .record({Id::Settlement}));
    const auto sete = plain.record({Id::Contract, int(Route::SeteLagoas)}).record({Id::Depart});
    for (int count : {0, 32, 132, 133, 200}) {
        const auto door = sete.record({Id::Settlement, count});
        check(door.balance() == plain.balance() - 8000 + 250 * count, "Door receipt");
        exercise(door);
    }

    auto trip = [&](Amp amp, Exit exit, Reply reply = Reply::PromiseSaturday) {
        return opening(Slot::Sunday, reply, amp, exit)
            .record({Id::Contract, int(Route::Divinopolis)})
            .record({Id::Depart});
    };
    const auto div = trip(Amp::Jo, Exit::Radio);
    const festival::Session session(div);
    const auto lia = session.choose(ExtraLia), jo = session.choose(HelpJo);
    inspect(Menu(div, lia.record()), Page::Exit);
    const auto fixed = div.record({Id::Settlement});
    check(fixed.balance() == div.balance() + 35000, "Festival payment");
    exercise(fixed);
    exercise(fixed, lia.record());
    const auto mounted = jo.history().record({Id::Settlement});
    inspect(Menu(mounted, jo.record()), Page::Exit);
    inspect(Menu(mounted), Page::Exit);
    rejected(fixed, jo.record());
    rejected(mounted, lia.record());
    rejected(paid, lia.record());
    rejected(trip(Amp::Jo, Exit::Radio, Reply::RehearseWithLia).record({Id::Settlement}), lia.record());
    for (auto amp : {Amp::Jo, Amp::Own}) {
        const auto free = trip(amp, amp == Amp::Own ? Exit::Radio : Exit::LoadGear);
        const auto extra = festival::Session(free).choose(ExtraLia);
        inspect(Menu(free.record({Id::Settlement}), extra.record()), Page::Exit);
    }
}
} // namespace

int main() {
    try {
        constexpr std::array<Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        constexpr std::array<Record, 3> second{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        for (const auto &plan : {Plan(first), Plan(second)})
            tourDates(plan);
        std::cout << "Sabara favor routes OK: " << drawings << " layouts, " << cache.size() << " metrics, "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}