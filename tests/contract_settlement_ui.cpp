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

#include "../src/ui/contract_settlement.h"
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
using tour::settlement::Controller;
using tour::settlement::Page;
using Key = tour::settlement::Command;
using betimui::money;
using betimui::Panel;

Panel inspectVariant(const Controller &c, Page page, Key first, Key second, bool linked) {
    const auto events = c.history().events().size();
    const auto balance = c.visit().balance();
    const auto p = linked ? betimui::settlementPanel(c, true) : betimui::settlementPanel(c);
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
    return p;
}

Panel inspect(const Controller &c, Page page, Key first, Key second = Key::None) {
    const auto baseline = inspectVariant(c, page, first, second, false);
    const auto connected = inspectVariant(c, page, first, second, true);
    const bool next =
        page == Page::Paid && (c.route() == Route::BeloHorizonte || c.route() == Route::Divinopolis);
    for (int i = 0; i < baseline.count(); ++i) {
        const bool change = next && i == 0;
        if (change)
            check(baseline.count() == 1 && baseline.buttons[i].text == "SAIR DO ENSAIO",
                  "Default exit changed");
        check(connected.buttons[i].text == (change ? "SEGUIR PARA SABARÁ" : baseline.buttons[i].text) &&
                  connected.command(i) == baseline.command(i),
              "Unexpected route or command");
    }
    return baseline;
}

bool has(const std::string &text, std::string_view token) {
    return text.find(token) != std::string::npos;
}

using career::sete::Gate;
using career::sete::Kind;
using career::sete::Source;
using career::sete::Stub;
using tour::settlement::Outcome;
using tour::settlement::Proof;

void reject(auto attempt) {
    const auto drawnBefore = drawings;
    try {
        const auto panel = betimui::settlementPanel(attempt());
        (void)panel;
    } catch (const std::invalid_argument &) {
        check(drawings == drawnBefore, "Invalid proof reached draw");
        return;
    }
    throw std::runtime_error("Invalid proof reached receipt");
}

Gate gate(int count, int guests, std::optional<Source> desk = std::nullopt) {
    std::vector<Stub> tickets;
    for (int n = 0; n < count + guests; ++n)
        tickets.push_back({n + 1, desk.value_or(n % 2 ? Source::Door : Source::Advance),
                           n < count ? Kind::Paid : Kind::Courtesy});
    return Gate{}.batch(tickets);
}

