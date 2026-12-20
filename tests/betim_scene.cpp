// No renderer, window, sound or database. Record the UI calls and measure text
// with the same GDI font parameters as ui.h::makeLabel on the Windows target.
#include <algorithm>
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
int checks = 0, panels = 0, selectedChipY = 0;
void check(bool ok, const char *why) {
    ++checks;
    if (!ok)
        throw std::runtime_error(why);
}

struct Extent {
    float w, h;
};
using Key = std::tuple<std::string, int, bool>;
std::map<Key, Extent> metrics;

Extent measure(const std::string &text, int size, bool heavy) {
    const auto key = Key{text, size, heavy};
    if (auto it = metrics.find(key); it != metrics.end())
        return it->second;
#ifdef _WIN32
    int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, nullptr, 0);
    check(count > 1, "Invalid UTF-8");
    std::wstring wide(count, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.c_str(), -1, wide.data(), count);
    auto dc = CreateCompatibleDC(nullptr);
    auto font = CreateFontW(-2 * size, 0, 0, 0, heavy ? 400 : 700, heavy, 0, 0, DEFAULT_CHARSET, 0, 0,
                            ANTIALIASED_QUALITY, 0, heavy ? L"Impact" : L"Segoe UI");
    auto old = SelectObject(dc, font);
    SIZE bounds{};
    const auto ok = GetTextExtentPoint32W(dc, wide.c_str(), count - 1, &bounds);
    SelectObject(dc, old);
    DeleteObject(font);
    DeleteDC(dc);
    check(ok, "GDI measurement failed");
    Extent e{(bounds.cx + size) / 2.f, (bounds.cy + 4) / 2.f};
#else
    // Portable builds check layout bounds only. Font validation is Windows-only.
    Extent e{0, 1.25f * size};
#endif
    metrics.emplace(key, e);
    return e;
}

struct Text {
    std::string label;
    float x, y, w, h;
};
std::vector<Text> calls;
bool pad = false;
enum C { white, black, cyan, yellow, dim };
constexpr int menuArt = 0;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int x, int y, int w, int h, C) {
    check(x >= 0 && x + w <= 1600 && y >= 0 && y + h <= 900, "Outside canvas");
}
void tape(int x, int y, int w, int h) {
    box(x, y, w, h, yellow);
}

void txt(std::string label, int x, int y, int size, C, bool center, int width, bool heavy = true) {
    auto e = measure(label, size, heavy);
    if (e.w > width) {
        std::cerr << label << ": " << e.w << " > " << width << '\n';
        throw std::runtime_error("Text would be squeezed");
    }
    const float left = center ? x - e.w / 2 : float(x);
    const float top = y - e.h / 2;
    check(left >= 0 && top >= 0 && left + e.w <= 1600 && top + e.h <= 900, "Text outside canvas");
    for (const auto &other : calls)
        if (left < other.x + other.w && left + e.w > other.x && top < other.y + other.h &&
            top + e.h > other.y)
            throw std::runtime_error(label + " overlaps " + other.label);
    calls.push_back({label, left, top, e.w, e.h});
}
void small(std::string text, int x, int y, int sz, C c, bool center, int mw) {
    txt(text, x, y, sz, c, center, mw, false);
}
void chip(int x, int y, int w, int h, std::string label, bool active, int size) {
    box(x, y, w, h, black);
    txt(label, x + w / 2, y + h / 2, size, white, true, w - 12);
    check(calls.back().h < h, "Chip label taller than its button");
    if (active)
        selectedChipY = y;
}
} // namespace

#include "../src/ui/betim_scene.h"

