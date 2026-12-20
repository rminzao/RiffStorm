// UI contract only. Instrument the chapter's real draw calls without a window.
#include <algorithm>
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

#include "../src/ui/betim_table.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using tour::table::Controller;
using tour::table::Page;
using Key = tour::table::Command;
using betimui::money;
using betimui::Panel;

int widest = 0, both = 0, one = 0, noRoute = 0, blocked = 0;
Panel inspect(const Controller &c) {
    const auto before = c.history();
    const auto p = betimui::tablePanel(c);
    const auto item = c.focus().value();
    check(p.cash == money(before.balance()) && p.visible && !p.continuation.empty() &&
              p.notice.find("carreira salva") != std::string::npos,
          "Lost cash, dialogue or rehearsal notice");
    check(p.count() == c.count() && p.hit(95, 773) == Panel::back && p.hit(96, 577) == 0 &&
              p.buttons[0].text == "VOLTAR" && p.hit(96, 668) == (item.available() ? 1 : Panel::noHit),
          "Selection geometry");
    check(p.command(0) == betimui::Command::Back && c.command(0) == Key::Back &&
              c.command(1) == (item.available() ? Key::Buy : Key::None),
          "Purchase order");
    for (bool device : {false, true}) {
        pad = device;
        selectedY = -1;
        labels.clear();
        betimui::draw(p, p.move(0, device ? 1 : 0));
        ++drawings;
        check(selectedY == (device && item.available() ? 668 : 577), "Keyboard or gamepad selection");
        for (int i : {0, 1}) {
            const auto &row = labels.at(6 + i);
            check(row.text == (i ? p.detail : p.context) && row.x == 99 &&
                      row.y + row.h / 2 == (i ? 492 : 451) && row.x + row.w <= 853,
                  "Budget text displaced");
            widest = std::max(widest, row.w);
        }
    }
    check(std::ranges::equal(before.events(), c.history().events()) &&
              c.history().balance() == before.balance() && !c.visit().date(),
          "Rendering changed the deal");
    return p;
}

// Compare the display with a trip on a copy of Visit. Do not use the new
// estimate function here, and never settle a show to predict its arrival.
void preview(Controller &c, int row) {
    check(c.page() == Page::Guitar && c.choose(row), "Open equipment details");
    const auto item = c.focus().value();
    auto card = inspect(c);
    if (!item.available()) {
        ++blocked;
        check(card.detail == "A banda pode seguir sem essa peça." &&
                  card.context.starts_with(item.block == workshop::Block::Favor ? "Falta ajudar Jô"
                                                                                : "Vença Jô") &&
                  !c.choose(1),
              "Blocked item showed a route");
    } else {
        const auto future = c.visit().buy(row ? Item::Connector : Item::VolumePedal);
        const auto price = money(item.cost), rest = money(future.balance());
        check(card.context.ends_with(price) && card.buttons[1].text.ends_with(price), "Lost price");
        std::string roads;
        int routes = 0;
        auto city = [&](Route route, const char *name) {
            if (!future.canChoose(route))
                return;
            const auto arrival = future.choose(route).depart();
            if (routes++)
                roads += "   /   ";
            roads += name;
            roads += money(arrival.balance());
        };
        city(Route::BeloHorizonte, "BH ");
        city(Route::Divinopolis, "Divinópolis ");
        city(Route::SeteLagoas, "Sete Lagoas ");
        if (routes) {
            ++(routes == 2 ? both : one);
            check(card.context == "Após a compra   " + rest + "   /   Custo da peça   " + price &&
                      card.detail == "Após a ida   " + roads,
                  "Stale route, fare or assumed payment");
        } else {
            ++noRoute;
            check(card.context == "Custo agora   /   " + price &&
                      card.detail == "Se confirmar, sobram " + rest + " no caixa.",
                  "Offered a dismissed date");
        }
        const auto events = c.history().events().size();
        check(c.choose(card.hit(96, 668)) && c.board().balance == future.balance() &&
                  c.history().events().size() == events + 1,
              "Purchase amount");
        card = inspect(c);
        check(card.context == (row ? "Conector reformado" : "Pedal montado") &&
                  card.detail == "O valor já saiu do caixa." && !c.choose(1),
              "Repeated purchase or stale estimate");
    }
    check(c.choose(0) && c.page() == Page::Guitar, "Back to equipment");
}

void route(const Plan &plan, Reply reply, Slot slot, Result result = Result::Won, bool loan = false) {
    using enum career::itinerary::Transport;
    const auto visit = Visit(plan.choose(loan ? LeaveWithBeto : Van))
                           .soundcheck(loan ? Amp::Jo : Amp::Own)
                           .reply(reply)
                           .duel(result, slot)
                           .finishOpening()
                           .leave(Exit::Radio);
    for (bool dismiss : {false, true}) {
        Controller base(plan, visit);
        if (dismiss) {
            check(base.choose(1) && base.choose(1) && base.choose(0) && base.choose(1) &&
                      base.page() == Page::RefusedDario && base.back() && base.back() &&
                      base.page() == Page::Receipt,
                  "Return after dismissing the manager");
            check(!base.visit().canChoose(Route::BeloHorizonte), "Manager still available");
        }
        check(base.choose(0) && base.choose(0), "Reach bench");
        for (int first : {0, 1}) {
            auto table = base;
            preview(table, first);
            preview(table, 1 - first);
            check(table.visit().owesJo() == loan && !table.visit().date(),
                  "A purchase changed the loan or booked a gig");
        }
    }
}
} // namespace

int main() try {
    constexpr std::array<Record, 4> upgraded{{{Decision, int(career::Choice::Rehearse)},
                                              {Garage, 80},
                                              {Upgrade, career::upgradeCost},
                                              {Club, 90}}};
    constexpr std::array<Record, 3> regular{
        {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    for (const auto &plan : {Plan(upgraded), Plan(regular)}) {
        route(plan, Reply::PromiseSaturday, Slot::Sunday);
        route(plan, Reply::RehearseWithLia, Slot::Saturday);
        route(plan, Reply::PromiseSaturday, Slot::Saturday);
        route(plan, Reply::RehearseWithLia, Slot::Sunday, Result::Lost);
        route(plan, Reply::PromiseSaturday, Slot::Sunday, Result::Won, true);
    }
    check(both && one && noRoute && blocked, "Missing budget branch");
    std::cout << drawings << " panels, " << checks << " checks, " << both << " pairs, " << one << " singles, "
              << noRoute << " without a route, " << blocked << " blocked, widest " << widest << "/754 px\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
