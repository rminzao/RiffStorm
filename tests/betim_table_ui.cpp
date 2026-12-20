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
using career::booking::Referral;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using tour::table::Controller;
using tour::table::Page;
using Key = tour::table::Command;
using betimui::money;
using betimui::Panel;

Panel inspect(const Controller &c, Page page, Key first, Key second = Key::None) {
    const auto events = c.history().events().size();
    const auto balance = c.visit().balance();
    const auto p = betimui::tablePanel(c);
    const int count = first == Key::None ? 0 : second == Key::None ? 1 : 2;
    check(c.page() == page && c.count() == count && p.count() == count, "Menu shape");
    check(c.command(0) == first && c.command(1) == second, "Controller order");
    if (!count) {
        labels.clear();
        betimui::draw(p, 0);
        check(labels.empty() && !p.visible && p.hit(125, 590) == Panel::noHit, "Visible exit");
        return p;
    }
    check(p.visible && p.cash == money(balance) && p.notice.find("carreira salva") != std::string::npos,
          "Stale cash or warning");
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
    check(c.visit().balance() == balance && c.history().events().size() == events,
          "Drawing modified history");
    return p;
}

void terms(const Panel &p, Route route) {
    auto contains = [](const std::string &text, const char *phrase) {
        return text.find(phrase) != std::string::npos;
    };
    check(contains(p.amp, "SEM ADIANTAMENTO"), "Payment timing");
    if (route == Route::SeteLagoas) {
        check(contains(p.context, "R$ 80") && contains(p.context, "R$ 2,50 por pagante") &&
                  contains(p.context, "Até 200"),
              "Ticket terms");
        check(contains(p.detail, "−R$ 80") && contains(p.detail, "R$ 420") &&
                  contains(p.detail, "32 pagantes"),
              "Admission risk or break-even");
    } else if (route == Route::Divinopolis)
        check(contains(p.context, "R$ 350") && contains(p.context, "R$ 80") && contains(p.detail, "R$ 270"),
              "Festival net");
    else
        check(contains(p.context, "R$ 280") && contains(p.context, "R$ 28") && contains(p.context, "R$ 0") &&
                  contains(p.detail, "R$ 252"),
              "One-night commission");
}

void simulate(Controller &c, const Panel &offer) {
    const auto history = c.history();
    check(offer.buttons[0].text.starts_with("REVISAR") && offer.buttons[1].text == "SIMULAR A BILHETERIA",
          "Review or preview order");
    check(c.choose(offer.hit(96, 668)), "Enter simulation");
    const auto floor = inspect(c, Page::Simulation, Key::Back);
    check(floor.role.starts_with("SIMULAÇÃO") && floor.continuation.starts_with("Prejuízo   −R$ 80") &&
              floor.buttons[0].text == "VOLTAR À PROPOSTA" && !c.choose(1),
          "Simulation guessed sales or offered a contract");
    check(c.simulation().set(32) &&
              inspect(c, Page::Simulation, Key::Back).continuation.starts_with("Equilíbrio   R$ 0"),
          "Break-even");
    check(c.simulation().set(133), "Hypothetical tickets");
    const auto ahead = inspect(c, Page::Simulation, Key::Back);
    check(ahead.continuation.starts_with("Lucro   +R$ 252,50") && ahead.context.ends_with("+R$ 0,50") &&
              ahead.context.starts_with(c.visit().canChoose(Route::BeloHorizonte) ? "Proposta de BH"
                                                                                  : "BH só como referência"),
          "Risk or benchmark");
    check(c.choose(ahead.hit(96, 577)), "Back to offer");
    const auto same = inspect(c, Page::Offer, Key::Review, Key::Simulate);
    check(same.title == offer.title && same.context == offer.context && same.detail == offer.detail,
          "Projection replaced contract terms");
    check(c.choose(1) && c.simulation().projection().payers == 0 && c.back() && c.page() == Page::Offer &&
              !c.visit().date() && std::ranges::equal(c.history().events(), history.events()) &&
              c.visit().balance() == history.balance(),
          "Simulation changed history");
}

