// Exercise the shared draw and navigation functions without SDL or audio.
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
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
int checks = 0, panels = 0, receipts = 0, selectedChipY = -1;
void check(bool ok, const char *why) {
    ++checks;
    if (!ok)
        throw std::runtime_error(why);
}

enum C { white, black, cyan, yellow, dim };
constexpr int menuArt = 0;
bool pad;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int x, int y, int w, int h, C) {
    check(x >= 0 && x + w <= 1600 && y >= 0 && y + h <= 900, "Outside career screen");
}
void tape(int x, int y, int w, int h) {
    box(x, y, w, h, yellow);
}

std::vector<std::string> lines;
void txt(const std::string &text, int x, int y, int size, C, bool centered, int width, bool heavy = true) {
    check(!text.empty(), "Empty label");
    lines.push_back(text);
#ifdef _WIN32
    // Mirror makeLabel's two-times GDI font, padding and target width.
    const auto chars = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, nullptr, 0);
    check(chars > 1, "Invalid UTF-8");
    std::wstring word(chars, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, word.data(), chars);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-size * 2, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE bounds{};
    const bool measured = font && old && GetTextExtentPoint32W(dc, word.c_str(), chars - 1, &bounds);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    check(measured, "Failed to measure text");
    if (bounds.cx + size > 2 * width)
        throw std::runtime_error("Text too wide: " + text);
    const int h = (bounds.cy + 5) / 2;
    check(h < (size == 76 ? 125 : size >= 31 ? 90 : 39), "Text too tall");
#else
    (void)heavy;
    (void)size;
#endif
    check(x >= (centered ? width / 2 : 0) && x + (centered ? width / 2 : width) <= 1600 && y > 0 && y < 900,
          "Text location");
}
void small(const std::string &text, int x, int y, int size, C c, bool centered, int width) {
    txt(text, x, y, size, c, centered, width, false);
}
void chip(int x, int y, int w, int h, const std::string &text, bool active, int size) {
    check(x == 96 && (y == 577 || y == 668) && w == 758 && h == 76, "Different career button");
    if (active) {
        check(selectedChipY == -1, "Two selected buttons");
        selectedChipY = y;
    }
    txt(text, x + w / 2, y + h / 2, size, white, true, w - 12);
}
} // namespace

#include "../src/ui/betim_route.h"

