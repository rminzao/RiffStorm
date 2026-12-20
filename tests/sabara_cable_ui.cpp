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
int cableViewportWidth = 1600, titleWidth = 0, bodyWidth = 0, buttonWidth = 0, minFont = 100;
int px(int coord) {
    return (coord * cableViewportWidth + 800) / 1600;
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
    if (size == 76)
        titleWidth = std::max(titleWidth, measured.w);
    if (size == 24)
        bodyWidth = std::max(bodyWidth, measured.w);
    if (size == 31)
        buttonWidth = std::max(buttonWidth, measured.w);
    minFont = std::min(minFont, px(size));
    const int left = x - (centered ? measured.w / 2 : 0), top = y - measured.h / 2;
    x = px(left);
    y = px(top);
    const int w = px(left + measured.w) - x, h = px(top + measured.h) - y;
    check(minFont >= 14 && x >= 0 && y >= 0 && x + w <= cableViewportWidth && y + h <= px(900),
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

#include "../src/ui/sabara_cable.h"
#include "../src/career/betim_recap.h"
#include "../src/career/betim_workshop.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using betimui::Panel;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using events::Id;
using tour::sabara::cable::Choice;
using tour::sabara::cable::Menu;
using tour::sabara::cable::Page;
using workshop::Action;

int cases = 0, hidden = 0;
Panel inspect(const Menu &m, Page expected, int count) {
    const auto history = m.history();
    const auto prior = m.choice();
    const auto pending = m.review();
    const auto card = betimui::sabaraCablePanel(m);
    check(m.page() == expected && m.count() == count && card.count() == count &&
              card.visible == bool(count) && m.finished() == !count,
          "Unexpected menu state");
    for (int screen : {1600, 1280})
        for (bool controller : {false, true})
            for (int row = 0; row < 2; ++row) {
                cableViewportWidth = screen;
                pad = controller;
                selectedY = -1;
                labels.clear();
                betimui::draw(card, row, controller ? 2 : 0);
                if (!count) {
                    check(labels.empty() && selectedY < 0, "Hidden panel drew");
                    continue;
                }
                ++drawings;
                check(selectedY == (count == 2 && row == 1 ? 668 : 577), "Selected wrong button");
                check(labels.at(2).text == card.title && labels.at(3).text == card.role &&
                          labels.at(4).text == card.speech && labels.at(5).text == card.continuation &&
                          labels.at(6).text == card.context,
                      "Story order");
                check(labels.at(labels.size() - 2).text == (pad ? "CÍRCULO   VOLTAR" : "ESC   VOLTAR") &&
                          labels.back().text.find(pad ? "X para" : "Enter para") != std::string::npos,
                      "Footer");
                for (int i = 0; i < count; ++i)
                    check(labels.at(labels.size() - 2 - count + i).text == card.buttons[i].text &&
                              !card.buttons[i].text.empty(),
                          "Command label");
            }
    check(m.review() == pending && m.choice() == prior && m.page() == expected &&
              history.balance() == m.history().balance() &&
              std::ranges::equal(history.events(), m.history().events()),
          "Reading panel changed history or decision");
    if (!count) {
        check(card.hit(95, 773) == Panel::noHit && card.hit(96, 577) == Panel::noHit &&
                  card.move(0, 1) == Panel::noHit,
              "Invisible input");
        ++hidden;
        return card;
    }
    check(card.place.starts_with("SABARÁ") && card.cash == betimui::money(history.balance()) &&
              card.notice.find("salv") != std::string::npos && card.amp.find("CABO") != std::string::npos,
          "Band identity");
    check(card.hit(95, 773) == Panel::back && card.command(Panel::back) == betimui::Command::Back &&
              card.move(0, -1) == count - 1 && card.move(count - 1, 1) == 0,
          "Cancel or move");
    check(card.hit(96, 577) == 0 && card.hit(853, 652) == 0 && card.hit(96, 653) == Panel::noHit &&
              card.hit(96, 668) == (count == 2 ? 1 : Panel::noHit) &&
              card.hit(853, 743) == (count == 2 ? 1 : Panel::noHit) && card.hit(96, 744) == Panel::noHit,
          "Click boundary");
    const auto story = card.speech + card.continuation + card.context + card.detail;
    for (const char *term : {"R$", "cachê", "lealdade", "reputação", "confiança", "pagamento"})
        check(story.find(term) == std::string::npos, "Unsupported consequence");
    return card;
}

void exercise(const events::History &paid, const std::optional<festival::Record> &memory = {}) {
    ++cases;
    Menu start{tour::sabara::Menu(paid, memory)};
    const auto offer = inspect(start, Page::Offer, 2);
    check(offer.role == start.prompt().role && offer.role.find("OUTRA BANDA") != std::string::npos &&
              offer.speech == start.prompt().speech && offer.continuation == start.prompt().continuation &&
              offer.buttons[0].text == "EMPRESTAR O CABO" && offer.buttons[1].text == "GUARDAR O CABO",
          "Original request");
    check(!start.choose(-1) && !start.choose(2) && !start.confirmReturn(true), "Invalid offer action");
    for (bool lend : {true, false}) {
        auto m = start;
        const int index = lend ? 0 : 1;
        const auto decision = lend ? Choice::Lend : Choice::Keep;
        check(m.choose(offer.hit(96, 577 + index * 91)) && m.review() == decision && !m.choice(),
              "Review only");
        const auto review = inspect(m, Page::Review, 2);
        check(review.title == (lend ? "EMPRESTAR O CABO?" : "GUARDAR O CABO?") &&
                  review.context.starts_with(lend ? "A outra banda" : "O cabo fica") &&
                  review.command(0) == betimui::Command::Back && review.buttons[0].text == "VOLTAR" &&
                  review.buttons[1].text == (lend ? "CONFIRMAR EMPRÉSTIMO" : "CONFIRMAR QUE O CABO FICA"),
              "Review order");
        check(m.choose(0) && !m.choice() && !m.review() && m.page() == Page::Offer && m.choose(index) &&
                  m.back() && !m.review() && m.page() == Page::Offer,
              "Cancel answered the request");
        check(m.choose(index) && !m.confirmReturn(true) && m.choose(review.move(0, 1)) &&
                  m.choice() == decision && !m.review() && !m.returned() && !m.choose(1),
              "Double confirmation");
        if (lend) {
            const auto lent = inspect(m, Page::Lent, 1);
            check(lent.title == "CABO EMPRESTADO" && lent.buttons[0].text == "CONFERIR A FITA COM NINA" &&
                      lent.continuation.find("fita vermelha") != std::string::npos &&
                      lent.detail.find("sem confirmar a devolução") != std::string::npos &&
                      !m.confirmReturn(false) && !m.returned(),
                  "Unverified loan");
            auto abandoned = m;
            check(abandoned.back() && abandoned.finished() && !abandoned.returned() &&
                      abandoned.choice() == Choice::Lend,
                  "Back invented a return");
            inspect(abandoned, Page::Exit, 0);
            check(m.choose(lent.hit(96, 577)) && m.returned() && !m.confirmReturn(true), "Tape inspection");
        } else
            check(!m.confirmReturn(true) && !m.returned(), "Kept cable treated as a return");
        const auto end = inspect(m, lend ? Page::Returned : Page::Kept, 1);
        check(end.buttons[0].text == "SAIR DO ENSAIO" &&
                  end.title == (lend ? "CABO DE VOLTA" : "O CABO FICA") &&
                  end.role.starts_with(lend ? "NINA" : "VOCÊ") &&
                  (lend ? end.speech.find("fita vermelha") != std::string::npos
                        : end.context.find("estojo") != std::string::npos),
              "Wrong outcome");
        check(m.choose(0) && m.finished() && m.choice() == decision && m.returned() == lend &&
                  m.history().balance() == paid.balance() &&
                  std::ranges::equal(paid.events(), m.history().events()),
              "Exit changed fee, equipment or outcome");
        inspect(m, Page::Exit, 0);
    }
    check(start.back() && !start.choice() && start.finished(), "Closing request accepted a loan");
}

void path(const Plan &plan, Route route, bool pedal) {
    const auto opening =
        Visit(plan.choose(career::itinerary::Transport::Van))
            .soundcheck(Amp::Own)
            .reply(route == Route::SeteLagoas ? Reply::RehearseWithLia : Reply::PromiseSaturday)
            .duel(Result::Won, route == Route::Divinopolis ? Slot::Sunday : Slot::Saturday)
            .finishOpening()
            .leave(Exit::Radio);
    const auto raw = recap::evidence(plan, opening);
    const auto table = pedal ? workshop::confirm(raw, Action::Pedal) : raw;
    const auto fixed = workshop::confirm(table, Action::Connector);
    inspect(Menu(fixed), Page::Exit, 0);
    inspect(Menu(workshop::confirm(fixed, Action::DeclineAll)), Page::Exit, 0);
    auto arrive = [&](const auto &h) { return h.record({Id::Contract, int(route)}).record({Id::Depart}); };
    const auto arrival = arrive(fixed);
    inspect(Menu(arrival), Page::Exit, 0);
    if (route == Route::SeteLagoas) {
        inspect(Menu(arrive(table).record({Id::Settlement, 0})), Page::Exit, 0);
        for (int tickets : {0, 32, 133, 200})
            exercise(arrival.record({Id::Settlement, tickets}));
    } else {
        inspect(Menu(arrive(table).record({Id::Settlement})), Page::Exit, 0);
        const auto paid = arrival.record({Id::Settlement});
        exercise(paid);
        if (route == Route::Divinopolis) {
            const auto extra = festival::Session(arrival).choose(festival::Choice::ExtraLia).record();
            exercise(paid, extra);
            check(betimui::sabaraCablePanel(Menu(paid)).notice.find("sem registro") != std::string::npos &&
                      betimui::sabaraCablePanel(Menu(paid, extra)).notice.find("sem registro") ==
                          std::string::npos,
                  "Invented or ignored the festival memory");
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
        inspect(Menu(events::History(plan)), Page::Exit, 0);
        for (auto route : {Route::Divinopolis, Route::BeloHorizonte, Route::SeteLagoas})
            for (bool pedal : {false, true})
                path(plan, route, pedal);
    }
    std::cout << cases << " routes, " << hidden << " hidden panels, " << drawings << " layouts, " << checks
              << " checks, " << cache.size() << " labels. Widths " << titleWidth << "/760 title, "
              << bodyWidth << "/754 body, " << buttonWidth << "/746 button, min font " << minFont << " px\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
