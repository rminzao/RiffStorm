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

#include "../src/ui/sabara_dario.h"
#include "../src/game/sabara_cable.h"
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
using tour::sabara::dario::Choice;
using tour::sabara::dario::Menu;
using tour::sabara::dario::Page;
using workshop::Action;

int cases = 0, hidden = 0;
Panel inspect(const Menu &m, Page expected, int count) {
    const auto history = m.history();
    const auto prior = m.choice();
    const auto pending = m.review();
    const auto card = betimui::sabaraDarioPanel(m);
    check(m.page() == expected && m.count() == count && card.count() == count &&
              card.visible == bool(count) && m.finished() == !count,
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
    const auto visit = history.visit().value();
    const auto instrument = visit.journey().chapter().guitar == 2 ? "Guitarra 02" : "Guitarra 01";
    check(card.place.starts_with("SABARÁ") && card.cash == betimui::money(history.balance()) &&
              card.notice.find("salv") != std::string::npos && card.amp == tour::gear::project(visit).label &&
              card.guitar.starts_with(instrument),
          "Band identity");
    check(card.hit(95, 773) == Panel::back && card.command(Panel::back) == betimui::Command::Back &&
              card.move(0, -1) == count - 1 && card.move(count - 1, 1) == 0,
          "Cancel or move");
    check(card.hit(96, 577) == 0 && card.hit(853, 652) == 0 && card.hit(96, 653) == Panel::noHit &&
              card.hit(96, 668) == (count == 2 ? 1 : Panel::noHit) &&
              card.hit(853, 743) == (count == 2 ? 1 : Panel::noHit) && card.hit(96, 744) == Panel::noHit,
          "Click boundary");
    const auto story = card.speech + card.continuation + card.context + card.detail;
    for (const char *term : {"R$", "cachê", "lealdade", "reputação", "confiança", "pagamento",
                             "Divinópolis", "Sete Lagoas", "SAIR DO ENSAIO"})
        check(story.find(term) == std::string::npos, "Unsupported consequence");
    return card;
}

void exercise(const events::History &paid) {
    ++cases;
    const auto band = paid.visit().value();
    const auto receipt = band.date()->receipt();
    check(receipt && receipt->commission == 2800 && receipt->payout() == 25200, "Belo Horizonte receipt");
    inspect(Menu(paid, false), Page::Exit, 0);
    Menu start(paid, true);
    const auto offer = inspect(start, Page::Offer, 2);
    check(offer.title == "A SEGUNDA VIA" && offer.role.starts_with("DÁRIO") &&
              offer.speech.find("só em BH") != std::string::npos &&
              offer.context.find("retirou a cobrança") != std::string::npos &&
              offer.detail.find("sem responder") != std::string::npos &&
              offer.buttons[0].text == "OUVIR A PROPOSTA DE DÁRIO" &&
              offer.buttons[1].text == "DISPENSAR DÁRIO", "Prior commission or proposal");
    check(!start.choose(-1) && !start.choose(2) && !start.choice() && !start.review(), "Invalid input");

    for (const bool hear : {true, false}) {
        auto m = start;
        const int row = hear ? 0 : 1;
        const auto decision = hear ? Choice::Listen : Choice::Dismiss;
        check(m.choose(offer.hit(96, 577 + row * 91)) && m.review() == decision && !m.choice(),
              "Review changed the answer");
        const auto review = inspect(m, Page::Review, 2);
        check(review.title == (hear ? "OUVIR DÁRIO?" : "DISPENSAR DÁRIO?") &&
                  review.role.starts_with("NINA") && review.detail.find("em aberto") != std::string::npos &&
                  review.buttons[0].text == "VOLTAR" && review.command(0) == betimui::Command::Back &&
                  review.buttons[1].text == (hear ? "CONFIRMAR E OUVIR" : "CONFIRMAR E DISPENSAR"),
              "Review lost the back action");
        check(m.choose(0) && m.page() == Page::Offer && !m.choice() && !m.review() && m.choose(row) &&
                  m.back() && m.page() == Page::Offer && !m.review() && !m.choice(),
              "Cancelling a review confirmed a choice");
        check(m.choose(row) && m.choose(review.move(0, 1)) && m.choice() == decision && !m.review() &&
                  !m.choose(1), "Confirmation repeated");
        const auto answer = inspect(m, hear ? Page::Heard : Page::Dismissed, 1);
        check(answer.title == (hear ? "O SOLO INTEIRO" : "PODE GUARDAR") &&
                  answer.role.starts_with(hear ? "DÁRIO" : "NINA") &&
                  answer.context.find(hear ? "Nenhuma data" : "sem ouvir") != std::string::npos &&
                  (answer.continuation.find("solo") != std::string::npos) == hear &&
                  answer.detail.find("mantém a resposta") != std::string::npos &&
                  answer.buttons[0].text == "CONTINUAR", "Response announced another booking or exit");
        for (bool footer : {false, true}) {
            auto finish = m;
            check((footer ? finish.back() : finish.choose(answer.hit(853, 652))) && finish.finished() &&
                      !finish.back() && !finish.choose(0) && finish.choice() == decision,
                  "Dismissed answer repeated or disappeared");
            inspect(finish, Page::Exit, 0);
            const auto &after = finish.history();
            check(after.balance() == paid.balance() && std::ranges::equal(paid.events(), after.events()) &&
                      after.visit()->date() == band.date() &&
                      after.visit()->ninaTrustDelta() == band.ninaTrustDelta() &&
                      after.visit()->liaWantsWrittenDeal() == band.liaWantsWrittenDeal(),
                  "The conversation changed the visit");
            // The host can present whichever encounter was already available.
            const tour::sabara::Menu favor(after);
            const tour::sabara::cable::Menu cable(favor);
            check(favor.finished() == !band.owesJo() && cable.finished() == !band.hasConnector(),
                  "The next encounter changed");
        }
    }
    check(start.back() && start.finished() && !start.choice() && !start.review(), "Exit fabricated a reply");
}

void paths(const Plan &plan) {
    inspect(Menu(events::History(plan), true), Page::Exit, 0);
    const auto broken = Visit(plan.choose(career::itinerary::Transport::Van))
                            .soundcheck(Amp::Own)
                            .reply(Reply::PromiseSaturday)
                            .duel(Result::Won, Slot::Saturday)
                            .finishOpening()
                            .leave(Exit::Radio);
    const auto bhOnly = workshop::confirm(recap::evidence(plan, broken), Action::BeloHorizonte);
    exercise(bhOnly.record({Id::Depart}).record({Id::Settlement}));
    for (auto source : {Amp::Own, Amp::Jo})
        for (auto slot : {Slot::Sunday, Slot::Saturday}) {
            const auto opening = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                                     .soundcheck(source)
                                     .reply(slot == Slot::Saturday ? Reply::RehearseWithLia
                                                                   : Reply::PromiseSaturday)
                                     .duel(Result::Won, slot)
                                     .finishOpening()
                                     .leave(Exit::Radio);
            const auto h = recap::evidence(plan, opening);
            inspect(Menu(h, true), Page::Exit, 0);
            inspect(Menu(workshop::confirm(h, Action::DeclineAll), true), Page::Exit, 0);
            const bool tickets = slot == Slot::Saturday;
            const auto route = tickets ? Route::SeteLagoas : Route::Divinopolis;
            const auto other = h.record({Id::Contract, int(route)}).record({Id::Depart});
            const auto receipt = tickets ? other.record({Id::Settlement, 32}) : other.record({Id::Settlement});
            inspect(Menu(receipt, true), Page::Exit, 0);
            for (bool gear : {false, true}) {
                if (gear && opening.owesJo())
                    continue;
                const auto table = gear ? workshop::confirm(workshop::confirm(h, Action::Pedal),
                                                            Action::Connector)
                                        : h;
                const auto bh = workshop::confirm(table, Action::BeloHorizonte);
                inspect(Menu(bh, true), Page::Exit, 0);
                const auto arrived = bh.record({Id::Depart});
                inspect(Menu(arrived, true), Page::Exit, 0);
                exercise(arrived.record({Id::Settlement}));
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
    for (const auto &plan : {Plan(upgraded), Plan(regular)})
        paths(plan);
    std::cout << cases << " routes, " << hidden << " hidden panels, " << drawings << " layouts, " << checks
              << " checks, " << cache.size() << " labels. Widths " << titleWidth << "/760 title, "
              << bodyWidth << "/754 body, " << buttonWidth << "/746 button, min font " << minFont << " px\n";
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
