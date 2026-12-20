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

#include "../src/ui/festival.h"
#include "../src/game/festival_menu.h"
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

using betimui::money;
using betimui::Panel;
using festival::Choice;
using festival::Session;
using tour::festival::Menu;

Panel inspectVariant(const Menu &menu, int count, bool linked) {
    const auto &session = menu.session();
    const auto before = session.history();
    const auto balance = session.balance();
    const auto p = linked ? betimui::festivalPanel(session, menu.review(), true)
                          : betimui::festivalPanel(session, menu.review());
    check(menu.count() == count && p.count() == count, "Menu layout");
    if (!count) {
        labels.clear();
        betimui::draw(p, 0);
        check(labels.empty() && !p.visible && p.hit(125, 590) == Panel::noHit, "Visible exit");
        return p;
    }
    check(p.visible && p.cash == money(balance) && p.notice.find("carreira salva") != std::string::npos,
          "Stale cash or warning");
    check(p.command(p.hit(95, 773)) == betimui::Command::Back && p.hit(95, 773) == Panel::back &&
              p.move(0, -1) == count - 1 && p.move(count - 1, 1) == 0,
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

    check(session.balance() == balance && std::ranges::equal(session.history().events(), before.events()),
          "Drawing changed history");
    check(p.place.find("DIVINÓPOLIS") != p.place.npos && p.amp == "AMPLIFICADOR DA BANDA",
          "Festival venue or borrowed amplifier");
    check(
        p.guitar.starts_with(session.visit().journey().chapter().guitar == 2 ? "Guitarra 02" : "Guitarra 01"),
        "Wrong pickups");
    return p;
}

Panel inspect(const Menu &menu, int count) {
    const auto baseline = inspectVariant(menu, count, false);
    const auto connected = inspectVariant(menu, count, true);
    const bool next = count && menu.session().choice().has_value();
    for (int i = 0; i < baseline.count(); ++i) {
        const bool change = next && i == 0;
        if (change)
            check(baseline.count() == 1 && baseline.buttons[i].text == "SAIR DO ENSAIO",
                  "Default exit changed");
        check(connected.buttons[i].text == (change ? "CONFERIR REPERTÓRIO" : baseline.buttons[i].text) &&
                  connected.command(i) == baseline.command(i),
              "Unexpected route or command");
    }
    return baseline;
}

void afternoon(const History &arrival) {
    const Session source(arrival);
    const bool debt = source.visit().owesJo();
    const auto setup = inspect(Menu(source), debt ? 2 : 1);
    if (debt)
        check(setup.buttons[0].text.find("JÔ") != std::string::npos && setup.role.starts_with("JÔ"),
              "Missing setup");
    check(setup.buttons[int(debt)].text.find("LIA") != std::string::npos, "Soundcheck hidden");
    if (!debt)
        check(!betimui::festivalPanel(source, Choice::HelpJo).visible, "Help offered after repayment");

    for (int row = 0; row < setup.count(); ++row) {
        const bool jo = debt && row == 0;
        const auto option = jo ? Choice::HelpJo : Choice::ExtraLia;
        Menu menu(source);
        check(menu.choose(setup.hit(105, 602 + 91 * row)) && menu.review() == option,
              "Action does not match menu row");
        const auto prompt = inspect(menu, 2);
        check(prompt.buttons[0].text == "VOLTAR" && prompt.command(0) == betimui::Command::Back &&
                  prompt.buttons[1].text.starts_with("CONFIRMAR") &&
                  prompt.buttons[1].text.find(jo ? "JÔ" : "LIA") != std::string::npos,
              "Review control order");
        check(prompt.context.find(jo ? "quita" : "pode abrir") != std::string::npos, "Missing tradeoff");
        check(menu.choose(prompt.hit(96, 577)) && !menu.review() && !menu.session().choice(),
              "Back committed");
        check(menu.choose(row) && menu.back() && !menu.finished() && !menu.review(), "Footer back committed");
        check(std::ranges::equal(menu.session().history().events(), arrival.events()) &&
                  menu.session().balance() == arrival.balance(),
              "Review charged cash or debt");
        check(menu.choose(row) && menu.choose(prompt.hit(96, 668)) && !menu.choose(1),
              "Final action repeated");
        const auto &session = menu.session();
        check(session.choice() == option && session.balance() == arrival.balance() &&
                  !session.visit().date()->receipt(),
              "Choice settled show");
        const auto end = inspect(menu, 1);
        check(end.buttons[0].text == "SAIR DO ENSAIO" && end.role.starts_with(jo ? "JÔ" : "LIA"),
              "Final action or speaker");
        check((end.context.find("fechada") != end.context.npos) == (debt && !jo), "Pending loan mismatch");
        const auto memory = session.record();
        const auto resumed = inspect(Menu(Session::resume(arrival, memory)), 1);
        check(resumed.title == end.title && resumed.detail == end.detail && resumed.cash == end.cash,
              "Resumed panel diverged");
        const auto paid = Session::resume(session.history().record({Id::Settlement}), memory);
        inspect(Menu(paid), 0);
        auto cancelled = menu;
        check(cancelled.back() && cancelled.finished() && cancelled.session().choice() == option &&
                  cancelled.session().balance() == arrival.balance(),
              "Back changed the afternoon");
        check(menu.choose(0) && menu.finished(), "Return to host");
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
            for (const auto amp : {Amp::Jo, Amp::Own})
                for (auto exit : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio}) {
                    const auto visit =
                        Visit(plan.choose(amp == Amp::Jo ? Transport::LeaveWithBeto : Transport::Van))
                            .soundcheck(amp)
                            .reply(amp == Amp::Jo ? Reply::PromiseSaturday : Reply::RehearseWithLia)
                            .duel(Result::Won, Slot::Sunday)
                            .finishOpening()
                            .leave(exit);
                    const auto table = recap::evidence(plan, visit);
                    const auto arrive = [](const History &h) {
                        return h.record({Id::Contract, int(Route::Divinopolis)}).record({Id::Depart});
                    };
                    afternoon(arrive(table));
                    if (visit.benchOpen())
                        afternoon(arrive(table.record({Id::Pedal})));
                }
        std::cout << "Festival UI OK: " << drawings << " layouts, " << cache.size() << " metrics, " << checks
                  << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}