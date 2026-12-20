#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

// Structural test of the real panel and row dispatch. The route test
// measures all strings separately with the game's GDI fonts.
namespace {
int checks = 0;
void check(bool ok, const char *what) {
    ++checks;
    if (!ok)
        throw std::runtime_error(what);
}
enum C { black, white, dim, cyan, yellow };
bool pad = false;
constexpr int menuArt = 0;
std::vector<std::string> favorChoices;
int selectedFavorRow = -1;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int, int, int, int, C) {
}
void tape(int, int, int, int) {
}
void txt(const std::string &, int, int, int, C, bool, int) {
}
void small(const std::string &, int, int, int, C, bool, int) {
}
void chip(int x, int y, int w, int h, const std::string &label, bool active, int size) {
    const auto index = int(favorChoices.size());
    check(x == 96 && y == 577 + 91 * index && w == 758 && h == 76 && size == 31, "Chip geometry");
    if (active)
        selectedFavorRow = index;
    favorChoices.push_back(label);
}
} // namespace

#include "../src/ui/sabara_favor.h"
#include "../src/career/betim_recap.h"

namespace {
using namespace career::betim;
using enum career::v1::Event;
using betimui::Command;
using betimui::Panel;
using events::Id;
using tour::sabara::Menu;
using tour::sabara::Page;

Panel inspect(const Menu &menu, Page page, int count) {
    const auto before = menu.history();
    const auto card = betimui::sabaraFavorPanel(menu);
    check(menu.page() == page && menu.count() == count && card.count() == count &&
              card.visible == (count != 0),
          "Panel visibility");
    for (bool controller : {false, true}) {
        pad = controller;
        for (int row = 0; row < 2; ++row) {
            favorChoices.clear();
            selectedFavorRow = -1;
            betimui::draw(card, row, controller ? 2 : 0);
            check(int(favorChoices.size()) == count && selectedFavorRow == (count ? row % count : -1),
                  "Focus");
            for (int i = 0; i < count; ++i)
                check(favorChoices[i] == card.buttons[i].text && !favorChoices[i].empty() &&
                          card.command(i) != Command::None,
                      "Displayed option");
        }
    }
    check(std::ranges::equal(before.events(), menu.history().events()) &&
              before.balance() == menu.history().balance(),
          "Drawing changed history");
    if (!count) {
        check(card.hit(96, 577) == Panel::noHit && card.hit(95, 773) == Panel::noHit,
              "Invisible clickable card");
        return card;
    }
    check(card.hit(96, 577) == 0 && card.hit(853, 652) == 0 && card.hit(95, 577) == Panel::noHit &&
              card.hit(96, 653) == Panel::noHit && card.hit(96, 668) == (count == 2 ? 1 : Panel::noHit) &&
              card.hit(853, 743) == (count == 2 ? 1 : Panel::noHit) && card.hit(96, 744) == Panel::noHit,
          "Row boundary");
    check(card.hit(95, 773) == Panel::back && card.command(Panel::back) == Command::Back &&
              card.move(0, -1) == count - 1 && card.move(count - 1, 1) == 0,
          "Back or movement");
    check(card.place.starts_with("SABARÁ") && card.cash == betimui::money(before.balance()) &&
              card.amp == (page == Page::Done ? "FAVOR A JÔ PAGO" : "FAVOR A JÔ PENDENTE"),
          "Location, cash or favour");
    return card;
}
} // namespace

int main() {
    try {
        constexpr std::array<career::itinerary::Record, 3> records{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        const career::itinerary::Plan plan(records);
        const auto band = Visit(plan.choose(career::itinerary::Transport::LeaveWithBeto))
                              .soundcheck(Amp::Jo)
                              .reply(Reply::PromiseSaturday)
                              .duel(Result::Won, Slot::Saturday)
                              .finishOpening()
                              .leave(Exit::Radio);
        const auto arrived = recap::evidence(plan, band)
                                 .record({Id::Contract, int(career::booking::Route::BeloHorizonte)})
                                 .record({Id::Depart});
        inspect(Menu(arrived), Page::Exit, 0);
        const auto paid = arrived.record({Id::Settlement});
        Menu menu(paid);
        const auto offer = inspect(menu, Page::Offer, 2);
        check(offer.context.find("Adiar") != offer.context.npos &&
                  offer.context.find("bancada") == offer.context.npos &&
                  offer.buttons[0].text == "REVISAR AJUDA A JÔ" &&
                  offer.buttons[1].text == "ADIAR E SAIR DO ENSAIO",
              "Offer order");
        check(!menu.choose(Panel::noHit) && !menu.choose(2) && menu.choose(offer.hit(96, 577)),
              "Open review");
        const auto confirm = inspect(menu, Page::Review, 2);
        check(confirm.buttons[0].text == "VOLTAR" && confirm.command(0) == Command::Back &&
                  confirm.buttons[1].text == "CONFIRMAR AJUDA A JÔ" && confirm.context.starts_with("LIA") &&
                  confirm.speech.find("quita o favor") != confirm.speech.npos &&
                  confirm.speech.find("bancada") == confirm.speech.npos,
              "Review order or promise");
        check(menu.choose(confirm.hit(96, 577)) && menu.history().visit()->owesJo(), "Back committed");
        inspect(menu, Page::Offer, 2);
        check(menu.choose(0) && menu.choose(confirm.hit(96, 668)) && !menu.choose(1), "Confirm twice");
        const auto done = inspect(menu, Page::Done, 1);
        check(done.buttons[0].text == "SAIR DO ENSAIO" && done.detail == offer.detail &&
                  done.context.find("não há compras") != done.context.npos && menu.choose(0),
              "Paid exit erased Lia");
        inspect(menu, Page::Exit, 0);
        inspect(Menu(menu.history()), Page::Exit, 0);
        std::cout << "Sabara favor UI OK: " << checks << " checks\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}