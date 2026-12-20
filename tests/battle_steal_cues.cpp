// Offline probes of the real draw calls, with the fonts and palette from ui.h.
#include "../src/battle/charge_transfer.h"
#include <cmath>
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
int checks = 0, drawings = 0;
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

struct C {
    int r, g, b, a = 255;
};
constexpr C white{255, 241, 208}, black{12, 11, 12}, cyan{0, 232, 248}, yellow{255, 205, 0};

C alpha(C c, int a) {
    c.a = a;
    return c;
}

double luminance(C c) {
    auto linear = [](int v) {
        const auto s = v / 255.;
        return s <= .04045 ? s / 12.92 : std::pow((s + .055) / 1.055, 2.4);
    };
    return .2126 * linear(c.r) + .7152 * linear(c.g) + .0722 * linear(c.b);
}
struct Rect {
    int x, y, w, h;
};
std::vector<Rect> labels;
Rect panel{};
double background = 0, minText = 100;
int boxes = 0;
std::vector<std::string> textRows;
void box(int x, int y, int w, int h, C c) {
    check(++boxes == 1 && x > 1136 && y > 147 && x + w <= 1582 && y + h < 474,
          "Logo, song, highway or caption overlap");
    panel = {x, y, w, h};
    // White behind the overlay is the least favourable stage for bright text.
    const auto blend = [&](int value) { return 255 - c.a * (255 - value) / 255; };
    background = luminance({blend(c.r), blend(c.g), blend(c.b)});
}
void inside(Rect r, C c) {
    check(boxes && r.x >= panel.x && r.y >= panel.y && r.x + r.w <= panel.x + panel.w &&
              r.y + r.h <= panel.y + panel.h,
          "Mark outside panel");
    minText = std::min(minText, (luminance(c) + .05) / (background + .05));
    check(c.a == 255 && minText >= 4.5, "Low contrast on a bright stage");
    for (const auto &o : labels)
        check(r.x + r.w <= o.x || r.y + r.h <= o.y || o.x + o.w <= r.x || o.y + o.h <= r.y, "Text collision");
}
void txt(const std::string &s, int x, int y, int size, C c, bool center, int maxW, bool heavy = true) {
    const auto [w, h] = measure(s, size, heavy);
    if (w > maxW)
        throw std::runtime_error(s + " too wide " + std::to_string(w) + " > " + std::to_string(maxW));
    const Rect rect{x - (center ? w / 2 : 0), y - h / 2, w, h};
    inside(rect, c);
    textRows.push_back(s);
    labels.push_back(rect);
}
void small(const std::string &s, int x, int y, int size, C c, bool center, int maxW) {
    txt(s, x, y, size, c, center, maxW, false);
}
} // namespace

#include "../src/ui/steal_cues.h"

