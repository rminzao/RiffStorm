#include "../src/game/garage_label.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>
#include <type_traits>

namespace {
using namespace tour::garage;
using career::betim::events::Id;
using career::booking::Route;
using label::Menu;
using label::Page;
constexpr std::array cuts{Cut::ShortNoLongSolo, Cut::LongFullSolo};
const std::array<std::string, 1> catalog{"Asfalto"};
static_assert(!std::is_copy_constructible_v<Menu>);
static_assert(std::is_same_v<decltype(std::declval<Menu &>().room()), const Controller &>);

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
void reject(auto action) {
    try {
        action();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Unexpected garage label transition");
}

History desk() {
    using namespace career;
    using namespace career::betim;
    using enum v1::Event;
    constexpr std::array<itinerary::Record, 3> seed{
        {{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    const itinerary::Plan plan(seed);
    const auto opening = Visit(plan.choose(itinerary::Transport::LeaveWithBeto))
                             .soundcheck(Amp::Jo)
                             .reply(Reply::PromiseSaturday)
                             .duel(Result::Won, Slot::Saturday)
                             .finishOpening()
                             .leave(Exit::Radio);
    return recap::evidence(plan, opening);
}

void unchanged(const Menu &m, const History &refused) {
    const auto visit = m.history().visit().value();
    const auto date = visit.date().value();
    check(std::ranges::equal(refused.events(), m.history().events()) &&
              m.history().balance() == refused.balance() &&
              visit.reputation() == refused.visit()->reputation() && visit.owesJo() &&
              visit.liaWantsWrittenDeal() && date.route() == Route::Decline && !date.departed() &&
              !date.receipt() && !visit.invitedByLia() && !visit.hasPracticeRecording(),
          "Label changed the history or sent the tape");
}

int duration(Cut cut) {
    return tour::arrangement::milliseconds(bounds(cut).outputFrames());
}

// Synthetic chart. Only a real bound room may authorize this cut.
void finish(Menu &m, const Attempt &take, rhythm::Session &game) {
    const int end = duration(take->cut);
    game.reset({{1000, 1, 450}}, 2);
    m.bind(take, game);
    game.step(1000, {false, true});
    check(!m.report(take, "Asfalto", game, end, end, false) && !m.review(), "Sustain became a label");
    game.step(1450, {});
    check(!m.report(take, "Asfalto", game, end - 1, end, false) &&
              !m.report(take, "Asfalto", game, end, end, true) && !m.candidate() && !m.review(),
          "Interrupted or live audio became a label");
    check(m.report(take, "Asfalto", game, end, end, false) && m.room().phase() == Phase::Finished &&
              m.page() == Page::Results && m.candidate() == take->cut && m.canReview() && !m.choose(1),
          "Final take was not ready for a separate review");
}

void replace(const History &refused, Cut first, Cut next) {
    Menu m(refused);
    rhythm::Session game;
    check(!m.review() && !m.separated() && !m.candidate(), "Empty room has a label");
    const auto original = m.start(first, catalog);
    finish(m, original, game);
    check(m.review() && m.page() == Page::Review && m.count() == 2 && !m.review() && !m.choose(-1) &&
              !m.choose(2) && m.choose(0) && !m.separated() && m.canReview(),
          "Review navigation committed a label");
    check(m.review() && m.choose(1) && m.page() == Page::Separated && m.count() == 1 &&
              m.separated() == first && !m.choose(1) && m.choose(0) && !m.review(),
          "First label was duplicated or lost");
    unchanged(m, refused);

    if (first != next)
        check(m.back() && m.room().phase() == Phase::Ready && !m.candidate(), "Could not switch cut");
    const auto replacement = first == next ? m.repeat(catalog) : m.start(next, catalog);
    check(replacement != original && !m.review() && !m.candidate() && m.separated() == first,
          "Another take replaced the tape before confirmation");
    const int end = duration(next);
    reject([&] { m.report(original, "Asfalto", game, end, end, false); });
    finish(m, replacement, game);
    check(m.review() && m.back() && m.separated() == first && !m.choose(1) && m.review() && m.choose(1) &&
              m.separated() == next && m.back() && !m.canReview(),
          "Replacement did not require explicit confirmation");
    unchanged(m, refused);
    check(m.exit() && m.finished() && !m.separated() && !m.candidate() && !m.choose(1) && !m.exit(),
          "Closed garage retained a tape");
    unchanged(m, refused);
}

void incomplete(const History &refused) {
    Menu m(refused), other(refused);
    rhythm::Session game;
    auto take = m.start(cuts[0], catalog);
    const auto foreign = other.start(cuts[0], catalog);
    finish(other, foreign, game);
    const int end = duration(cuts[0]);
    reject([&] { m.report(foreign, "Asfalto", game, end, end, false); });
    reject([&] { m.report(take, "Asfalto", game, end, end, false); });
    check(!m.review() && !m.candidate(), "A different room supplied the label");
    m.cancel(take);
    check(!m.review() && !m.separated(), "Cancellation set aside a tape");

    take = m.start(cuts[1], catalog);
    finish(m, take, game);
    check(m.review() && m.choose(1) && m.back() && m.back(), "Could not keep the full take");
    take = m.start(cuts[0], catalog);
    rhythm::Chart hard;
    for (int t = 1000; t < 4000; t += 200)
        hard.push_back({t, 0, 0});
    game.reset(hard, 2);
    m.bind(take, game);
    game.step(5000, {});
    check(m.report(take, "Asfalto", game, 5000, end, true) && m.room().phase() == Phase::Failed &&
              !m.review() && !m.candidate() && !m.choose(1) && m.separated() == cuts[1],
          "Failure replaced the saved local choice");
    finish(m, m.repeat(catalog), game);
    check(m.review() && m.exit() && !m.separated() && !m.choose(1), "Exit confirmed a pending review");
    unchanged(m, refused);
}
} // namespace

int main() {
    try {
        const auto table = desk();
        reject([&] { (void)Menu(table); });
        reject([&] { (void)Menu(table.record({Id::DeclineDario})); });
        reject([&] { (void)Menu(table.record({Id::Contract, int(Route::BeloHorizonte)})); });
        const auto refused = table.record({Id::Contract, int(Route::Decline)});
        for (auto first : cuts)
            for (auto second : cuts)
                replace(refused, first, second);
        incomplete(refused);
        std::cout << "Garage label OK: four cut pairs, retries, review, failure, cancellation, foreign "
                     "attempt, history intact\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}