void sign(Controller c, int row, Route route) {
    const auto before = c.visit().balance();
    check(c.choose(row), "Proposal");
    const auto offer =
        inspect(c, Page::Offer, Key::Review, route == Route::SeteLagoas ? Key::Simulate : Key::None);
    terms(offer, route);
    if (route == Route::SeteLagoas) {
        check(offer.amp.starts_with("SEM GARANTIA"), "Guarantee invented");
        simulate(c, offer);
    }
    check(c.choose(0), "Review");
    const auto review = inspect(c, Page::Confirm, Key::Back, Key::Sign);
    terms(review, route);
    check(review.buttons[0].text == "VOLTAR" && review.buttons[1].text.ends_with(offer.title),
          "Signature order or city");
    check(c.choose(0) && !c.visit().date() && c.page() == Page::Offer, "Cancel signed the date");
    check(c.choose(0) && c.choose(1), "Sign");
    const auto closed = inspect(c, Page::Closed, Key::Done);
    terms(closed, route);
    check(c.visit().balance() == before && c.board().selected == route && !c.visit().date()->departed() &&
              !c.visit().date()->receipt(),
          "Premature trip or payment");
    check(c.choose(0), "Exit receipt");
    inspect(c, Page::Exit, Key::None);
}

void offers(Controller c, bool refused) {
    const auto ref = c.visit().referral();
    const auto local = ref == Referral::Jo     ? Key::Divinopolis
                       : ref == Referral::Beto ? Key::SeteLagoas
                                               : Key::None;
    const bool referred = local != Key::None;
    const auto p = inspect(c, Page::Offers, referred ? local : Key::BeloHorizonte,
                           referred && !refused ? Key::BeloHorizonte : Key::None);
    if (referred) {
        check(p.buttons[0].text.starts_with(local == Key::Divinopolis ? "DIVINÓPOLIS" : "SETE LAGOAS"),
              "Local contact first");
        sign(c, 0, local == Key::Divinopolis ? Route::Divinopolis : Route::SeteLagoas);
    }
    if (!refused) {
        check(p.buttons[referred ? 1 : 0].text.starts_with("BELO HORIZONTE"), "Dario location");
        sign(c, referred ? 1 : 0, Route::BeloHorizonte);
    }
}

void decline(Controller c) {
    const auto before = c.visit();
    const auto p = inspect(c, Page::RefuseAll, Key::Back, Key::DeclineAll);
    check(p.buttons[1].text.find("RECUSAR TUDO") != std::string::npos && c.choose(1), "Decline confirmation");
    const auto closed = inspect(c, Page::Closed, Key::Done);
    check(closed.context.starts_with("Sem viagem") && c.visit().balance() == before.balance() &&
              before.owesJo() == c.visit().owesJo() && c.board().selected == Route::Decline,
          "Decline changed debt or balance");
}

void shop(Controller &c) {
    const bool debt = c.visit().owesJo();
    const auto receipt = inspect(c, Page::Receipt, Key::Bench, Key::Pool);
    check(receipt.buttons[0].text.find("BANCADA") != std::string::npos &&
              receipt.buttons[1].text.find("MESA") != std::string::npos,
          "Receipt order");
    const auto arrival = career::booking::Cents{c.opening().journey().balance()} * 100;
    const auto fee = c.opening().balance() - arrival;
    career::booking::Cents spent = 0;
    check(receipt.role == betimui::route::openingTime(c.opening()) + " / Caixa ao chegar " + money(arrival) &&
              receipt.speech.starts_with("Cachê pago   " + money(fee)),
          "Receipt lost arrival cash or opening fee");
    auto verify = [&](const Controller &desk) {
        const auto p = inspect(desk, Page::Receipt, Key::Bench, Key::Pool);
        check(p.role == receipt.role + (spent ? " / Peças −" + money(spent) : "") &&
                  p.cash == money(arrival + fee - spent),
              "Wrong workshop total or live cash");
        check(p.speech == receipt.speech && p.continuation == receipt.continuation &&
                  p.context == receipt.context && p.detail == receipt.detail,
              "Return replaced the fee, promise, contact or farewell");
    };
    check(c.choose(0), "Go to bench");
    const auto bench = inspect(c, Page::Bench, Key::Guitar, Key::Pool);
    check(bench.context.starts_with(debt ? "Bancada fechada" : "Bancada liberada"), "Wrong favor");
    check(c.choose(0), "Open workshop");
    for (int row = 0; row < 2; ++row) {
        const auto gear = inspect(c, Page::Guitar, Key::Pedal, Key::Connector);
        check(gear.buttons[0].text.starts_with("PEDAL") && gear.buttons[1].text.starts_with("CONECTOR"),
              "Gear order");
        const auto page = row ? Page::Connector : Page::Pedal;
        check(c.choose(row), "Part");
        const auto item = c.focus().value();
        const auto before = c.visit().balance();
        const auto p = inspect(c, page, Key::Back, item.available() ? Key::Buy : Key::None);
        if (item.available()) {
            check(p.context.ends_with(money(item.cost)) &&
                      p.detail.find(money(before - item.cost)) != std::string::npos &&
                      p.buttons[1].text.ends_with(money(item.cost)),
                  "Price before purchase");
            auto cancelled = c;
            check(cancelled.choose(0) && cancelled.back() && cancelled.back() &&
                      cancelled.history().events().size() == c.history().events().size(),
                  "Cancelling a purchase changed the history");
            verify(cancelled);
            check(c.choose(1) && c.visit().balance() == before - item.cost, "Charge on confirmation");
            spent += item.cost;
            inspect(c, page, Key::Back);
        } else
            check(p.context.starts_with(item.block == workshop::Block::Favor ? "Falta ajudar" : "Vença Jô"),
                  "Missing reason");
        check(!c.choose(1) && c.choose(0), "Second purchase or back");
    }
    check(c.back() && c.back(), "Back to receipt");
    verify(c);
}

