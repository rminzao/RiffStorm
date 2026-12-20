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

#include "../src/ui/contract_set.h"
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
using namespace tour::setlist;
using betimui::money;
using betimui::Panel;

const std::array<std::string, 2> available{"stub-a", "stub-b"};
const std::array<std::string, 2> ambiguous{"stub-a", "stub-a"};

Panel inspect(const Controller &c, std::string_view title, int count, Catalog playable = available) {
    const auto events = c.history().events().size();
    const auto balance = c.history().balance();
    const auto phase = c.phase();
    const auto played = c.played();
    const auto p = betimui::contractSetPanel(c, title, playable);
    check(p.count() == count, "Unexpected number of options");
    if (!count) {
        labels.clear();
        betimui::draw(p, 0);
        check(labels.empty() && !p.visible && p.hit(125, 590) == Panel::noHit, "Visible outside Ready");
        return p;
    }
    check(p.visible && p.cash == money(balance) && p.notice.find("carreira salva") != std::string::npos,
          "Stale cash or warning");
    check(p.role.starts_with("FITA ISOLANTE") && p.command(count - 1) == betimui::Command::Back &&
              p.buttons[count - 1].text == "SAIR DO ENSAIO" &&
              p.command(Panel::back) == betimui::Command::Back,
          "Artist or exit command");
    if (count == 2)
        check(p.buttons[0].text == "INICIAR FAIXA" && p.command(0) == betimui::Command::Skip,
              "Start command");
    for (const auto *field : {&p.context, &p.detail, &p.notice})
        for (auto term : {"R$", "cachê", "pagantes", "público"})
            check(field->find(term) == std::string::npos, "Inferred attendance or promised payout");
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

    check(c.history().balance() == balance && c.history().events().size() == events && c.played() == played &&
              c.phase() == phase,
          "Redraw changed progress");
    return p;
}

void complete(Controller &c) {
    const auto attempt = c.start(available);
    inspect(c, "", 0);
    c.report({attempt, attempt->id, Outcome::Completed}, available);
    if (c.phase() == Phase::Complete) {
        inspect(c, "", 0);
        check(c.proof().has_value() && !c.history().visit()->date()->receipt(), "Premature settlement");
    }
}

void managerSet(const History &here) {
    constexpr auto cut = Cut::ShortNoLongSolo;
    Controller c(here, {Route::BeloHorizonte, Amplifier::House, {{"stub-a", cut}, {"stub-b", cut}}});
    const auto p = inspect(c, "Canção — refrão", 2);
    check(p.title == "ANTES DO SHOW" && p.place.starts_with("BELO HORIZONTE") && p.role.ends_with("1/2") &&
              p.speech == "Canção — refrão" && p.continuation.empty() &&
              p.detail.find("próxima") != std::string::npos && p.amp == "AMPLIFICADOR DA CASA" &&
              p.context.find("sem o solo") != std::string::npos,
          "First BH song");
    for (auto text : {"", "    ", "\t", "texto\r\ninválido"})
        check(inspect(c, text, 1).speech == "Título indisponível", "Missing title allowed start");
    check(inspect(c, std::string_view("A\0B", 3), 1).speech == "Título indisponível",
          "NUL title allowed start");
    const auto split = inspect(c, "  Um título de ensaio com acentuação e espaços   ", 2);
    check(split.speech + " " + split.continuation == "Um título de ensaio com acentuação e espaços",
          "Title wrap");
    std::string accents;
    for (int i = 0; i < 137; ++i)
        accents += "Ã";
    for (const auto &text : {std::string(132, 'W'), accents})
        check(inspect(c, text, 2).continuation.ends_with("…"), "Long title was not ellipsized");
    check(inspect(c, "Primeira", 1, {}).detail.ends_with("faixa 1."), "Empty catalog");
    check(inspect(c, "Primeira", 1, ambiguous).detail.ends_with("faixa 1."), "Ambiguous ID");
    check(inspect(c, "Primeira", 1, Catalog(available).first(1)).detail.ends_with("faixa 2."),
          "Missing next song");
    const auto attempt = c.start(available);
    c.report({attempt, attempt->id, Outcome::Failed}, available);
    check(inspect(c, p.speech, 2).role == p.role, "Failure skipped a track");
    complete(c);
    const auto next = inspect(c, "Segunda", 2);
    check(next.title == "ENTRE AS FAIXAS" && next.role.ends_with("2/2") && next.speech == "Segunda" &&
              next.detail.find("encerrar") != std::string::npos && next.amp == p.amp,
          "Last BH song");
    check(inspect(c, "Segunda", 1, Catalog(available).last(1)).detail.ends_with("faixa 1."),
          "Missing earlier track");
    complete(c);
}

void festivalSet(const festival::Session &s) {
    Controller c(s.history(),
                 {Route::Divinopolis, Amplifier::Band, {{"stub-a", Cut::Other, true}, {"stub-b"}}},
                 s.record());
    const auto p = inspect(c, "Abertura", 2);
    check(p.place.starts_with("DIVINÓPOLIS") && p.amp == "AMPLIFICADOR DA BANDA" &&
              p.context.find("garagem abre") != std::string::npos && p.guitar.starts_with("Guitarra 02"),
          "Garage opener");
    complete(c);
    check(inspect(c, "Final", 2).context.find("garagem abriu") != std::string::npos, "Garage reprise");
    complete(c);
}

void doorSet(const History &here) {
    Controller c(here, {Route::SeteLagoas, Amplifier::Band, {{"stub-b"}, {"stub-a", Cut::LongFullSolo}}});
    const auto p = inspect(c, "Introdução", 2);
    check(p.place.starts_with("SETE LAGOAS") && p.amp == "AMPLIFICADOR DA BANDA" &&
              p.context.find("inclui") != std::string::npos && p.guitar.starts_with("Guitarra 01"),
          "Door set");
    complete(c);
    check(inspect(c, "Solo", 2).context.find("longa com o solo inteiro") != std::string::npos, "Full solo");
    check(c.exit() && !c.proof(), "Exit created proof");
    inspect(c, "", 0);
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

        for (auto choice : {festival::Choice::HelpJo, festival::Choice::ExtraLia})
            festivalSet(festival::Session(festivalTrip).choose(choice));
        managerSet(manager);
        doorSet(sete);
        std::cout << "Contract set UI OK: " << drawings << " layouts, " << cache.size() << " metrics, "
                  << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}