namespace {
using namespace career::itinerary;
using namespace career::betim;
using enum career::v1::Event;
using enum career::itinerary::Transport;
using betimui::Panel;
using career::booking::Referral;

void inspect(const Panel &p, int count) {
    check(p.visible == (count > 0) && p.count() == count, "Panel visibility");
    if (!count) {
        lines.clear();
        betimui::draw(p, 0);
        check(lines.empty() && p.hit(100, 600) == Panel::noHit && p.hit(100, 790) == Panel::noHit,
              "Hidden panel input");
        return;
    }
    check(p.notice == "Este ensaio não altera a carreira salva.", "Rehearsal warning");
    check(p.hit(95, 773) == Panel::back && p.hit(330, 840) == Panel::back && p.hit(331, 840) == Panel::noHit,
          "Back bounds");
    check(p.move(0, -1) == count - 1 && p.move(count - 1, 1) == 0 && p.move(2, 0) == 0, "Direction wrap");
    for (int i = 0; i < 2; ++i) {
        const int y = 577 + 91 * i;
        const int expected = i < count ? i : Panel::noHit;
        check(p.hit(96, y) == expected && p.hit(853, y + 75) == expected && p.hit(95, y) == Panel::noHit &&
                  p.hit(854, y) == Panel::noHit && p.hit(96, y + 76) == Panel::noHit,
              "Button boundaries");
    }
    for (bool controller : {false, true}) {
        pad = controller;
        for (int row = 0; row < count; ++row) {
            ++panels;
            selectedChipY = -1;
            lines.clear();
            betimui::draw(p, row, controller ? 2 : 0);
            check(selectedChipY == p.buttons[row].bounds.y && p.hit(120, selectedChipY + 30) == row,
                  "Click selection differs");
            check(lines[1] == p.place && lines[2] == p.title && lines[3] == p.role && lines[4] == p.speech,
                  "Heading order");
            std::size_t next = 5;
            if (!p.continuation.empty())
                check(lines.at(next++) == p.continuation, "Missing second line");
            check(lines.at(next) == p.context && lines.at(next + 1) == p.detail &&
                      lines.at(next + 2) == p.notice,
                  "Consequence and warning order");
            check(lines[lines.size() - count - 3] == p.amp && lines[lines.size() - count - 4] == p.guitar,
                  "Card order");
            check(lines[lines.size() - 3] == p.buttons[count - 1].text &&
                      lines[lines.size() - 2].starts_with(pad ? "CÍRCULO" : "ESC") &&
                      lines.back().find(pad ? "X para" : "Enter para") != std::string::npos,
                  "Prompt order");
        }
    }
}

void settlement(const Visit &amp, Reply answer, Result outcome, Slot day, Exit exit) {
    const auto booked = amp.reply(answer).duel(outcome, day);
    inspect(betimui::receiptPanel(booked), 0);
    const auto played = booked.finishOpening();
    const auto awaitingDeparture = betimui::receiptPanel(played);
    check(awaitingDeparture.visible && awaitingDeparture.detail.find("decidir") != std::string::npos &&
              awaitingDeparture.cash == betimui::money(played.balance()),
          "Premature farewell");
    const auto left = played.leave(exit);
    const auto p = betimui::receiptPanel(left);
    inspect(p, 1);
    ++receipts;
    const bool won = outcome == Result::Won, saturday = day == Slot::Saturday;
    const bool promise = answer == Reply::PromiseSaturday, radio = exit == Exit::Radio;
    const bool loan = amp.amp() == Amp::Jo;
    const auto fee = saturday ? 36000 : 22000;
    check(p.cash == betimui::money(amp.balance() + fee) &&
              p.speech.find(saturday ? "R$ 360" : "R$ 220") != std::string::npos &&
              p.speech.ends_with(amp.journey().transport()->cost ? "R$ 60" : "R$ 0"),
          "Fee or transport");
    check(p.place.starts_with("BETIM") && p.role.ends_with(saturday ? "SÁBADO ÀS 22H" : "DOMINGO ÀS 16H") &&
              p.buttons[0].text == "SAIR DO ENSAIO",
          "Show slot");
    check(p.guitar == betimui::VisitSequence(amp).sequence().instrument() &&
              p.amp == (loan ? "AMPLIFICADOR DE JÔ" : "AMPLIFICADOR DA BANDA"),
          "Gear continuity");
    const int reputation = amp.reputation() + (saturday ? 8 : 3) + (radio ? 3 : 0);
    check(p.stats.starts_with("Reputação   " + std::to_string(reputation)), "Reputation");
    if (won && promise)
        check(p.continuation.ends_with(saturday ? "-10" : "+5"), "Broken or kept promise");
    else
        check(p.continuation.find(promise ? "perdeu a validade" : "sem prometer") != std::string::npos,
              "False promise");
    const std::string expected = !won        ? "Sem indicação"
                                 : !saturday ? "Divinópolis"
                                 : promise   ? "por escrito"
                                             : "Sete Lagoas";
    check(p.context.find(expected) != std::string::npos, "Wrong referral");
    check(p.detail.find(loan && radio ? "pendente" : "liberada") != std::string::npos, "Loan or workshop");
    check((p.detail.find("+3 de reputação") != std::string::npos) == radio, "Radio bonus");
    check(left.balance() == amp.balance() + fee && left.exitChoice() == exit && !left.hasPedal() &&
              !left.hasConnector() && !left.date() && !booked.openingPlayed(),
          "Premature payment or purchase");
    if (left.referral() == Referral::Jo && left.canChoose(career::booking::Route::Divinopolis)) {
        const auto next = left.choose(career::booking::Route::Divinopolis);
        inspect(betimui::receiptPanel(next), 0);
    }
    if (left.benchOpen())
        inspect(betimui::receiptPanel(left.buy(Item::Connector)), 0);
}

void journey(const Plan &plan) {
    const auto transport = betimui::transportPanel(plan);
    inspect(transport, 2);
    check(transport.place.starts_with("CONTAGEM") && transport.role.ends_with("00h40") &&
              transport.context.find("Betim") != std::string::npos,
          "Bar location");
    const int start = plan.balance();
    check(transport.cash == "R$ " + std::to_string(start) && !plan.transport(), "Premature debit");
    check(transport.buttons[0].text.starts_with("PERUA") &&
              transport.buttons[0].text.ends_with(std::to_string(start - 60)) &&
              transport.buttons[1].text.starts_with("DEIXAR COM BETO") &&
              transport.buttons[1].text.ends_with(std::to_string(start)),
          "Arrival quotes");
    for (auto route : {Van, LeaveWithBeto}) {
        const auto arrived = plan.choose(route);
        inspect(betimui::transportPanel(arrived), 0);
        const Visit visit(arrived);
        const auto p = betimui::ampPanel(visit);
        inspect(p, route == Van ? 1 : 2);
        check(p.place.starts_with(route == Van ? "BETIM" : "CONTAGEM") &&
                  p.role.ends_with(route == Van ? "DUAS SEMANAS DEPOIS" : "AO MEIO-DIA"),
              "Amp location and time");
        check(!visit.amp() && !visit.owesJo() && p.cash == betimui::money(visit.balance()) &&
                  p.guitar == transport.guitar,
              "Premature loan");
        check(p.buttons[0].text == "USAR A CAIXA DA BANDA" &&
                  p.context.find(route == Van ? "R$ 60" : "R$ 0") != std::string::npos,
              "Own amp/ride");
        if (route == LeaveWithBeto)
            check(p.buttons[1].text.find("JÔ") != std::string::npos &&
                      p.detail.find("favor") != std::string::npos,
                  "No loan terms");
        for (int row = 0; row < p.count(); ++row) {
            const auto amp = visit.soundcheck(row ? Amp::Jo : Amp::Own);
            inspect(betimui::ampPanel(amp), 0);
            for (auto reply : {Reply::PromiseSaturday, Reply::RehearseWithLia})
                for (auto exit : {row ? Exit::LoadGear : Exit::SkipRadio, Exit::Radio}) {
                    settlement(amp, reply, Result::Won, Slot::Saturday, exit);
                    settlement(amp, reply, Result::Won, Slot::Sunday, exit);
                    settlement(amp, reply, Result::Lost, Slot::Sunday, exit);
                }
        }
    }
}
} // namespace

int main() {
    try {
        inspect(betimui::transportPanel(Plan{}), 0);
        constexpr std::array<Record, 4> first{
            {{Decision, int(career::Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
        constexpr std::array<Record, 3> second{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        const Plan a(first), b(second);
        check(a.balance() == 629 && b.balance() == 660, "Contract examples");
        journey(a);
        journey(b);
        std::cout << "Betim route OK: " << receipts << " receipts, " << panels << " panel checks, " << checks
                  << " assertions\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