void pay(const History &history, const Proof &proof, std::optional<Gate> tickets = {}) {
    const auto before = history.balance();
    const auto rows = history.events().size();
    Controller c(history, proof, tickets);
    const auto preview = inspect(c, Page::Review, Key::Back, Key::Confirm);
    const auto receipt = c.receipt();
    check(!c.visit().date()->receipt() && c.balance() == before && preview.title == "CONFERIR O ACERTO" &&
              preview.context.starts_with("Líquido a receber   " + money(receipt.payout())) &&
              preview.detail == "Caixa se confirmar   " + money(before + receipt.payout()),
          "Premature credit or deducted travel");
    check(preview.command(0) == betimui::Command::Back && preview.buttons[0].text == "VOLTAR" &&
              preview.buttons[1].text == "CONFIRMAR ACERTO    /    " + money(receipt.payout()),
          "Confirmation amount or order");
    if (tickets) {
        const auto t = tickets->tally();
        check(preview.place.starts_with("SETE LAGOAS") &&
                  preview.speech == "Pagantes   " + std::to_string(t.payers) + "    /    Cortesias   " +
                                        std::to_string(t.courtesies) &&
                  preview.amp == "PAGOS   /   PRÉ-VENDA " + std::to_string(t.advancePaid) + "   /   PORTA " +
                                     std::to_string(t.doorPaid),
              "Courtesy or issuing desk");
        check(preview.context.ends_with("R$ 2,50 por pagante") &&
                  preview.continuation.starts_with("Viagem já paga   R$ 80") &&
                  receipt.payout() == t.payers * 250 && receipt.result() == t.payers * 250 - 8000,
              "Free tickets or travel counted");
        if (t.payers == 0)
            check(preview.continuation.ends_with("−R$ 80"), "Loss");
        if (t.payers == 32)
            check(preview.continuation.ends_with("Resultado   R$ 0"), "Break-even");
        if (t.payers == 133)
            check(preview.continuation.ends_with("+R$ 252,50") &&
                      preview.buttons[1].text.ends_with("R$ 332,50"),
                  "Deposit confused with profit");
        if (t.payers == 200)
            check(preview.continuation.ends_with("+R$ 420"), "Capacity");
    } else if (c.route() == Route::BeloHorizonte)
        check(preview.place.starts_with("BELO HORIZONTE") && has(preview.speech, "R$ 280") &&
                  has(preview.speech, "Comissão de Dário   R$ 28") &&
                  has(preview.continuation, "por conta da casa") &&
                  preview.continuation.ends_with("+R$ 252") && receipt.payout() == 25200,
              "BH commission");
    else
        check(preview.place.starts_with("DIVINÓPOLIS") && has(preview.speech, "R$ 350") &&
                  has(preview.speech, "Sem comissão") &&
                  has(preview.continuation, "Viagem já paga   R$ 80") &&
                  preview.continuation.ends_with("+R$ 270") && receipt.payout() == 35000,
              "Festival guarantee");

    auto cancelled = c;
    check(cancelled.choose(preview.hit(96, 577)) && cancelled.balance() == before &&
              cancelled.history().events().size() == rows,
          "Back paid");
    inspect(cancelled, Page::Exit, Key::None);
    check(c.choose(preview.hit(96, 668)) && !c.choose(1), "Repeated confirmation");
    const auto paid = inspect(c, Page::Paid, Key::Done);
    check(paid.title == "ACERTO CONFIRMADO" && paid.buttons[0].text == "SAIR DO ENSAIO" &&
              paid.context.starts_with("Líquido registrado   " + money(receipt.payout())) &&
              paid.detail == "Caixa após o acerto   " + paid.cash &&
              paid.continuation == preview.continuation && paid.speech == preview.speech,
          "Wrong receipt");
    check(c.balance() == before + receipt.payout() && c.history().events().size() == rows + 1 &&
              c.visit().date()->receipt() == receipt,
          "Wrong event");
    const Controller restored(c.history(), proof, tickets);
    const auto again = inspect(restored, Page::Paid, Key::Done);
    check(again.cash == paid.cash && again.context == paid.context && again.detail == paid.detail,
          "Receipt changed on reopen");
    auto exited = c;
    check(exited.back() && exited.page() == Page::Exit && exited.balance() == restored.balance() &&
              exited.visit().date()->receipt() == receipt,
          "Back changed settlement");
    check(c.choose(0) && c.balance() == restored.balance(), "Leaving changed cash");
    inspect(c, Page::Exit, Key::None);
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
        const auto done = Outcome::Completed;
        for (auto choice : {festival::Choice::HelpJo, festival::Choice::ExtraLia}) {
            const auto session = festival::Session(festivalTrip).choose(choice);
            pay(session.history(), Proof(session.history(), done, session.record()));
        }
        pay(manager, Proof(manager, done));
        for (int n = 0; n <= 200; ++n)
            pay(sete, Proof(sete, done), gate(n, 200 - n));
        pay(sete, Proof(sete, done), Gate{});
        for (auto desk : {Source::Door, Source::Advance})
            pay(sete, Proof(sete, done), gate(200, 0, desk));
        for (auto outcome : {Outcome::Failed, Outcome::Abandoned, Outcome::Practice})
            reject([&] { return Controller(manager, Proof(manager, outcome)); });
        reject([&] { return Controller(signedDate, Proof(signedDate, done), Gate{}); });
        reject([&] { return Controller(manager, Proof(sete, done)); });
        reject([&] { return Controller(manager, Proof(manager, done), Gate{}); });
        reject([&] { return Controller(sete, Proof(sete, done)); });
        const Proof proof(sete, done);
        pay(sete, proof, gate(132, 12));
        reject([&] { return Controller(sete, proof, gate(132, 13)); });
        std::cout << "Contract settlement UI OK: " << drawings << " layouts, " << cache.size() << " metrics, "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}