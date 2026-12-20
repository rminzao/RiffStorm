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
int gearCanvas = 1600, ampWidth = 0, balanceWidth = 0, ampBoxes = 0, minFont = 100;
int px(int coord) {
    return (coord * gearCanvas + 800) / 1600;
}
enum C { black, white, dim, cyan, yellow };
bool pad = false;
constexpr int menuArt = 0;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int x, int y, int w, int h, C) {
    if (x == 1082 && y == 350) {
        ++ampBoxes;
        check(w == 468 && h == 64, "Gear panel geometry");
    }
    check(x >= 0 && y >= 0 && x + w <= 1600 && y + h <= 900, "Panel outside canvas");
}
void tape(int x, int y, int w, int h) {
    box(x, y, w, h, yellow);
}
void txt(const std::string &s, int x, int y, int size, C, bool centered, int limit, bool heavy = true) {
    // UI labels are rasterized at twice their logical size before the
    // renderer fits the complete 1600x900 canvas to the viewport.
    const auto measured = measure(s, size, heavy);
    if (measured.w > limit)
        throw std::runtime_error(s + " too wide: " + std::to_string(measured.w) + " > " +
                                 std::to_string(limit));
    if (y == 382) {
        check(x == 1316 && size == 26 && limit == 440 && centered, "Gear text geometry");
        ampWidth = std::max(ampWidth, measured.w);
    }
    if (y == 184)
        balanceWidth = std::max(balanceWidth, measured.w);
    minFont = std::min(minFont, px(size));
    const int left = x - (centered ? measured.w / 2 : 0), top = y - measured.h / 2;
    x = px(left);
    y = px(top);
    const int w = px(left + measured.w) - x, h = px(top + measured.h) - y;
    check(minFont >= 14 && x >= 0 && y >= 0 && x + w <= gearCanvas && y + h <= px(900),
          "Scaled label bounds");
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
    check(labels.back().h < px(h), "Button height");
    if (active)
        selectedY = y;
}
} // namespace

#include "../src/ui/betim_table.h"
#include "../src/ui/betim_departure.h"
#include "../src/ui/contract_set.h"
#include "../src/ui/contract_settlement.h"
#include "../src/ui/festival.h"
#include "../src/game/contract_arrangement.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using betimui::money;
using betimui::Panel;
using career::booking::Cents;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;
using events::History;
using events::Id;

int trips = 0, payments = 0, empty = 0;
constexpr auto bandAmp = "AMPLIFICADOR DA BANDA", houseAmp = "AMPLIFICADOR DA CASA";

void inspect(const Panel &p, Cents cash, std::string_view gear) {
    check(p.visible && p.cash == money(cash) && p.amp == gear, "Cash or equipment label");
    if (gear.empty())
        ++empty;
    for (int screen : {1600, 1280})
        for (bool controller : {false, true}) {
            gearCanvas = screen;
            pad = controller;
            labels.clear();
            selectedY = -1;
            ampBoxes = 0;
            const int row = p.move(0, controller ? 1 : 0);
            betimui::draw(p, row, controller ? 2 : 0);
            ++drawings;
            check(selectedY == p.buttons[row].bounds.y && p.hit(100, selectedY + 8) == row, "Selection");
            check(ampBoxes == int(!gear.empty()), "Missing or orphan gear panel");
            int gearText = 0;
            bool cashSeen = false;
            for (const auto &l : labels) {
                if (l.x >= px(1082) && l.y >= px(350) && l.y < px(414)) {
                    ++gearText;
                    check(l.text == gear && l.x + l.w <= px(1550) && l.y + l.h <= px(414),
                          "Gear label displaced");
                }
                cashSeen |= l.x == px(1117) && l.text == p.cash;
            }
            check(cashSeen && gearText == ampBoxes, "Band card lost text");
        }
}

// Do not carry the amp from a previous show to an unconfirmed stage.
std::string_view reminder(const Visit &v) {
    if (v.owesJo())
        return "FAVOR A JÔ PENDENTE";
    if (v.hasPedal())
        return v.hasConnector() ? "PEDAL DE VOLUME   /   CABO REFORMADO" : "PEDAL DE VOLUME";
    if (v.hasConnector())
        return "CABO COM FITA VERMELHA";
    if (v.amp() == Amp::Jo)
        return "FAVOR A JÔ PAGO";
    return v.date() ? std::string_view{} : bandAmp;
}

void program(const History &arrival, Route city, const std::optional<festival::Record> &memory = {}) {
    namespace seats = career::sete;
    const auto amp = city == Route::BeloHorizonte ? houseAmp : bandAmp;
    std::optional<seats::Gate> tickets;
    if (city == Route::SeteLagoas)
        tickets = seats::Gate{}
                      .record({1, seats::Source::Advance, seats::Kind::Paid})
                      .record({2, seats::Source::Door, seats::Kind::Paid})
                      .record({3, seats::Source::Door, seats::Kind::Courtesy});
    tour::setlist::Controller show(arrival, tour::arrangement::program(city, tickets ? &*tickets : nullptr),
                                   memory);
    check(show.set().amplifier == tour::gear::project(arrival.visit().value()).contract,
          "Contract and set disagree");
    const std::array<std::string, 2> catalog{"Asfalto", "Betim"};
    const auto cash = arrival.balance();
    while (show.phase() == tour::setlist::Phase::Ready) {
        const auto title = show.set().tracks.at(show.played()).id;
        inspect(betimui::contractSetPanel(show, title, catalog), cash, amp);
        const auto song = show.start(catalog);
        show.report({song, song->id, tour::setlist::Outcome::Completed}, catalog);
    }
    check(show.proof() && show.history().balance() == cash, "Set paid automatically");
    tour::settlement::Controller bill(arrival, *show.proof(), tickets);
    const auto receipt = bill.receipt();
    const auto info = reminder(bill.visit());
    const auto gate = "PAGOS   /   PRÉ-VENDA 1   /   PORTA 1";
    inspect(betimui::settlementPanel(bill), cash, tickets ? gate : info.empty() ? amp : info);
    check(bill.balance() == cash && bill.choose(1) && bill.balance() == cash + receipt.payout(),
          "Duplicate fare");
    inspect(betimui::settlementPanel(bill, true), receipt.balance, tickets ? gate : info);
    check(!bill.choose(1) && bill.balance() == receipt.balance, "Duplicate payment");
    ++payments;
}