namespace {
using namespace riffstorm::stage::betim;
using betimui::Command;
using betimui::Panel;
using career::betim::Amp;
using career::betim::Exit;
using career::betim::Visit;
using enum career::v1::Event;

Visit arrival(bool van) {
    using career::Choice;
    using career::itinerary::Plan;
    using career::itinerary::Record;
    using enum career::itinerary::Transport;
    constexpr std::array<Record, 4> first{
        {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    constexpr std::array<Record, 3> other{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    return Visit(van ? Plan(first).choose(Van) : Plan(other).choose(LeaveWithBeto));
}

Panel inspect(const VisitSequence &v, Command a, Command b = Command::None) {
    const auto balance = v.visit().balance();
    const auto slot = v.visit().slot();
    const auto played = v.visit().openingPlayed();
    const auto p = betimui::panel(v);
    const int count = a == Command::None ? 0 : b == Command::None ? 1 : 2;
    check(p.count() == count && p.command(0) == a && p.command(1) == b, "Command order");
    for (bool controller : {false, true}) {
        pad = controller;
        selectedChipY = -1;
        calls.clear();
        betimui::draw(p, 1, controller ? 2 : 0);
        if (!count) {
            check(!p.visible && calls.empty() && p.hit(125, 600) == Panel::noHit &&
                      p.command(Panel::back) == Command::None,
                  "Scene drawn on highway/results");
            continue;
        }
        ++panels;
        check(p.visible && selectedChipY == (count == 1 ? 577 : 668), "Selection");
        check(calls.size() >= 13 && calls[0].label == "CARREIRA   /   CAPÍTULO 02" &&
                  calls[1].label.starts_with("BETIM") && calls[2].label == p.title &&
                  calls[3].label == p.role && calls[4].label == p.speech,
              "Heading or speech order");
        if (!p.continuation.empty())
            check(calls[5].label == p.continuation, "Caption was truncated");
        std::size_t next = p.continuation.empty() ? 5 : 6;
        if (!p.context.empty())
            check(calls.at(next++).label == p.context, "First consequence not shown");
        if (!p.detail.empty())
            check(calls.at(next++).label == p.detail, "Second consequence not shown");
        check(calls.at(next).label == "Este ensaio não altera a carreira salva.", "Rehearsal warning");
        check(calls.back().label.find(controller ? "X para" : "Enter para") != std::string::npos, "Controls");
        check(p.command(p.hit(95, 773)) == Command::Back && p.hit(331, 773) == Panel::noHit &&
                  p.hit(125, 660) == Panel::noHit && p.hit(125, 744) == Panel::noHit,
              "Hit gap");
        check(p.move(0, 1) == count - 1 && p.move(0, -1) == count - 1 && p.move(count - 1, 1) == 0,
              "Directional navigation");
        for (int i = 0; i < count; ++i) {
            int y = 577 + 91 * i;
            check(p.hit(96, y) == i && p.hit(853, y + 75) == i && p.hit(854, y) == Panel::noHit &&
                      p.hit(96, y + 76) == Panel::noHit,
                  "Button hit rectangle");
            check(calls[calls.size() - 2 - count + i].label == p.buttons[i].text, "Wrong button text");
        }
        if (count == 1)
            check(p.hit(100, 680) == Panel::noHit, "Invisible second button");
    }
    check(v.visit().balance() == balance && v.visit().slot() == slot && v.visit().openingPlayed() == played,
          "Drawing changed the visit");
    return p;
}

void checkOffers(VisitSequence &v, Reply reply) {
    const auto p = inspect(v, Command::GiveSaturday, Command::KeepSaturday);
    check(p.speech.find(reply == Reply::Promise ? "prometeu o sábado pra Jô" : "Lia sem prometer") !=
              std::string::npos,
          "Backstage agreement must precede both choices");
    check(p.context.starts_with("Domingo às 16h") && p.context.find("R$ 220") != std::string::npos &&
              p.context.ends_with("+3 de reputação") && p.buttons[0].text.ends_with("A GENTE TOCA DOMINGO"),
          "First offer should give Saturday to Jo");
    check(p.detail.starts_with("Sábado às 22h") && p.detail.find("R$ 360") != std::string::npos &&
              p.detail.ends_with("+8 de reputação") && p.buttons[1].text.starts_with("A GENTE TOCA SÁBADO"),
          "Second offer should keep Saturday for the band");
    check(p.continuation.find("depois de tocar") != std::string::npos && !v.visit().slot() &&
              !v.visit().openingPlayed() && !v.skip(),
          "Premature booking");
}

void checkExit(VisitSequence &v, bool borrowed) {
    const auto p = inspect(v, borrowed ? Command::LoadGear : Command::SkipRadio, Command::Radio);
    check(p.title == "PLANO PRA SAÍDA" && p.continuation.starts_with("Depois da abertura") &&
              p.continuation.ends_with(v.visit().slot() == career::betim::Slot::Saturday ? "sábado às 22h."
                                                                                         : "domingo às 16h."),
          "Exit terms must describe a future decision");
    check(p.context.find(borrowed ? "libera a bancada" : "Não devemos favor") != std::string::npos &&
              p.detail.find("+3 de reputação") != std::string::npos &&
              (p.detail.find("pendente") != std::string::npos) == borrowed,
          "Loan and radio terms");
    check(!v.visit().openingPlayed() && !v.visit().exitChoice() && !v.pendingExit(), "Premature farewell");
}

void path(Arrival route, Reply reply, Saturday saturday, bool radio) {
    const bool van = route == Arrival::Van, borrowed = route == Arrival::BetoLoan;
    VisitSequence v(arrival(van), borrowed ? Amp::Jo : Amp::Own);
    auto p = inspect(v, Command::Skip);
    check(p.role == "BETIM   /   DUAS SEMANAS DEPOIS", "Jump from the bar to Betim");
    check(p.cash == (van ? "R$ 569" : "R$ 660") && p.guitar == v.sequence().instrument() &&
              p.amp == (borrowed ? "AMPLIFICADOR DE JÔ" : "AMPLIFICADOR DA BANDA"),
          "Band continuity");
    check(p.context.find(van ? "R$ 60" : "Beto") != std::string::npos, "Arrival");
    v.scene(3000);
    check(inspect(v, Command::Skip).speech == p.guitar, "Wrong instrument");
    v.scene(3000);
    check(inspect(v, Command::Skip).speech.find("rádio de táxi") != std::string::npos, "Jo's cable");
    v.scene(4000);
    check(inspect(v, Command::Skip).speech.find(van ? "Segura" : "cartaz") != std::string::npos,
          "Nina's memory");
    v.scene(3000);
    p = inspect(v, Command::Promise, Command::InviteLia);
    check(p.role.starts_with("JÔ") && !p.continuation.empty() && !v.skip(), "Wrong speaker or lost choice");
    check(v.choose(reply), "Backstage choice");
    if (reply == Reply::InviteLia) {
        check(inspect(v, Command::Skip).speech.find("baixo") != std::string::npos, "Lia's bass");
        v.scene(4000);
        inspect(v, Command::Skip);
        v.scene(2000);
    }
    for (int duration : {3000, 2000, 2000}) {
        inspect(v, Command::Skip);
        v.scene(duration);
    }
    inspect(v, Command::StartDuel);
    check(v.start(), "Duel start");
    inspect(v, Command::None);
    v.track(80000, battle::Outcome::Win);
    inspect(v, Command::None);
    v.track(82000);
    checkOffers(v, reply);
    check(v.choose(saturday), "Slot");
    p = inspect(v, Command::Skip);
    if (saturday == Saturday::Jo) {
        v.scene(4000);
        inspect(v, Command::Skip);
    } else {
        check(p.role.starts_with(reply == Reply::Promise ? "NINA" : "BETO"), "Promise reaction");
    }
    v.skip();
    checkExit(v, borrowed);
    check(v.choose(radio ? Exit::Radio : borrowed ? Exit::LoadGear : Exit::SkipRadio), "Exit");
    p = inspect(v, Command::StartOpening);
    check(p.context.find(saturday == Saturday::Jo ? "R$ 220" : "R$ 360") != std::string::npos &&
              p.cash == (van ? "R$ 569" : "R$ 660") && !v.visit().openingPlayed(),
          "Premature cash");
    check(p.context.ends_with(saturday == Saturday::Jo ? "+3 de reputação" : "+8 de reputação") &&
              (p.detail.find("+3 de reputação") != std::string::npos) == radio &&
              (p.detail.find("pendente") != std::string::npos) == (borrowed && radio),
          "Wrong pending terms");
    check(v.finishOpening(), "Opening");
    if (borrowed) {
        p = inspect(v, Command::Skip);
        check(p.title == "FIM DA ABERTURA" && p.cash == (saturday == Saturday::Jo ? "R$ 880" : "R$ 1020"),
              "Stale balance");
        v.skip();
    }
    inspect(v, Command::None);
}

void earlyEndings(Reply reply, bool borrowed) {
    VisitSequence v(arrival(false), borrowed ? Amp::Jo : Amp::Own);
    v.skip();
    v.choose(reply);
    v.skip();
    v.start();
    for (auto outcome : {battle::Outcome::Win, battle::Outcome::Tie, battle::Outcome::Loss}) {
        auto early = v;
        early.track(22000, outcome);
        if (outcome == battle::Outcome::Tie)
            inspect(early, Command::None);
        else {
            if (outcome == battle::Outcome::Win) {
                checkOffers(early, reply);
                check(early.choose(Saturday::Band), "Early win booking");
            }
            checkExit(early, borrowed);
        }
    }
    v.track(82000, battle::Outcome::Loss);
    inspect(v, Command::Skip);
    v.skip();
    checkExit(v, borrowed);
}
} // namespace

int main() {
    try {
        for (auto route : {Arrival::Van, Arrival::BetoOwnAmp, Arrival::BetoLoan})
            for (auto reply : {Reply::Promise, Reply::InviteLia})
                for (auto slot : {Saturday::Jo, Saturday::Band})
                    for (bool radio : {false, true})
                        path(route, reply, slot, radio);
        for (auto reply : {Reply::Promise, Reply::InviteLia})
            for (bool loan : {false, true})
                earlyEndings(reply, loan);
        std::cout << "Betim scene OK: " << panels << " panels, " << metrics.size() << " labels, " << checks
                  << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
