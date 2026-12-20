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
int repriseCanvas = 1600, titleWidth = 0, bodyWidth = 0, buttonWidth = 0, minFont = 100;
int px(int coord) {
    return (coord * repriseCanvas + 800) / 1600;
}
enum C { black, white, dim, cyan, yellow };
bool pad = false;
constexpr int menuArt = 0;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
// Record the source and destination passed to blit without creating textures.
struct SDL_Rect {
    int x, y, w, h;
};
namespace show {
struct {
    int bass = 1;
} artSet;
}
bool matte = false;
int stills = 0, sourceX = -1;
void blit(int texture, int x, int y, int w, int h, SDL_Rect *src) {
    check(matte && texture == show::artSet.bass && texture && src && sourceX == -1, "Unexpected bass draw");
    check((src->x == 60 || src->x == 504) && src->y == 235 && src->w == 208 && src->h == 180 &&
              src->x + src->w <= (src->x < 443 ? 443 : 887) && src->y + src->h <= 443,
          "Exposed the face or crossed a cell");
    check(w == 2 * src->w && h == 2 * src->h && px(x) > px(1082) && px(y) > px(430) &&
              px(x + w) < px(1550) && px(y + h) < px(854),
          "Stretched or clipped hand");
    sourceX = src->x;
    ++stills;
}
void box(int x, int y, int w, int h, C color) {
    if (x == 1082 && y >= 414) {
        check(color == black && y == 430 && w == 468 && h == 424 && px(y) - px(414) >= 12,
              "Focus covers the equipment card");
        for (const auto &label : labels)
            check(px(x) >= label.x + label.w || px(y) >= label.y + label.h, "Focus covers a label");
        matte = true;
    }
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
    check(minFont >= 14 && x >= 0 && y >= 0 && x + w <= repriseCanvas && y + h <= px(900),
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

#include "../src/ui/lia_focus.h"
#include "../src/career/betim_recap.h"

namespace {
using namespace career::betim;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using events::History;
using events::Id;
using enum career::v1::Event;
using betimui::offerSabaraReprise;
using betimui::Panel;
using betimui::sabaraReprisePanel;
using betimui::SabaraReview;
using tour::sabara::entry::project;

int valid = 0, skipped = 0;

void geometry(const Panel &p, int count) {
    check(p.count() == count && p.visible, "Card visibility");
    check(p.move(0, -1) == count - 1 && p.move(count - 1, 1) == 0 && p.hit(95, 773) == Panel::back &&
              p.hit(96, 577) == 0 && p.hit(853, 652) == 0 && p.hit(96, 653) == Panel::noHit &&
              p.hit(96, 668) == (count == 2 ? 1 : Panel::noHit) &&
              p.hit(853, 743) == (count == 2 ? 1 : Panel::noHit) && p.hit(96, 744) == Panel::noHit,
          "Focus, footer or row bounds");
    for (int canvas : {1600, 1280})
        for (bool controller : {false, true})
            for (int row = 0; row < count; ++row) {
                repriseCanvas = canvas;
                pad = controller;
                selectedY = -1;
                labels.clear();
                betimui::draw(p, row, controller ? 2 : 0);
                ++drawings;
                check(selectedY == p.buttons[row].bounds.y && labels.at(2).text == p.title &&
                          labels.at(3).text == p.role && labels.at(4).text == p.speech,
                      "Lost focus or heading");
                for (int i = 0; i < count; ++i)
                    check(labels.at(labels.size() - 2 - count + i).text == p.buttons[i].text, "Button order");
                check(labels[labels.size() - 2].text == (pad ? "CÍRCULO   VOLTAR" : "ESC   VOLTAR") &&
                          labels.back().text.find(pad ? "X para" : "Enter para") != std::string::npos,
                      "Input prompt");
            }
}

void focus(const SabaraReview &review, const tour::sabara::entry::View &entry) {
    using betimui::sabara_ui::bassPose;
    check(bassPose(-1, true) < 0 && bassPose(6000, false) < 0, "Outside the clip");
    int frames = 0;
    for (int t = 0; t < 6000; ++t) {
        check(bassPose(t, false) == 0, "F8 moved the hand");
        const int pose = bassPose(t, true);
        check(pose == 0 || pose == 1, "Invalid bass exposure");
        if ((t >= 1000 && t < 1500) || (t >= 3000 && t < 3500) || t >= 3880)
            check(pose == 0, "Attack during silence or decay");
        frames += pose;
    }
    check(frames == 6 * 125, "Wrong total attack time");
    for (int onset : {0, 500, 1500, 1750, 2000, 3500})
        check(bassPose(onset - 1, true) <= 0 && bassPose(onset, true) == 1 &&
                  bassPose(onset + 124, true) == 1 && bassPose(onset + 125, true) == 0,
              "Attack off the recorded beat");

    for (int canvas : {1600, 1280})
        for (bool moving : {false, true})
            for (int ms : {-1, 0, 124, 125, 500, 1000, 1500, 1750, 2000, 2999, 3000, 3499, 3500,
                           3625, 3879, 3880, 5999, 6000}) {
                repriseCanvas = canvas;
                matte = false;
                sourceX = -1;
                labels.clear();
                betimui::drawLiaFocus(review, entry, ms, 0, 0, moving);
                if (ms < 0 || ms >= 6000) {
                    check(!matte && sourceX == -1 && labels.empty(), "Focus outside playback");
                    continue;
                }
                const auto card = sabaraReprisePanel(review, entry, ms, true);
                check(matte && sourceX == (bassPose(ms, moving) ? 504 : 60) &&
                          labels.at(2).text == card.title && selectedY == 577,
                      "Title, picking hand and stop control lost sync");
            }
    show::artSet.bass = 0;
    labels.clear();
    matte = false;
    sourceX = -1;
    betimui::drawLiaFocus(review, entry, 3500, 0, 0, true);
    check(!matte && sourceX == -1 && labels.at(2).text == "ENTRA A BANDA", "Missing atlas lost the card");
    show::artSet.bass = 1;
}

void hidden(const SabaraReview &review, const tour::sabara::entry::View &entry) {
    labels.clear();
    matte = false;
    sourceX = -1;
    betimui::drawLiaFocus(review, entry, 3500, 0, 0, true);
    check(!matte && sourceX == -1 && labels.empty(), "Drew a hand without a confirmed memory");
    const auto original = review.panel();
    auto p = original;
    check(!offerSabaraReprise(p, review, entry, true) && p.count() == original.count() &&
              p.buttons[0].text == original.buttons[0].text && p.buttons[1].text == original.buttons[1].text,
          "Offered a rehearsal out of context");
    for (int ms : {0, 3000, 3500, 5999}) {
        const auto empty = sabaraReprisePanel(review, entry, ms, true);
        check(!empty.visible && !empty.count() && empty.hit(96, 577) == Panel::noHit, "Invalid playback");
    }
}
void unavailable(const History &h, const std::optional<festival::Record> &memory = {}) {
    SabaraReview review(h, memory);
    if (!review.finished())
        check(review.skip(), "Reach summary");
    hidden(review, project(h, memory));
    ++skipped;
}

void listen(const History &h, const festival::Record &memory) {
    const auto before = h;
    const auto band = h.visit().value();
    const auto entry = project(h, memory);
    SabaraReview review(h, memory);
    hidden(review, entry); // Page one still has its own skip action.
    check(review.skip() && review.atSummary(), "Jump to summary");
    auto summary = review.panel();
    if (band.owesJo())
        betimui::route::choice(summary, 0, "CONVERSAR COM JÔ");
    else if (band.hasConnector())
        betimui::route::choice(summary, 0, "FALAR COM A OUTRA BANDA");
    const auto first = summary.buttons[0];
    check(!offerSabaraReprise(summary, review, entry, false) && summary.count() == 1, "Audio unavailable");
    auto occupied = summary;
    betimui::route::choice(occupied, 1, "OUTRA ESCOLHA");
    check(!offerSabaraReprise(occupied, review, entry, true) && occupied.buttons[1].text == "OUTRA ESCOLHA",
          "Clobbered row");
    check(offerSabaraReprise(summary, review, entry, true) && summary.buttons[0].text == first.text &&
              summary.buttons[0].action == first.action &&
              summary.buttons[1].text == "OUVIR A PASSAGEM COM LIA    /    6 S",
          "Original action or duration lost");
    geometry(summary, 2);
    if (valid == 0)
        focus(review, entry);
    check(!sabaraReprisePanel(review, entry, 0, false).visible &&
              !sabaraReprisePanel(review, entry, 3550, false).visible,
          "Mute or interrupted clip left a panel");
    for (int ms : {-1, 6000, 6001})
        check(!sabaraReprisePanel(review, entry, ms, true).visible, "Before or after audio");
    constexpr std::pair<int, const char *> boundaries[]{
        {0, "SÓ O BAIXO"},      {1000, "SÓ O BAIXO"},    {2999, "SÓ O BAIXO"},    {3000, "TRÊS VAZIO"},
        {3499, "TRÊS VAZIO"},   {3500, "ENTRA A BANDA"}, {3879, "ENTRA A BANDA"}, {3880, "FIM DA FRASE"},
        {5999, "FIM DA FRASE"}, {0, "SÓ O BAIXO"}};
    for (const auto &[ms, title] : boundaries) {
        const auto card = sabaraReprisePanel(review, entry, ms, true);
        check(card.title == title && card.role == "LIA   /   BAIXO" &&
                  card.speech.find("Divinópolis") != std::string::npos && card.place == summary.place &&
                  card.amp == summary.amp && card.cash == summary.cash && card.guitar == summary.guitar &&
                  card.stats == summary.stats && card.notice == summary.notice,
              "Count, speaker or band details");
        check(card.context == entry.countIn &&
                  (card.context.find("pedal") != std::string::npos) == band.hasPedal() &&
                  card.context.find("quatro") != std::string::npos,
              "Wrong count-in or equipment");
        const auto story = card.speech + card.continuation + card.context + card.detail;
        check(story.find("bis") == std::string::npos && story.find("convite") == std::string::npos &&
                  card.buttons[0].text == "PARAR E VOLTAR" && card.command(0) == betimui::Command::Back,
              "Invented encore or missing stop");
        geometry(card, 1);
    }
    check(review.atSummary() && review.panel().count() == 1 &&
              std::ranges::equal(h.events(), before.events()) && h.balance() == before.balance() &&
              project(h, memory) == entry,
          "Playback changed the visit");
    check(review.back() && !review.atSummary(), "Review skip origin lost");
    hidden(review, entry);
    check(review.skip() && review.choose(0) && review.finished(), "Original exit unavailable");
    hidden(review, entry);
    ++valid;
}

History table(const Plan &plan, Amp source, Exit departure, Slot slot = Slot::Sunday) {
    const auto v = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                       .soundcheck(source)
                       .reply(Reply::PromiseSaturday)
                       .duel(Result::Won, slot)
                       .finishOpening()
                       .leave(departure);
    return recap::evidence(plan, v);
}

void visit(const Plan &plan) {
    auto arrival = [](const History &h) {
        return h.record({Id::Contract, int(Route::Divinopolis)}).record({Id::Depart});
    };
    const auto own = table(plan, Amp::Own, Exit::Radio);
    const auto guest = table(plan, Amp::Jo, Exit::Radio);
    const auto gear = table(plan, Amp::Jo, Exit::LoadGear).record({Id::Pedal}).record({Id::Connector});
    unavailable(History(plan));
    unavailable(own);
    for (const auto &start : {own, guest, gear}) {
        const auto trip = arrival(start);
        const auto session = festival::Session(trip);
        const auto extra = session.choose(festival::Choice::ExtraLia).record();
        const auto paid = trip.record({Id::Settlement});
        unavailable(trip, extra);
        unavailable(paid);
        listen(paid, extra);
        if (paid.visit()->owesJo()) {
            listen(paid.record({Id::Reunion}), extra);
            const auto setup = session.choose(festival::Choice::HelpJo);
            const auto after = setup.history().record({Id::Settlement});
            unavailable(after, setup.record());
            unavailable(after, extra);
            unavailable(arrival(own).record({Id::Settlement}), extra);
        }
    }
    const auto broken = table(plan, Amp::Own, Exit::Radio, Slot::Saturday);
    unavailable(broken.record({Id::Contract, int(Route::BeloHorizonte)})
                    .record({Id::Depart})
                    .record({Id::Settlement}));
    unavailable(gear.record({Id::Contract, int(Route::Decline)}));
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
        visit(plan);
    std::cout << valid << " confirmed, " << stills << " hand poses, " << skipped << " unavailable, " << drawings << " layouts, " << checks
              << " checks, " << cache.size() << " labels. Widths " << titleWidth << "/760 title, "
              << bodyWidth << "/754 body, " << buttonWidth << "/746 button, min font " << minFont << " px\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
