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

#include "../src/ui/betim_departure.h"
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
using tour::departure::Controller;
using tour::departure::Page;
using Key = tour::departure::Command;
using betimui::money;
using betimui::Panel;

void inspectVariant(const Controller &c, Page page, Key first, Key second, const Panel &p) {
    const auto events = c.history().events().size();
    const auto balance = c.visit().balance();
    const int count = first == Key::None ? 0 : second == Key::None ? 1 : 2;
    check(c.page() == page && c.count() == count && p.count() == count, "Menu shape");
    check(c.command(0) == first && c.command(1) == second, "Controller order");
    if (!count) {
        labels.clear();
        betimui::draw(p, 0);
        check(labels.empty() && !p.visible && p.hit(125, 590) == Panel::noHit, "Visible exit");
        return;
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
    check(c.visit().balance() == balance && c.history().events().size() == events,
          "Drawing modified history");
}

bool sameBounds(const betimui::Rect &a, const betimui::Rect &b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

Panel inspect(const Controller &c, Page page, Key first, Key second = Key::None) {
    const auto baseline = betimui::departurePanel(c);
    const bool next = page == Page::Arrived && c.route() == Route::BeloHorizonte;
    const bool home = page == Page::Declined && c.route() == Route::Decline;
    const bool pending = page == Page::Arrived && c.route() == Route::SeteLagoas;
    check((baseline.title == "PORTARIA PENDENTE") == pending, "Pending status outside the gate");
    if (pending) {
        const auto v = c.visit();
        check(c.terms().capacity == 200 && baseline.role == "NINA   /   LIMITE DE " +
                                                                std::to_string(c.terms().capacity) +
                                                                "   /   PÚBLICO A CONFERIR",
              "Capacity was shown as a measured audience");
        check(baseline.speech.find("Asfalto com o solo inteiro") != std::string::npos &&
                  baseline.speech.find("porteiro") != std::string::npos &&
                  baseline.continuation == "Antecipada e porta, cada canhoto uma vez só.”",
              "Missing solo or counting rules");
        check(baseline.context == "Viagem paga   " + money(c.terms().travel) +
                                      "   /   Cortesia ocupa vaga e não rende." &&
                  baseline.notice == "Voltar encerra o ensaio. A carreira salva não muda.",
              "Unknown gate turned into sales or a second trip");
        check(baseline.detail == (v.owesJo() ? "Ainda falta ajudar Jô em Sabará."
                                  : v.exitChoice() == Exit::LoadGear
                                      ? "A banda já ajudou Jô em Betim."
                                      : "O acerto depende dos ingressos pagos."),
              "Gate hid the favor or invented an audience");
        check(baseline.amp == "AMPLIFICADOR DA BANDA" && !v.date()->receipt() && baseline.count() == 1 &&
                  baseline.buttons[0].text == "SAIR DO ENSAIO",
              "Unverified gate enabled a show");
    } else if (page == Page::Arrived) {
        check(baseline.title == (next ? "NA COXIA" : "NO FESTIVAL") &&
                  baseline.notice == "Este ensaio não altera a carreira salva.",
              "Gate wording leaked to another city");
    }
    if (next || home)
        check(baseline.count() == 1 && baseline.buttons[0].text == "SAIR DO ENSAIO", "Default exit changed");
    for (bool linked : {false, true})
        for (bool tapeReady : {false, true}) {
            const auto p = betimui::departurePanel(c, linked, tapeReady);
            inspectVariant(c, page, first, second, p);
            check(p.visible == baseline.visible && p.count() == baseline.count() &&
                      sameBounds(p.backArea, baseline.backArea) && p.place == baseline.place &&
                      p.title == baseline.title && p.role == baseline.role && p.speech == baseline.speech &&
                      p.continuation == baseline.continuation && p.context == baseline.context &&
                      p.detail == baseline.detail && p.notice == baseline.notice && p.cash == baseline.cash &&
                      p.stats == baseline.stats && p.guitar == baseline.guitar && p.amp == baseline.amp,
                  "Departure card changed");
            for (std::size_t i = 0; i < p.buttons.size(); ++i) {
                const auto &before = baseline.buttons[i], &after = p.buttons[i];
                const auto expected = i == 0 && linked && next      ? "CONFERIR REPERTÓRIO"
                                      : i == 0 && tapeReady && home ? "ENSAIAR A FITA"
                                                                    : before.text;
                check(after.text == expected && after.action == before.action &&
                          sameBounds(after.bounds, before.bounds),
                      "Unexpected label, command or button geometry");
            }
        }
    return baseline;
}

bool has(const std::string &text, std::string_view token) {
    return text.find(token) != std::string::npos;
}

void checkTrip(const History &before, Route route, int ready, int after) {
    Controller c(before.record({Id::Contract, int(route)}));
    const auto signedSize = c.history().events().size();
    check(c.balance() == ready && c.afterTravel() == after, "Signing or projecting prepaid the band");
    const auto v = c.visit();
    if (route == Route::Decline) {
        const auto garage = inspect(c, Page::Declined, Key::Done);
        check(has(garage.place, "CONTAGEM") && has(garage.title, "GARAGEM") &&
                  has(garage.continuation, "Sabará"),
              "Tape route");
        check(has(garage.context, "Sem viagem") && has(garage.context, "não conta como show"),
              "Tape is not a show");
        check(has(garage.detail, "por escrito") == v.liaWantsWrittenDeal() &&
                  has(garage.detail, "Jô") ==
                      (v.owesJo() || v.ninaTrustDelta() > 0 || v.exitChoice() == Exit::LoadGear),
              "Garage consequences");
        const auto enabled = betimui::departurePanel(c, true, true);
        auto dismissed = c;
        check(enabled.hit(95, 773) == Panel::back && dismissed.back() && dismissed.balance() == ready &&
                  dismissed.history().events().size() == signedSize,
              "Back from the garage");
        inspect(dismissed, Page::Exit, Key::None);
        check(c.choose(enabled.hit(96, 577)) && c.history().events().size() == signedSize &&
                  c.balance() == ready,
              "Paid on refusal");
        inspect(c, Page::Exit, Key::None);
        return;
    }
    const auto city = route == Route::Divinopolis  ? "DIVINÓPOLIS"
                      : route == Route::SeteLagoas ? "SETE LAGOAS"
                                                   : "BELO HORIZONTE";
    const auto price = money(ready - after);
    const auto preview = inspect(c, Page::Preview, Key::Review);
    check(has(preview.title, city) && has(preview.place, "CONTAGEM") && has(preview.buttons[0].text, price),
          "Destination or price");
    if (v.owesJo())
        check(has(preview.detail, route == Route::Divinopolis ? "Lia" : "Sabará"),
              "Missing loan consequences");
    else if (v.hasPedal() || v.hasConnector())
        check(has(preview.context, v.hasPedal() ? "pedal" : "fita vermelha"), "Missing gear");
    check(c.choose(0), "Review");
    const auto review = inspect(c, Page::Confirm, Key::Back, Key::Depart);
    check(review.buttons[0].text == "VOLTAR" && review.command(0) == betimui::Command::Back &&
              has(review.buttons[1].text, city) && has(review.buttons[1].text, price),
          "Confirmation order");
    check(has(review.context, price) && has(review.context, money(after)) && review.cash == money(ready),
          "Projection and cash");
    check(c.choose(0) && c.page() == Page::Preview && c.balance() == ready &&
              c.history().events().size() == signedSize,
          "Back charged fare");
    inspect(c, Page::Preview, Key::Review);
    check(c.choose(0) && c.choose(review.hit(96, 668)), "Confirm departure by click");
    const auto arrived = inspect(c, Page::Arrived, Key::Done);
    check(has(arrived.place, city) && has(arrived.context, price) &&
              has(arrived.amp, route == Route::BeloHorizonte ? "CASA" : "BANDA"),
          "Arrival, cost or amp");
    check(arrived.buttons[0].text ==
              (route == Route::Divinopolis ? "IR À PASSAGEM DE SOM" : "SAIR DO ENSAIO"),
          "Default arrival action");
    check(has(arrived.detail, "por escrito") == v.liaWantsWrittenDeal(), "Promise erased");
    check(arrived.cash == money(after) && c.balance() == after &&
              c.history().events().size() == signedSize + 1 && !c.visit().date()->receipt(),
          "Premature receipt");
    auto cancelled = c;
    check(cancelled.back() && cancelled.page() == Page::Exit && cancelled.balance() == after &&
              !cancelled.visit().date()->receipt(),
          "Back changed the arrival");
    const auto resumed = inspect(Controller(c.history()), Page::Arrived, Key::Done);
    check(resumed.cash == arrived.cash && resumed.speech == arrived.speech, "Resuming changed cash or scene");
    check(c.choose(0) && c.balance() == after && !c.visit().date()->receipt(), "Leaving paid a fee");
    inspect(c, Page::Exit, Key::None);
}

// All Sete arrival variants that affect the card. No Gate or Settlement:
// the controller still has no evidence, including for an empty house.
int gateVariants(const Plan &plan) {
    int cases = 0;
    for (auto ride : {Transport::Van, Transport::LeaveWithBeto}) {
        const auto trip = plan.choose(ride);
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (amp == Amp::Jo && !trip.transport()->loanOffered())
                continue;
            const auto saturday = Visit(trip)
                                      .soundcheck(amp)
                                      .reply(Reply::RehearseWithLia)
                                      .duel(Result::Won, Slot::Saturday)
                                      .finishOpening();
            for (auto reason : {Exit::Radio, amp == Amp::Jo ? Exit::LoadGear : Exit::SkipRadio}) {
                const auto visit = saturday.leave(reason);
                for (int parts = 0; parts < (visit.benchOpen() ? 4 : 1); ++parts) {
                    auto items = recap::evidence(plan, visit);
                    if (parts & 1)
                        items = items.record({Id::Pedal});
                    if (parts & 2)
                        items = items.record({Id::Connector});
                    for (bool declinedManager : {false, true}) {
                        const auto source = declinedManager ? items.record({Id::DeclineDario}) : items;
                        const auto tripLog =
                            source.record({Id::Contract, int(Route::SeteLagoas)}).record({Id::Depart});
                        Controller c(tripLog);
                        const auto p = inspect(c, Page::Arrived, Key::Done);
                        check(p.cash == money(source.balance() - c.terms().travel) &&
                                  std::ranges::equal(c.history().events(), tripLog.events()),
                              "Displaying a pending gate changed the journey");
                        ++cases;
                    }
                }
            }
        }
    }
    return cases;
}
} // namespace

