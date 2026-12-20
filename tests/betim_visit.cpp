#include "../src/stage/betim_visit.h"
#include <iostream>
#include <tuple>

namespace {
using namespace riffstorm::stage::betim;
using battle::Outcome;
using battle::Side;
namespace cb = career::betim;
using career::Choice;
using career::booking::Referral;
using career::booking::Route;
using career::itinerary::Plan;
using career::itinerary::Record;
using cb::Amp;
using cb::Exit;
using cb::Slot;
using cb::Visit;
using enum career::itinerary::Transport;
using enum career::v1::Event;

int checks = 0, paths = 0;

void check(bool ok, const char *what) {
    ++checks;
    if (!ok)
        throw std::runtime_error(what);
}

Visit van() {
    constexpr std::array<Record, 4> records{
        {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
    return Visit(Plan(records).choose(Van));
}

Visit beto() {
    constexpr std::array<Record, 3> records{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};
    return Visit(Plan(records).choose(LeaveWithBeto));
}

auto snapshot(const Visit &v) {
    return std::tuple{v.journey().chapter(),
                      v.journey().transport(),
                      v.amp(),
                      v.answer(),
                      v.initialResult(),
                      v.slot(),
                      v.openingPlayed(),
                      v.exitChoice(),
                      v.balance(),
                      v.reputation(),
                      v.ninaTrustDelta(),
                      v.hasBlueprint(),
                      v.owesJo(),
                      v.referral(),
                      v.date()};
}

void rejectConstruction(const Visit &source, std::optional<Amp> amp) {
    const auto before = snapshot(source);
    try {
        VisitSequence invalid(source, amp);
        (void)invalid;
    } catch (const std::invalid_argument &) {
        check(snapshot(source) == before, "Constructor changed source");
        return;
    }
    throw std::runtime_error("Invalid source accepted");
}

void enter(VisitSequence &v, Reply answer) {
    const auto before = snapshot(v.visit());
    check(!v.start() && !v.finishOpening() && !v.choose(answer) && !v.track(0) && !v.choose(Saturday::Jo) &&
              !v.choose(Exit::Radio),
          "Premature event");
    check(v.skip() && v.frame().prompt == Prompt::Reply && !v.skip(), "Bypassed backstage choice");
    v.pause(true);
    check(!v.choose(answer) && !v.scene(50000) && !v.skip(), "Pause lost");
    v.pause(false);
    check(!v.choose(Reply::Pending) && snapshot(v.visit()) == before, "Invalid reply mutated story");
    check(v.choose(answer) && !v.choose(answer), "Reply accepted twice");
    const bool promised = answer == Reply::Promise;
    check(v.frame().shot == (promised ? "BET-04" : "BET-03") &&
              v.visit().answer() == (promised ? cb::Reply::PromiseSaturday : cb::Reply::RehearseWithLia),
          "Story and soundcheck disagree");
    check(v.skip() && v.frame().prompt == Prompt::Start && !v.skip(), "Skipped confirmation");
    check(v.start() && !v.skip() && !v.scene(4000) && v.track(0), "Audio handoff");
}

void finish(VisitSequence &v, Exit choice) {
    check(v.frame().prompt == Prompt::Departure && !v.skip(), "Exit prompt missing");
    const auto before = snapshot(v.visit());
    const auto balance = v.visit().balance();
    const int pay = v.visit().slot() == Slot::Saturday ? 36000 : 22000;
    const auto wrong = v.sequence().borrowed() ? Exit::SkipRadio : Exit::LoadGear;
    check(!v.choose(wrong) && !v.choose(Exit(99)) && !v.finishOpening(), "Invalid exit");
    check(v.choose(choice) && !v.choose(choice) && v.pendingExit() == choice && !v.visit().exitChoice() &&
              v.readyForOpening(),
          "Exit not buffered");
    v.pause(true);
    check(!v.finishOpening() && !v.skip() && !v.scene(4000), "Paid during pause");
    v.pause(false);
    check(!v.skip() && !v.scene(4000) && !v.start() && snapshot(v.visit()) == before,
          "Paid or changed story before opening");
    check(v.finishOpening() && !v.readyForOpening() && !v.pendingExit() && v.visit().openingPlayed() &&
              v.visit().exitChoice() == choice && v.visit().balance() == balance + pay,
          "Opening not paid");
    const auto after = snapshot(v.visit());
    check(!v.finishOpening() && !v.choose(Exit::Radio) && !v.choose(Saturday::Band) &&
              !v.track(82000, Outcome::Loss),
          "Replayed payment");
    if (v.frame().prompt != Prompt::Results)
        check(v.scene(3999) && v.frame().shot == "BET-08" && v.scene(1), "Exit cut");
    check(v.frame().prompt == Prompt::Results && !v.skip() && !v.finishOpening() &&
              snapshot(v.visit()) == after,
          "Result changed after exit");
}

void branches() {
    for (auto route : {Arrival::Van, Arrival::BetoOwnAmp, Arrival::BetoLoan}) {
        const bool loan = route == Arrival::BetoLoan, bus = route == Arrival::Van;
        const auto source = bus ? van() : beto();
        const auto saved = snapshot(source);
        for (auto answer : {Reply::Promise, Reply::InviteLia})
            for (int ending = 0; ending < 3; ++ending)
                for (auto exit : {Exit::Radio, loan ? Exit::LoadGear : Exit::SkipRadio}) {
                    VisitSequence v(source, loan ? Amp::Jo : Amp::Own);
                    const auto &setup = v.sequence().route();
                    check(setup.guitar == (bus ? 2 : 1) && setup.promoted == !bus && setup.arrival == route &&
                              v.sequence().borrowed() == loan && v.visit().owesJo() == loan,
                          "Arrival projection");
                    enter(v, answer);
                    check(v.track(29000, Outcome::Playing, Side::Player) &&
                              v.frame().focus == Actor::Player &&
                              v.track(30000, Outcome::Playing, Side::Rival) && v.frame().focus == Actor::Jo,
                          "Reverse changed actor");
                    const bool loss = ending == 2, giveSaturday = ending != 0;
                    auto result = loss ? Outcome::Loss : Outcome::Win;
                    check(v.track(80000, result) && v.frame().shot == "BET-07" &&
                              !v.visit().initialResult() && !v.choose(Saturday::Jo) &&
                              !v.track(81000, Outcome::Tie),
                          "Unsettled tail");
                    check(v.track(81999) && !v.skip() && v.track(82000), "Wrong tail boundary");
                    if (loss) {
                        check(v.frame().focus == Actor::Jo && !v.choose(Saturday::Band), "Overrode loss");
                    } else {
                        check(v.frame().prompt == Prompt::Saturday && !v.skip() &&
                                  !v.choose(Saturday::Pending),
                              "Invalid Saturday");
                        check(v.choose(giveSaturday ? Saturday::Jo : Saturday::Band) &&
                                  !v.choose(Saturday::Jo),
                              "Slot accepted twice");
                    }
                    check(v.visit().slot() == (giveSaturday ? Slot::Sunday : Slot::Saturday) &&
                              v.visit().initialResult() == (loss ? cb::Result::Lost : cb::Result::Won) &&
                              v.visit().balance() == source.balance() && !v.visit().openingPlayed(),
                          "Wrong booking or duel paid");
                    check(!v.finishOpening() && v.skip(), "Skipped output choice");
                    finish(v, exit);
                    check(snapshot(source) == saved, "Original visit mutated");
                    ++paths;
                }
    }
    check(paths == 36, "Missing visit path");
}

void destinations() {
    VisitSequence div(van());
    enter(div, Reply::Promise);
    check(div.track(82000, Outcome::Win) && div.choose(Saturday::Jo) && div.skip(), "Divinopolis slot");
    finish(div, Exit::SkipRadio);
    check(div.visit().balance() == 78900 && div.visit().ninaTrustDelta() == 5 &&
              div.visit().referral() == Referral::Jo,
          "Promise lost");
    const auto festival = div.visit().buy(cb::Item::VolumePedal).choose(Route::Divinopolis).depart().settle();
    check(festival.balance() == 96900 && festival.settle().balance() == 96900, "Festival payout");
    rejectConstruction(festival, std::nullopt);

    const auto borrowed = beto().soundcheck(Amp::Jo);
    VisitSequence sete(borrowed);
    enter(sete, Reply::InviteLia);
    check(sete.track(82000, Outcome::Win) && sete.choose(Saturday::Band) &&
              sete.frame().focus == Actor::Beto && sete.skip(),
          "Sete Lagoas slot");
    finish(sete, Exit::Radio);
    check(sete.visit().balance() == 102000 && sete.visit().owesJo() && sete.visit().reputation() == 50 &&
              sete.visit().referral() == Referral::Beto,
          "Radio or debt lost");
    auto paid = sete.visit().choose(Route::SeteLagoas).depart().settle(150);
    check(paid.balance() == 131500 && paid.settle(150).balance() == 131500, "Audience paid twice");

    VisitSequence broken(borrowed);
    enter(broken, Reply::Promise);
    check(broken.track(82000, Outcome::Win) && broken.choose(Saturday::Band) &&
              broken.frame().focus == Actor::Nina && broken.skip(),
          "Broken promise cut");
    finish(broken, Exit::LoadGear);
    check(broken.visit().ninaTrustDelta() == -10 && broken.visit().liaWantsWrittenDeal() &&
              broken.visit().referral() == Referral::None && !broken.visit().owesJo(),
          "Broken promise was forgiven");
}

void interruptions() {
    rejectConstruction(van(), Amp::Jo);
    rejectConstruction(beto(), Amp(99));
    rejectConstruction(beto().soundcheck(Amp::Jo), Amp::Own);
    VisitSequence v(beto(), Amp::Jo);
    enter(v, Reply::InviteLia);
    const auto before = snapshot(v.visit());
    check(!v.track(-1) && v.track(32000) && !v.track(31999) && !v.track(40000, Outcome(99)) &&
              !v.track(40000, Outcome::Loss, Side(99)),
          "Invalid external event");
    v.pause(true);
    check(!v.track(82000, Outcome::Loss) && !v.start() && !v.skip() && v.sequence().songMs() == 32000,
          "Pause advanced");
    v.pause(false);
    for (auto result : {Outcome::Loss, Outcome::Win, Outcome::Tie}) {
        auto early = v;
        check(early.track(32001, result) && early.sequence().songMs() == 32001 &&
                  !early.track(82000, Outcome::Win),
              "Elimination jumped to song end");
        if (result == Outcome::Tie) {
            check(early.frame().prompt == Prompt::Results && snapshot(early.visit()) == before, "Early tie");
            continue;
        }
        if (result == Outcome::Win) {
            early.pause(true);
            check(!early.choose(Saturday::Band) && !early.skip(), "Early win bypassed pause");
            early.pause(false);
            check(early.choose(Saturday::Band), "Early win lost slot choice");
        }
        check(early.visit().slot() == (result == Outcome::Win ? Slot::Saturday : Slot::Sunday),
              "Elimination slot");
        finish(early, Exit::LoadGear);
    }
    check(v.track(80000, Outcome::Tie) && v.track(82000) && v.frame().prompt == Prompt::Results &&
              !v.finishOpening() && !v.choose(Saturday::Jo) && !v.choose(Exit::Radio) &&
              snapshot(v.visit()) == before,
          "Tie changed career");
    VisitSequence retry(v.visit());
    check(retry.skip() && retry.frame().shot == "BET-03" && !retry.choose(Reply::Promise) && retry.skip() &&
              retry.start() && snapshot(retry.visit()) == before,
          "Retry rewrote agreement");
}

void realMatch() {
    rhythm::Chart notes;
    for (int t = 16000; t < 80000; t += 500)
        notes.push_back({t, int(notes.size() % 5), 0});
    rhythm::Session player;
    player.reset(notes, 2);
    battle::Match<rhythm::Session> match(player, 100, 2019);
    VisitSequence v(van());
    enter(v, Reply::Promise);
    for (int t = 16000; t < 80000 && match.result() == Outcome::Playing; t += 311) {
        match.step(t, {});
        check(v.track(match.duel.time(), match.result(), match.duel.view(Side::Player).target),
              "Match did not advance presentation");
    }
    check(player.failed && match.result() == Outcome::Loss && v.visit().initialResult() == cb::Result::Lost &&
              v.visit().slot() == Slot::Sunday && v.sequence().songMs() < 80000,
          "Real early loss missing");
    finish(v, Exit::SkipRadio);
}
} // namespace

int main() {
    try {
        branches();
        destinations();
        interruptions();
        realMatch();
        std::cout << "Betim visit OK: " << paths << " branches, " << checks
                  << " checks, Div 96900, Sete 131500\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
