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
int viewportWidth = 1600, titleWidth = 0, bodyWidth = 0, buttonWidth = 0, minFont = 100;
int px(int coord) {
    return (coord * viewportWidth + 800) / 1600;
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
    check(minFont >= 14 && x >= 0 && y >= 0 && x + w <= viewportWidth && y + h <= px(900),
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

#include "../src/ui/garage_label.h"
#include "../src/ui/garage_take_result.h"
#include "../src/career/betim_recap.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using betimui::Panel;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using events::Id;
using tour::garage::Cut;
using tour::garage::label::Menu;
using tour::garage::label::Page;
const std::array<std::string, 1> catalog{"Asfalto"};

int cases = 0, hidden = 0;
Panel inspect(const Menu &m, Page expected, int count) {
    const auto history = m.history();
    const auto prior = m.separated(), pending = m.candidate();
    const auto attempt = m.room().current();
    const auto card = betimui::garageLabelPanel(m);
    check(m.page() == expected && m.count() == count && card.count() == count &&
              card.visible == bool(count) && m.finished() == (expected == Page::Exit),
          "Unexpected menu state");
    for (int screen : {1600, 1280})
        for (bool controller : {false, true})
            for (int row = 0; row < 2; ++row) {
                viewportWidth = screen;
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
                          labels.at(6).text == card.context && labels.at(7).text == card.detail &&
                          labels.at(8).text == card.notice,
                      "Story order");
                check(labels.at(labels.size() - 2).text == (pad ? "CÍRCULO   VOLTAR" : "ESC   VOLTAR") &&
                          labels.back().text.find(pad ? "X para" : "Enter para") != std::string::npos,
                      "Footer");
                for (int i = 0; i < count; ++i)
                    check(labels.at(labels.size() - 2 - count + i).text == card.buttons[i].text &&
                              !card.buttons[i].text.empty(),
                          "Command label");
            }
    check(m.candidate() == pending && m.separated() == prior && m.page() == expected &&
              m.room().current() == attempt &&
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
    const auto visit = history.visit().value();
    const auto instrument = visit.journey().chapter().guitar == 2 ? "Guitarra 02" : "Guitarra 01";
    const bool full = (expected == Page::Review ? pending : prior) == Cut::LongFullSolo;
    check(card.place.starts_with("CONTAGEM") && card.cash == betimui::money(history.balance()) &&
              card.notice.find("salv") != std::string::npos && card.guitar.starts_with(instrument) &&
              card.role == "NINA   /   BATERIA" && card.buttons[0].text == "VOLTAR AO RESULTADO" &&
              card.command(0) == betimui::Command::Back &&
              card.amp == (full ? "ASFALTO   /   INTEGRAL COM SOLO" : "ASFALTO   /   CURTA SEM SOLO"),
          "Band identity");
    check(card.hit(95, 773) == Panel::back && card.command(Panel::back) == betimui::Command::Back &&
              card.move(0, -1) == count - 1 && card.move(count - 1, 1) == 0,
          "Cancel or move");
    check(card.hit(96, 577) == 0 && card.hit(853, 652) == 0 && card.hit(96, 653) == Panel::noHit &&
              card.hit(96, 668) == (count == 2 ? 1 : Panel::noHit) &&
              card.hit(853, 743) == (count == 2 ? 1 : Panel::noHit) && card.hit(96, 744) == Panel::noHit,
          "Click boundary");
    const auto story = card.speech + card.continuation + card.context + card.detail;
    check(card.detail.find("envio nem avaliação") != std::string::npos, "Selection invented");
    for (const char *term : {"R$", "cachê", "aprovada", "show", "viagem", "Sabará", "pagamento"})
        check(story.find(term) == std::string::npos, "Unsupported consequence");
    return card;
}

void result(const Menu &m) {
    inspect(m, Page::Results, 0);
    for (bool controller : {false, true}) {
        const auto verdict = betimui::garageTakeResult(m.room(), controller);
        check(verdict.visible() && verdict.line.ends_with(controller ? "Quadrado para repetir."
                                                                  : "R para repetir.") &&
                  verdict.primary == (controller ? "X    TROCAR VERSÃO" : "ENTER    TROCAR VERSÃO") &&
                  verdict.secondary == (controller ? "CÍRCULO    SAIR DO ENSAIO" : "ESC    SAIR DO ENSAIO"),
              "Changed result shortcuts");
    }
}

void finish(Menu &m, rhythm::Session &session, bool fail = false) {
    inspect(m, Page::Hidden, 0);
    check(!m.review() && !m.canReview() && !m.choose(0), "Label available mid-take");
    const auto take = m.room().current();
    const int end = tour::arrangement::milliseconds(tour::garage::bounds(take->cut).outputFrames());
    rhythm::Chart notes{{1000, 1, 100}};
    if (fail)
        for (int i = 1; i < 15; ++i)
            notes.push_back({1000 + i * 250, 0, 0});
    session.reset(notes, 2);
    m.bind(take, session);
    if (!fail)
        session.step(1000, {false, true});
    session.step(end, {});
    check(session.failed == fail && m.report(take, "Asfalto", session, end, end, false), "Report");
    result(m);
    check(m.canReview() == !fail && m.candidate().has_value() == !fail, "Invalid candidate");
}

void confirm(Menu &m, Cut cut, bool useFooter) {
    const auto previous = m.separated();
    check(m.candidate() == cut && m.review() && !m.review() && !m.choose(-1) && !m.choose(2),
          "Cannot review the completed take");
    const auto card = inspect(m, Page::Review, 2);
    check(card.title == "ETIQUETAR A FITA?" && card.detail.starts_with("Voltar cancela") &&
              card.speech.find(cut == Cut::LongFullSolo ? "integral" : "curta") != std::string::npos &&
              card.buttons[1].text == (previous ? "SUBSTITUIR A TOMADA SEPARADA" : "SEPARAR ESTA TOMADA"),
          "Version, order or action changed");
    if (previous) {
        const auto replaced = *previous == cut                  ? "mesma versão"
                              : *previous == Cut::LongFullSolo ? "integral com solo"
                                                               : "curta sem solo";
        check(card.context.find(replaced) != std::string::npos, "Previous take hidden");
    }
    check(m.choose(card.hit(96, 577)) && m.separated() == previous && m.canReview() && m.review() &&
              m.back() && m.separated() == previous && m.canReview(), "Cancellation replaced a label");
    result(m);
    check(m.review() && m.choose(useFooter ? card.move(0, 1) : card.hit(853, 743)) &&
              m.separated() == cut && !m.canReview() && !m.choose(1), "Confirmation repeated");
    const auto done = inspect(m, Page::Separated, 1);
    check(done.title == "FITA SEPARADA" && done.context.find("até sair") != std::string::npos &&
              done.speech.find(cut == Cut::LongFullSolo ? "solo inteiro" : "Curta sem solo") !=
                  std::string::npos,
          "Wrong label or storage scope");
    check((useFooter ? m.back() : m.choose(0)) && m.separated() == cut && !m.canReview() && !m.review(),
          "Already separated take offered again");
    result(m);
}

void path(const Plan &plan, Amp source, Cut first) {
    ++cases;
    const auto v = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                       .soundcheck(source)
                       .reply(Reply::PromiseSaturday)
                       .duel(Result::Won, source == Amp::Jo ? Slot::Saturday : Slot::Sunday)
                       .finishOpening()
                       .leave(Exit::Radio);
    const auto h = recap::evidence(plan, v).record({Id::Contract, int(Route::Decline)});
    Menu menu(h);
    rhythm::Session session;
    inspect(menu, Page::Hidden, 0);
    const auto initial = menu.start(first, catalog);
    finish(menu, session);
    confirm(menu, first, false);
    const auto retry = menu.repeat(catalog);
    check(initial != retry && menu.separated() == first, "Retry lost earlier label");
    finish(menu, session);
    confirm(menu, first, true);
    check(menu.back() && menu.separated() == first, "Changing cut replaced take");
    const auto next = first == Cut::LongFullSolo ? Cut::ShortNoLongSolo : Cut::LongFullSolo;
    const auto cancelled = menu.start(next, catalog);
    menu.cancel(cancelled);
    check(menu.separated() == first && !menu.canReview(), "Cancelled take labelled");
    const auto interrupted = menu.start(next, catalog);
    finish(menu, session, true);
    check(!menu.review() && menu.separated() == first && menu.repeat(catalog) != interrupted,
          "Interrupted take replaced a label");
    finish(menu, session);
    confirm(menu, next, false);
    check(menu.exit() && !menu.separated() && !menu.candidate() && !menu.review(), "Label survived exit");
    inspect(menu, Page::Exit, 0);
    check(menu.history().balance() == h.balance() && std::ranges::equal(menu.history().events(), h.events()),
          "Label spent money or changed career");
}
} // namespace

int main() try {
    constexpr std::array<Record, 4> upgraded{{{Decision, int(career::Choice::Rehearse)},
                                              {Garage, 80},
                                              {Upgrade, career::upgradeCost},
                                              {Club, 90}}};
    constexpr std::array<Record, 3> regular{
        {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    for (const auto &plan : {Plan(upgraded), Plan(regular)})
        for (auto amp : {Amp::Jo, Amp::Own})
            for (auto cut : {Cut::ShortNoLongSolo, Cut::LongFullSolo})
                path(plan, amp, cut);
    std::cout << cases << " routes, " << hidden << " hidden panels, " << drawings << " layouts, " << checks
              << " checks, " << cache.size() << " labels. Widths " << titleWidth << "/760 title, "
              << bodyWidth << "/754 body, " << buttonWidth << "/746 button, min font " << minFont << " px\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
