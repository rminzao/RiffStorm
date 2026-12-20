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

#include "../src/ui/sabara.h"
#include "../src/career/betim_recap.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using career::betim::events::History;
using career::betim::events::Id;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Transport;

using namespace riffstorm::stage::betim::sabara;
using enum festival::Choice;
using betimui::money;
using betimui::Panel;
using betimui::sabaraPanel;
using betimui::SabaraReview;
int paths = 0;

void hidden(SabaraReview review) {
    const auto p = sabaraPanel(review);
    labels.clear();
    betimui::draw(p, 0);
    check(review.finished() && !review.atSummary() && !p.visible && labels.empty() &&
              p.hit(110, 580) == Panel::noHit,
          "Invisible review");
    check(!review.choose(0) && !review.back() && !review.skip(), "Closed review navigable");
}

void measureCard(const Panel &p, const Scene &s, const Visit &v) {
    const int count = p.count();
    check(p.visible && p.cash == money(v.balance()) &&
              p.stats.find(std::to_string(v.reputation())) != p.stats.npos &&
              p.stats.ends_with(std::to_string(v.journey().chapter().chemistry)),
          "Stale band");
    check(p.guitar.starts_with(v.journey().chapter().guitar == 2 ? "Guitarra 02" : "Guitarra 01") &&
              (p.amp.find("PEDAL") != p.amp.npos) == v.hasPedal() &&
              (p.amp.find("CABO") != p.amp.npos) == v.hasConnector(),
          "Equipment");
    check((p.amp.find("PENDENTE") != p.amp.npos) == v.owesJo(), "Favor");
    check(p.place.starts_with(s.tapePending() ? "CONTAGEM" : "SABARÁ") &&
              (p.title == "FITA POR GRAVAR") == s.tapePending(),
          "Festival assumed");
    check((p.notice.find("incompatível") != p.notice.npos) == s.rejectedMemory &&
              (p.notice.find("sem registro") != p.notice.npos) ==
                  (s.afternoon == Afternoon::Pending && !s.rejectedMemory),
          "Uncertain memory hidden");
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
}

void path(const History &h, const std::optional<Record> &memory = std::nullopt) {
    ++paths;
    const auto s = prepare(h, memory);
    const auto before = h;
    const auto band = h.visit().value();
    SabaraReview menu(h, memory);
    auto close = menu;
    check(close.back(), "Footer exit");
    hidden(close);

    std::vector<Line> parts;
    for (auto line : {s.entrance, s.road, s.terms, s.rehearsal, s.favor, s.promise, s.pedal, s.cable})
        if (line)
            parts.push_back(line);
    for (std::size_t i = 0; i < parts.size(); i += 2) {
        const auto p = sabaraPanel(menu);
        measureCard(p, s, band);
        check(!menu.atSummary() && p.speech == parts[i].speech && p.continuation == parts[i].continuation &&
                  p.role == (s.tapePending() && parts[i] == s.favor && !band.owesJo()
                                 ? "JÔ VIANA   /   LEMBRANÇA DA MONTAGEM"
                                 : parts[i].role),
              "Speaker order");
        if (i + 1 < parts.size())
            check(p.context.ends_with(parts[i + 1].speech) && p.detail == parts[i + 1].continuation,
                  "Second speaker order");
        else
            check(p.context.empty() && p.detail.empty(), "Invented line");
        check(!menu.choose(-1) && !menu.choose(p.count()), "Bad cursor");
        if (i + 2 < parts.size())
            check(p.buttons[1].text == "PULAR PARA O FIM" && menu.choose(p.hit(150, 675)), "Skip button");
        else
            check(p.count() == 1 && menu.skip(), "Skip shortcut");
        check(menu.atSummary() && !menu.skip() && menu.back() && sabaraPanel(menu).speech == p.speech,
              "Skip lost current page");
        check(menu.choose(0), "Next");
        check(menu.back() && sabaraPanel(menu).speech == p.speech && menu.choose(0), "Previous");
    }
    const auto end = sabaraPanel(menu);
    measureCard(end, s, band);
    check(menu.atSummary() && end.count() == 1 && end.buttons[0].text == "SAIR DO ENSAIO", "Missing end");
    if (s.tapePending())
        check(end.continuation.find("depende") != end.continuation.npos, "Tape promised admission");
    if (s.origin == Route::SeteLagoas) {
        const auto net = s.previous->result();
        check(end.speech.find(std::to_string(*s.previous->payers) + " pagante") != end.speech.npos &&
                  end.continuation.ends_with(std::string(net < 0   ? "−"
                                                         : net > 0 ? "+"
                                                                   : "") +
                                             money(net < 0 ? -net : net)),
              "Door or travel");
    }
    const auto trust = band.ninaTrustDelta();
    check((end.context.find("Confiança da Nina em Betim") != end.context.npos) == (trust != 0) &&
              (!trust || end.context.ends_with((trust > 0 ? "+" : "") + std::to_string(trust))),
          "Missing signed change or invented trust");
    check((end.context.find("favor pendente") != end.context.npos) == band.owesJo() &&
              (end.context.find("favor pago") != end.context.npos) ==
                  (band.amp() == Amp::Jo && !band.owesJo()) &&
              (end.context.find("própria") != end.context.npos) == (band.amp() == Amp::Own),
          "Summary lost the loan or its repayment");
    check((end.detail.find("montagem em Divinópolis") != end.detail.npos) ==
              (s.afternoon == Afternoon::HelpedJo),
          "Trust changed Jo's part in the setup");
    check((end.detail.find("possível bis") != end.detail.npos) == (s.afternoon == Afternoon::ExtraLia) &&
              (end.detail.find("por escrito") != end.detail.npos) == band.liaWantsWrittenDeal(),
          "Invented participation or signature");
    check(menu.choose(0) && std::ranges::equal(before.events(), h.events()) &&
              before.balance() == h.balance(),
          "Read changed history");
    hidden(menu);
}