int main() {
    try {
        constexpr std::array<Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        constexpr std::array<Record, 3> second{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        const Plan a(first), b(second);
        const auto van = Visit(a.choose(Transport::Van)).soundcheck(Amp::Own);
        const auto open = van.reply(Reply::PromiseSaturday)
                              .duel(Result::Won, Slot::Sunday)
                              .finishOpening()
                              .leave(Exit::SkipRadio);
        const auto win = recap::evidence(a, open);
        const auto pedal = win.record({Id::Pedal});
        checkTrip(pedal, Route::Divinopolis, 69900, 61900);
        checkTrip(win.record({Id::Connector}), Route::BeloHorizonte, 76400, 76400);
        checkTrip(pedal.record({Id::Connector}), Route::Divinopolis, 67400, 59400);
        checkTrip(win, Route::Divinopolis, 78900, 70900);
        const auto plain = van.reply(Reply::RehearseWithLia)
                               .duel(Result::Won, Slot::Sunday)
                               .finishOpening()
                               .leave(Exit::Radio);
        checkTrip(recap::evidence(a, plain), Route::Divinopolis, 78900, 70900);
        checkTrip(recap::evidence(a, plain), Route::Decline, 78900, 78900);
        const auto jo = Visit(b.choose(Transport::LeaveWithBeto)).soundcheck(Amp::Jo);
        const auto sat = jo.reply(Reply::RehearseWithLia).duel(Result::Won, Slot::Saturday).finishOpening();
        checkTrip(recap::evidence(b, sat.leave(Exit::Radio)), Route::SeteLagoas, 102000, 94000);
        checkTrip(recap::evidence(b, sat.leave(Exit::LoadGear)), Route::SeteLagoas, 102000, 94000);
        checkTrip(recap::evidence(b, sat.leave(Exit::LoadGear)).record({Id::Connector}), Route::SeteLagoas,
                  99500, 91500);
        const auto promise = jo.reply(Reply::PromiseSaturday);
        const auto broken =
            recap::evidence(b, promise.duel(Result::Won, Slot::Saturday).finishOpening().leave(Exit::Radio));
        checkTrip(broken, Route::BeloHorizonte, 102000, 102000);
        checkTrip(broken, Route::Decline, 102000, 102000);
        const auto honored =
            recap::evidence(b, promise.duel(Result::Won, Slot::Sunday).finishOpening().leave(Exit::Radio));
        checkTrip(honored, Route::Divinopolis, 88000, 80000);
        const auto lost = van.reply(Reply::PromiseSaturday)
                              .duel(Result::Lost, Slot::Sunday)
                              .finishOpening()
                              .leave(Exit::Radio);
        checkTrip(recap::evidence(a, lost), Route::BeloHorizonte, 78900, 78900);
        const int arrivals = gateVariants(a) + gateVariants(b);
        check(arrivals == 84, "Missing gate branches");
        std::cout << arrivals << " pending gate variants, ";
        const auto label = measure("ENSAIAR A FITA", 31, true);
        std::cout << "Garage label " << label.w << "x" << label.h << " px, ";
        std::cout << "Betim departure UI OK: " << drawings << " layouts, " << cache.size() << " metrics, "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}