void path(const Plan &plan, Reply reply, Result result, Slot slot, bool loan, bool radio) {
    const auto trip =
        plan.choose(loan ? career::itinerary::Transport::LeaveWithBeto : career::itinerary::Transport::Van);
    const auto visit = Visit(trip)
                           .soundcheck(loan ? Amp::Jo : Amp::Own)
                           .reply(reply)
                           .duel(result, slot)
                           .finishOpening()
                           .leave(radio  ? Exit::Radio
                                  : loan ? Exit::LoadGear
                                         : Exit::SkipRadio);
    Controller c(plan, visit);
    shop(c);
    check(c.choose(1), "Pool table");
    const auto pool = inspect(c, Page::Pool, Key::Offers, Key::Refusals);
    if (visit.liaWantsWrittenDeal())
        check(pool.detail.find("sozinho") != std::string::npos, "Broken promise");
    if (visit.ninaTrustDelta() > 0)
        check(pool.context.find("cumpriu") != std::string::npos, "Kept promise");
    auto all = c;
    check(all.choose(0), "Available offers");
    offers(all, false);
    check(c.choose(1), "Refusals");
    const auto options = inspect(c, Page::Refusals, Key::RefuseDario, Key::RefuseAll);
    check(options.buttons[0].text.find("SÓ O DÁRIO") != std::string::npos &&
              options.buttons[1].text.find("CONTAGEM") != std::string::npos,
          "Refusal order");
    auto declineAll = c;
    check(declineAll.choose(1), "Return booklet");
    decline(declineAll);
    check(c.choose(0), "Decline manager only");
    inspect(c, Page::RefuseDario, Key::Back, Key::DeclineDario);
    check(c.choose(1), "Decline manager");
    const bool referred = visit.referral() != Referral::None;
    inspect(c, Page::RefusedDario, referred ? Key::Offers : Key::RefuseAll);
    check(c.choose(0), "Follow referral");
    if (referred)
        offers(c, true);
    else
        decline(c);
    check(c.back() && c.back(), "Back to pool");
    if (referred) {
        check(c.choose(1), "Remaining refusal");
        inspect(c, Page::Refusals, Key::RefuseAll);
    } else
        inspect(c, Page::Pool, Key::RefuseAll);
}
} // namespace

int main() {
    try {
        constexpr std::array<Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        constexpr std::array<Record, 3> second{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        const Plan a(first), b(second);
        path(a, Reply::PromiseSaturday, Result::Won, Slot::Sunday, false, false);
        path(b, Reply::RehearseWithLia, Result::Won, Slot::Saturday, true, true);
        path(a, Reply::PromiseSaturday, Result::Won, Slot::Saturday, true, false);
        path(b, Reply::PromiseSaturday, Result::Lost, Slot::Sunday, false, true);
        path(b, Reply::RehearseWithLia, Result::Lost, Slot::Sunday, true, true);
        path(a, Reply::RehearseWithLia, Result::Won, Slot::Sunday, true, true);
        std::cout << "Betim table UI OK: " << drawings << " panels, " << cache.size() << " labels, " << checks
                  << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