constexpr std::array<career::itinerary::Record, 3> records{
    {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
const Plan plan(records);
History table(Slot slot, Reply reply, bool loan = true, Result result = Result::Won) {
    const auto opening = Visit(plan.choose(Transport::LeaveWithBeto))
                             .soundcheck(loan ? Amp::Jo : Amp::Own)
                             .reply(reply)
                             .duel(result, slot)
                             .finishOpening()
                             .leave(Exit::Radio);
    return recap::evidence(plan, opening);
}

History trip(const History &h, Route route) {
    hidden(SabaraReview(h));
    const auto signedShow = h.record({Id::Contract, int(route)});
    hidden(SabaraReview(signedShow));
    const auto arrival = signedShow.record({Id::Depart});
    hidden(SabaraReview(arrival));
    return arrival;
}

void festivalPaths() {
    const auto arrival = trip(table(Slot::Sunday, Reply::PromiseSaturday), Route::Divinopolis);
    const festival::Session festival(arrival);
    const auto lia = festival.choose(ExtraLia), jo = festival.choose(HelpJo);
    hidden(SabaraReview(jo.history(), jo.record()));
    const auto paid = arrival.record({Id::Settlement}), later = paid.record({Id::Reunion});
    path(paid);
    path(paid, lia.record());
    path(later, lia.record());
    path(later);
    path(later, jo.record());
    const auto early = jo.history().record({Id::Settlement});
    path(early, jo.record());
    path(early);
    path(early, lia.record());
    path(History(plan).resume(early.events()), jo.record());
    path(History(plan).resume(later.events()), lia.record());
    const auto other = trip(table(Slot::Sunday, Reply::RehearseWithLia), Route::Divinopolis);
    path(other.record({Id::Settlement}), lia.record());
    const auto gear =
        table(Slot::Sunday, Reply::RehearseWithLia, false).record({Id::Pedal}).record({Id::Connector});
    const auto own = trip(gear, Route::Divinopolis);
    path(own.record({Id::Settlement}), festival::Session(own).choose(ExtraLia).record());
}

void ticketPaths() {
    const auto h = trip(table(Slot::Saturday, Reply::RehearseWithLia), Route::SeteLagoas);
    for (int n : {0, 32, 132, 133, 200}) {
        const auto paid = h.record({Id::Settlement, n});
        path(paid);
        path(paid.record({Id::Reunion}));
    }
}

void cityPaths() {
    const auto broken = table(Slot::Saturday, Reply::PromiseSaturday);
    const auto bh = trip(broken, Route::BeloHorizonte).record({Id::Settlement});
    const auto home = broken.record({Id::Contract, int(Route::Decline)});
    for (const auto &h : {bh, home}) {
        path(h);
        path(History(plan).resume(h.events()));
        path(h.record({Id::Reunion}));
    }
    const auto lost = table(Slot::Sunday, Reply::PromiseSaturday, false, Result::Lost)
                          .record({Id::Contract, int(Route::Decline)});
    path(lost);
    path(lost.record({Id::Rematch, 3, 4, int(Result::Won)}));
}

void moreGear() {
    constexpr std::array<career::itinerary::Record, 4> upgraded{
        {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    const Plan source(upgraded);
    const auto v = Visit(source.choose(Transport::Van))
                       .soundcheck(Amp::Own)
                       .reply(Reply::PromiseSaturday)
                       .duel(Result::Won, Slot::Saturday)
                       .finishOpening()
                       .leave(Exit::SkipRadio);
    const auto h = recap::evidence(source, v);
    for (auto item : {Id::Connector, Id::Pedal})
        path(h.record({item}).record({Id::Contract, int(Route::Decline)}));
    path(trip(h.record({Id::Pedal}).record({Id::Connector}), Route::BeloHorizonte).record({Id::Settlement}));
}
} // namespace

int main() {
    try {
        hidden(SabaraReview(History(plan)));
        festivalPaths();
        ticketPaths();
        cityPaths();
        check(paths == 30, "Scene coverage");
        moreGear();
        std::cout << "Sabara UI OK: " << paths << " histories, " << drawings << " layouts, " << cache.size()
                  << " metrics, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}