namespace {
using namespace battle;
using showduel::StealCue;
using showduel::stealCue;
void layout(const StealCue &cue) {
    boxes = 0;
    labels.clear();
    textRows.clear();
    showduel::drawStealCue(cue);
    if (!cue.visible()) {
        check(boxes == 0 && textRows.empty(), "Hidden receipt drawn");
        return;
    }
    ++drawings;
    check(boxes == 1 && labels.size() == 8 && textRows[0] == cue.title && textRows[1] == cue.detail,
          "Panel layout");
    for (int i = 0; i < 2; ++i)
        check(textRows[2 + 3 * i] == (i ? "JÔ" : "VOCÊ") &&
                  textRows[3 + 3 * i] ==
                      std::to_string(cue.balances[i]) + " / " + std::to_string(Duel::maxCharges) &&
                  textRows[4 + 3 * i] == cue.change[i],
              "Charge row mismatch");
}
void hidden(const StealCue &cue) {
    check(cue == StealCue{}, "Stale card");
    layout(cue);
}

using Refund = ChargeRefund;
using Result = TransferResult;
int refunds = 0, doubleRefunds = 0, limits = 0;
void receipt(Arrangement version, int round, ChargeBalances bank, Defense defense, bool interrupted) {
    const auto payer = round % 2 ? Side::Player : Side::Rival;
    const auto at = Duel::introMs + round * Duel::roundMs + Duel::impactAt;
    Duel duel({}, {}, Duel::rounds(version));
    ChargeTransfer transfer(version);
    const auto r = transfer.settle(at, payer, defense, bank, interrupted);
    check(r && duel.advance(at - 1), "Valid settlement");
    hidden(stealCue(r, duel));
    check(duel.advance(at), "Impact");
    hidden(stealCue(std::nullopt, duel));
    const auto before = duel.view(payer);
    const auto cue = stealCue(r, duel);
    check(cue.visible() && cue.balances == bank.total && before == duel.view(payer),
          "Display changed charges");
    layout(cue);
    if (r->result == Result::Moved) {
        const int victim = int(r->victim);
        check(cue.title == (defense == Defense::Reverse ? "ROUBO DEVOLVIDO" : "CARGA ROUBADA") &&
                  cue.change[victim] == "−1 carga" && cue.change[1 - victim] == "+1 carga" &&
                  cue.detail.starts_with(victim ? "Você recebeu" : "Jô recebeu"),
              "Direction or quantity");
    } else {
        for (auto s : cue.change)
            check(!s.starts_with("−") && !s.starts_with("-"), "Cancellation displayed a loss");
        if (r->result == Result::Blocked || r->result == Result::Interrupted) {
            check(cue.title == (interrupted ? "ROUBO INTERROMPIDO" : "ROUBO BLOQUEADO") &&
                      cue.change[0] == "Sem transferência" && cue.change[1] == cue.change[0],
                  "Interruption or block");
        } else {
            check(cue.title == "ROUBO CANCELADO" &&
                      cue.detail.find(r->result == Result::Full ? "limite" : "carga livre") !=
                          cue.detail.npos,
                  "Cancellation reason");
            int returned = 0;
            for (int i = 0; i < 2; ++i) {
                const auto status = i == int(payer) ? r->attackRefund : r->reverseRefund;
                check(cue.change[i] == (status == Refund::AtCap      ? "No limite"
                                        : status == Refund::Returned ? "Reembolso +1"
                                                                     : "Sem transferência"),
                      "Refund applied to wrong side");
                returned += int(status == Refund::Returned);
                limits += int(status == Refund::AtCap);
            }
            refunds += int(returned == 1);
            doubleRefunds += int(returned == 2);
        }
    }
    duel.pause();
    hidden(stealCue(r, duel));
    duel.resume();
    check(duel.advance(at + 3999) && stealCue(r, duel) == cue, "Receipt cut short");
    auto failed = duel;
    check(failed.fail(payer), "End duel early");
    hidden(stealCue(r, failed));
    check(duel.advance(at + 4000), "Close receipt");
    hidden(stealCue(r, duel));
    if (round + 1 < Duel::rounds(version)) {
        check(duel.advance(at + Duel::roundMs), "Next round");
        hidden(stealCue(r, duel));
    }
    check(duel.advance(duel.end()), "End duel");
    hidden(stealCue(r, duel));
}
} // namespace

int main() {
    try {
        for (auto version : {Arrangement::Rehearsal, Arrangement::Stage})
            for (int round = 0; round < Duel::rounds(version); ++round)
                for (int left = 0; left <= Duel::maxCharges; ++left)
                    for (int right = 0; right <= Duel::maxCharges; ++right)
                        for (int a = 0; a <= left; ++a)
                            for (int b = 0; b <= right; ++b) {
                                const ChargeBalances balance{{left, right}, {a, b}};
                                for (auto defense : {Defense::None, Defense::Block, Defense::Reverse})
                                    receipt(version, round, balance, defense, false);
                                receipt(version, round, balance, Defense::None, true);
                            }
        check(refunds && doubleRefunds && limits && drawings == 864, "Refund coverage");
        std::cout << "Steal receipts OK: " << drawings << " layouts, " << cache.size() << " metrics, "
                  << refunds << " single, " << doubleRefunds << " paired, " << limits << " caps, " << minText
                  << " contrast, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}