void travel(const History &table, Route city) {
    const auto booked = table.record({Id::Contract, int(city)});
    tour::departure::Controller c(booked);
    if (city == Route::Decline) {
        inspect(betimui::departurePanel(c, true, true), table.balance(), reminder(c.visit()));
        return;
    }
    const auto amp = city == Route::BeloHorizonte ? houseAmp : bandAmp;
    const auto cash = table.balance();
    const auto first = betimui::departurePanel(c);
    inspect(first, cash, amp);
    check((first.speech + first.continuation).find("ampli") != std::string::npos,
          "Loading dialogue lost amp");
    check(c.choose(0), "Departure confirmation");
    inspect(betimui::departurePanel(c), cash, amp);
    check(c.choose(1) && c.balance() == cash - career::booking::quote(city).travel, "Trip");
    inspect(betimui::departurePanel(c, true), c.balance(), amp);
    ++trips;
    if (city != Route::Divinopolis) {
        program(c.history(), city);
        return;
    }
    const festival::Session session(c.history());
    inspect(betimui::festivalPanel(session), c.balance(), amp);
    for (auto choice : {festival::Choice::HelpJo, festival::Choice::ExtraLia}) {
        if (!session.canChoose(choice))
            continue;
        inspect(betimui::festivalPanel(session, choice), c.balance(), amp);
        const auto done = session.choose(choice);
        inspect(betimui::festivalPanel(done, {}, true), c.balance(), amp);
        program(done.history(), city, done.record());
    }
}

void bench(const Plan &plan, const Visit &opening) {
    const auto original = recap::evidence(plan, opening);
    for (int parts = 0; parts <= (opening.owesJo() ? 0 : 3); ++parts) {
        auto saved = original;
        if (parts & 1)
            saved = saved.record({Id::Pedal});
        if (parts & 2)
            saved = saved.record({Id::Connector});
        auto c = tour::table::Controller::resume(plan, saved);
        const auto gear = reminder(c.visit());
        const auto cash = saved.balance();
        inspect(betimui::tablePanel(c), cash, gear);
        check(c.choose(0), "Open bench");
        inspect(betimui::tablePanel(c), cash, gear);
        check(c.choose(0), "Open guitar");
        inspect(betimui::tablePanel(c), cash, gear);
        for (int row : {0, 1}) {
            check(c.choose(row), "Open part");
            inspect(betimui::tablePanel(c), cash, gear);
            check(c.back(), "Return to guitar");
        }
        check(c.back() && c.choose(1) && c.choose(0), "Offer list");
        for (int row = 0; row < c.count(); ++row) {
            check(c.choose(row), "Proposal");
            const auto option = c.focus().value();
            inspect(betimui::tablePanel(c), cash,
                    option.terms.perPayer ? "SEM GARANTIA   /   SEM ADIANTAMENTO" : "SEM ADIANTAMENTO");
            check(c.back(), "Return to offers");
            travel(saved, *option.route);
        }
        travel(saved, Route::Decline);
        check(c.history().balance() == cash && std::ranges::equal(c.history().events(), saved.events()),
              "Preview mutated the bench");
    }
}

void arrival(const Plan &plan, Transport ride, Amp amp) {
    const Visit visit(plan.choose(ride));
    inspect(betimui::ampPanel(visit), visit.balance(),
            ride == Transport::Van ? "CAIXA DA BANDA EM BETIM" : "CAIXA GUARDADA COM BETO");
    const auto label = amp == Amp::Jo ? "AMPLIFICADOR DE JÔ" : bandAmp;
    const auto setup = visit.soundcheck(amp);
    inspect(betimui::panel(betimui::VisitSequence(visit, amp)), setup.balance(), label);
    for (auto slot : {Slot::Saturday, Slot::Sunday}) {
        const auto paid = setup.reply(Reply::RehearseWithLia).duel(Result::Won, slot).finishOpening();
        inspect(betimui::receiptPanel(paid), paid.balance(), label);
        for (auto exit : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio}) {
            const auto completed = paid.leave(exit);
            inspect(betimui::receiptPanel(completed), completed.balance(), label);
            bench(plan, completed);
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
        inspect(betimui::transportPanel(plan), Cents{plan.balance()} * 100, "TRANSPORTE A DEFINIR");
        arrival(plan, Transport::Van, Amp::Own);
        arrival(plan, Transport::LeaveWithBeto, Amp::Own);
        arrival(plan, Transport::LeaveWithBeto, Amp::Jo);
    }
    check(trips && payments && empty, "Missing stage");
    std::cout << trips << " trips, " << payments << " payments, " << empty << " unassigned stages, "
              << drawings << " layouts, " << checks << " checks, " << cache.size() << " labels. Gear "
              << ampWidth << "/440 px, balance " << balanceWidth << "/406 px, min font " << minFont
              << " px\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
