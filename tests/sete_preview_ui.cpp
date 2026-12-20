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
    check(h == 76 && ((y == 577 && x == 96 && w == 758 && active) ||
                      (y == 668 && x >= 96 && x + w <= 854 && !active)),
          "Button geometry");
    txt(s, x + w / 2, y + h / 2, size, white, true, w - 12);
    check(labels.back().h < h, "Button height");
    if (active)
        selectedY = y;
}
} // namespace

#include "../src/ui/sete_preview.h"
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
using betimui::seteAdjustmentAt;
using tour::sete::Preview;

bool has(const std::string &s, const std::string &term) {
    return s.find(term) != std::string::npos;
}

void clickTargets(Preview test) {
    const auto p = betimui::setePreviewPanel(test);
    check(p.count() == 1 && p.move(0, -1) == 0 && p.move(0, 1) == 0 &&
              p.command(0) == betimui::Command::Back && p.buttons[0].text == "VOLTAR À PROPOSTA",
          "Unexpected sale action");
    check(p.hit(96, 577) == 0 && p.hit(853, 652) == 0 && p.hit(95, 773) == Panel::back &&
              !seteAdjustmentAt(96, 577) && !seteAdjustmentAt(95, 773),
          "Footer or return covered");
    for (auto [x, w, code] :
         std::array<std::array<int, 3>, 4>{{{96, 184, -2}, {288, 183, -1}, {479, 183, 1}, {670, 184, 2}}}) {
        check(p.hit(x, 668) == Panel::noHit && seteAdjustmentAt(x, 668) == code &&
                  seteAdjustmentAt(x + w - 1, 743) == code,
              "Adjustment mapping");
        check(!seteAdjustmentAt(x - 1, 668) && !seteAdjustmentAt(x + w, 743) && !seteAdjustmentAt(x, 667) &&
                  !seteAdjustmentAt(x, 744),
              "Adjacent click leaked");
    }
    auto click = [&](int x) {
        const int code = seteAdjustmentAt(x, 694);
        return code == 2 || code == -2 ? test.jump(code / 2) : test.adjust(code);
    };
    check(!click(100) && !click(300) && click(500) && test.projection().payers == 1 && click(300),
          "Single steps at zero");
    for (int n : {32, 132, 133, 200})
        check(click(680) && test.projection().payers == n, "Next landmark");
    check(!click(680) && !click(500) && click(100) && test.projection().payers == 133,
          "Capacity or previous landmark");
}

void draw(const Panel &p) {
    for (bool controller : {false, true}) {
        labels.clear();
        selectedY = -1;
        pad = controller;
        betimui::draw(p, 0, controller ? 2 : 0);
        betimui::drawSeteAdjustments();
        ++drawings;
        check(selectedY == 577 && labels.at(2).text == p.title && labels.at(3).text == p.role,
              "Selection or heading");
        std::size_t line = 4;
        for (const auto *field : {&p.speech, &p.continuation, &p.context, &p.detail, &p.notice})
            check(labels.at(line++).text == *field, "Missing simulation line");
        check(has(labels.at(labels.size() - 5).text, controller ? "X para" : "Enter para"), "Input hint");
        check(labels.at(labels.size() - 4).text == "MARCO ANTERIOR" &&
                  labels.at(labels.size() - 3).text == "−1 PAGANTE" &&
                  labels.at(labels.size() - 2).text == "+1 PAGANTE" && labels.back().text == "PRÓXIMO MARCO",
              "Wrong mouse order");
    }
}
void simulate(const History &history, int before, int guitar, bool available) {
    auto preview = Preview::open(history).value();
    check(before == history.balance() && available == preview.projection().bhAvailable,
          "Wrong starting balance or manager");
    clickTargets(preview);
    for (int payers = 0; payers <= 200; ++payers) {
        check(preview.set(payers), "Preview value out of range");
        const auto q = preview.projection();
        const auto p = betimui::setePreviewPanel(preview);
        check(p.visible && p.cash == money(before) &&
                  p.guitar.starts_with(guitar == 2 ? "Guitarra 02" : "Guitarra 01"),
              "Band card changed");
        check(has(p.role, "SIMULAÇÃO") &&
                  has(p.role, std::to_string(payers) + " de 200 pagantes hipotéticos") &&
                  has(p.notice, "Sem venda real") && has(p.notice, "carreira salva"),
              "Actual sales implied");
        check(has(p.detail, "Esq./dir.") && has(p.detail, "±1") && has(p.detail, "Cima/baixo") &&
                  has(p.detail, "marcos"),
              "Navigation");
        check(has(p.speech, "Viagem   −R$ 80") && has(p.speech, money(q.payout)) && has(p.amp, "R$ 2,50") &&
                  has(p.amp, "32"),
              "Travel or share");
        check(has(p.continuation, "Caixa projetado   " + money(q.balance)) &&
                  has(p.context, available ? "Proposta de BH" : "BH só como referência") &&
                  has(p.context, "R$ 252"),
              "Cash or reference");
        if (payers == 0)
            check(has(p.continuation, "Prejuízo   −R$ 80") && has(p.context, "−R$ 332"), "Zero admission");
        if (payers == 31)
            check(has(p.continuation, "−R$ 2,50"), "Negative cents");
        if (payers == 32)
            check(has(p.continuation, "Equilíbrio   R$ 0") && q.balance == before, "Break-even");
        if (payers == 132)
            check(has(p.continuation, "Lucro   +R$ 250") && p.context.ends_with("−R$ 2"), "Just below BH");
        if (payers == 133)
            check(has(p.continuation, "Lucro   +R$ 252,50") && p.context.ends_with("+R$ 0,50"),
                  "First advantage over BH");
        if (payers == 200)
            check(has(p.continuation, "Lucro   +R$ 420") && p.context.ends_with("+R$ 168"), "Capacity");
        draw(p);
        check(preview.projection() == q && !preview.visit().date() && preview.visit().balance() == before,
              "Draw committed a date or payment");
    }
}

void scenario(bool high, bool upgraded, int before) {
    const auto choice = high ? career::Choice::Rehearse : career::Choice::Promote;
    std::vector<Record> records{{Decision, int(choice)}, {Garage, high ? 100 : upgraded ? 25 : 0}};
    if (upgraded)
        records.push_back({Upgrade, 150});
    records.push_back({Club, high ? 100 : 0});
    const Plan plan(records);
    const auto opening = Visit(plan.choose(high ? Transport::LeaveWithBeto : Transport::Van))
                             .soundcheck(high ? Amp::Jo : Amp::Own)
                             .reply(Reply::RehearseWithLia)
                             .duel(Result::Won, Slot::Saturday)
                             .finishOpening()
                             .leave(Exit::Radio);
    auto table = recap::evidence(plan, opening);
    if (!high)
        table = table.record({Id::Pedal}).record({Id::Connector});
    simulate(table, before, upgraded ? 2 : 1, true);
    simulate(table.record({Id::DeclineDario}), before, upgraded ? 2 : 1, false);
    check(!Preview::open(table.record({Id::Contract, int(Route::SeteLagoas)})), "Preview after signature");
}
} // namespace

int main() {
    try {
        // Legitimate v1 extremes, followed by Saturday and either both
        // workshop purchases and the van, or neither expense.
        scenario(false, false, 56100);
        scenario(false, true, 54200);
        scenario(true, false, 108500);
        scenario(true, true, 103500);
        std::cout << "Sete preview UI OK: " << drawings << " layouts, " << cache.size() << " metrics, "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}