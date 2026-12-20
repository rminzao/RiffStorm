// Follow the public cards, pre-launch copy and song cues with the same
// independent choices the player can make. No SDL, artwork, audio or save.
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
int checks = 0, routes = 0, pickups = 0;
void check(bool ok, const char *message) {
    ++checks;
    if (!ok)
        throw std::runtime_error(message);
}

enum C { black, white, dim, cyan, yellow };
bool pad = false;
constexpr int menuArt = 0;
std::vector<std::string> labels;
std::string activeBeat;
C alpha(C c, int) {
    return c;
}
void blit(int) {
}
void box(int, int, int, int, C) {
}
void tape(int, int, int, int) {
}
void chip(int, int, int, int, const std::string &, bool, int) {
}
void txt(const std::string &s, int, int, int, C tint, bool, int) {
    labels.push_back(s);
    if (tint == black)
        activeBeat = s;
}
void small(const std::string &s, int x, int y, int size, C tint, bool center, int limit) {
    txt(s, x, y, size, tint, center, limit);
}
} // namespace

#include "../src/ui/betim_route.h"
#include "../src/ui/betim_cues.h"

namespace {
namespace cb = career::betim;
using namespace riffstorm::stage::betim;
using namespace career::itinerary;
using enum career::v1::Event;
using betimui::Command;
using betimui::Panel;

Plan chapter(career::Choice choice, int guitar) {
    std::vector<Record> records{{Decision, int(choice)}, {Garage, 80}};
    if (guitar == 2)
        records.push_back({Upgrade, career::upgradeCost});
    records.push_back({Club, 90});
    return Plan(records);
}

struct Continuity {
    std::string_view guitar;
    Arrival arrival;
    bool promoted;
    career::booking::Cents cash;

    void checkVisit(const VisitSequence &v) const {
        const auto &shots = v.sequence();
        const bool loan = arrival == Arrival::BetoLoan;
        check(shots.route().mode == Mode::Career && shots.route().promoted == promoted &&
                  shots.route().arrival == arrival && shots.instrument() == guitar &&
                  shots.route().guitar == v.visit().journey().chapter().guitar,
              "Stage loadout drifted");
        check(shots.borrowed() == loan && v.visit().amp() == (loan ? cb::Amp::Jo : cb::Amp::Own),
              "Amp changed at a cut");
        check(v.visit().balance() == cash && !v.visit().slot() && !v.visit().openingPlayed(),
              "Premature booking or second fare");
    }
    Panel card(const VisitSequence &v) const {
        checkVisit(v);
        const auto p = betimui::panel(v);
        check(p.visible && p.guitar == guitar && p.cash == betimui::money(cash) &&
                  p.amp == (arrival == Arrival::BetoLoan ? "AMPLIFICADOR DE JÔ" : "AMPLIFICADOR DA BANDA"),
              "Equipment label changed");
        labels.clear();
        betimui::draw(p, 0);
        check(std::ranges::count(labels, guitar) >= 1 && std::ranges::count(labels, p.amp) == 1 &&
                  !betimui::highwayCue(v.sequence(), true).visible(),
              "Wrong layer before song");
        return p;
    }
};

void enter(VisitSequence &take, const Continuity &continuity, Reply response, bool skip) {
    const bool invite = response == Reply::InviteLia;
    const auto opening = continuity.card(take);
    check(opening.command(0) == Command::Skip && take.frame().shot == "BET-01", "Soundcheck");
    if (skip) {
        check(take.skip(), "Skip to dressing room");
    } else {
        check(take.scene(3000) && continuity.card(take).speech == continuity.guitar, "First guitar");
        check(take.scene(7000), "Nina's line");
        const auto line = continuity.card(take);
        check(line.role.starts_with("NINA") &&
                  line.speech.find(continuity.promoted ? "cartaz" : "Segura") != std::string::npos,
              "Nina remembered the transport instead of the garage choice");
        check(take.scene(3000), "Reach decision");
    }
    const auto prompt = continuity.card(take);
    const int row = prompt.hit(100, invite ? 670 : 580);
    check(take.frame().focus == Actor::Nina && prompt.role.starts_with("JÔ") &&
              prompt.command(row) == (invite ? Command::InviteLia : Command::Promise) && !take.skip() &&
              !take.start() && !take.visit().answer(),
          "Prompt ownership or auto-selection");
    check(take.choose(response) && !take.choose(invite ? Reply::Promise : Reply::InviteLia), "Answer");
    check(take.visit().answer() == (invite ? cb::Reply::RehearseWithLia : cb::Reply::PromiseSaturday),
          "Answer lost between visit and sequence");
    if (invite) {
        check(take.frame().focus == Actor::Lia &&
                  continuity.card(take).speech.find("baixo") != std::string::npos,
              "Lia lost her bass");
        check(take.scene(4000) && take.frame().focus == Actor::Player &&
                  continuity.card(take).speech == continuity.guitar,
              "Instrument switched on answer");
        check(take.scene(2000), "To call");
    }
    check(take.frame().shot == "BET-04" && take.frame().focus == Actor::Jo && !take.start(), "Wrong call");
    if (skip)
        check(take.skip(), "Skip to stage");
    else {
        check(take.scene(3000) && take.frame().focus == Actor::Nina, "Nina's response");
        check(take.scene(2000) && take.frame().focus == Actor::Jo, "Jo's handoff");
        check(take.scene(2000), "End of call");
    }
    const auto start = continuity.card(take);
    check(start.command(start.hit(100, 580)) == Command::StartDuel && !take.track(0) && !take.scene(150) &&
              !take.skip(),
          "Audio started before the button");
}

void countIn(VisitSequence &take, const Continuity &continuous, Reply reply) {
    constexpr std::array names{"1", "2", "VAZIO", "4"};
    for (int ms : {0, 500, 1000, 1499, 1500, 1999, 2000}) {
        check(take.track(ms), "Song time rejected");
        continuous.checkVisit(take);
        const auto &seq = take.sequence();
        check(seq.reply() == reply && seq.songMs() == ms && seq.playing(), "Wrong launch checkpoint");
        const auto f = take.frame();
        check(f.camera == Camera::Game && f.prompt == Prompt::None && !betimui::panel(take).visible,
              "Scene still in front of the highway");
        for (bool moving : {true, false}) {
            labels.clear();
            activeBeat.clear();
            betimui::draw(betimui::panel(take), 0);
            const auto cue = betimui::highwayCue(seq, moving);
            betimui::drawCue(cue);
            if (ms == 2000) {
                check(f.shot == "BET-06" && !cue.visible() && labels.empty(), "Count masked first attack");
            } else {
                check(f.shot == "BET-05" && f.focus == Actor::Nina && activeBeat == names[ms / 500] &&
                          labels.size() == 5 && labels.front().starts_with("NINA") &&
                          (moving || !cue.underline),
                      "Wrong count owner, beat or movement");
            }
        }
        if (ms == 1000) {
            take.pause(true);
            check(!take.track(1500) && !take.skip() && seq.songMs() == 1000 &&
                      take.frame().count == Count::Rest,
                  "Pause consumed the rest");
            take.pause(false);
        }
    }
    ++pickups;
}

void perform(career::Choice choice, int guitar, Arrival arrival, Reply response, bool skip) {
    const auto origin = chapter(choice, guitar);
    const auto before = origin.chapter();
    const auto trip = betimui::transportPanel(origin);
    const bool van = arrival == Arrival::Van, loan = arrival == Arrival::BetoLoan;
    const int ride = trip.hit(100, van ? 580 : 670);
    check(ride == (van ? 0 : 1), "Transport button");
    const cb::Visit gate(origin.choose(ride ? Transport::LeaveWithBeto : Transport::Van));
    const auto amp = betimui::ampPanel(gate);
    const int cabinet = amp.hit(100, loan ? 670 : 580);
    const Continuity expected{guitar == 2 ? "Guitarra 02 · Captador duplo"
                                          : "Guitarra 01 · Seis cordas usadas",
                              arrival, choice == career::Choice::Promote, gate.balance()};
    check(cabinet == (loan ? 1 : 0) && amp.guitar == expected.guitar && trip.guitar == expected.guitar &&
              amp.role.starts_with(van ? "NINA" : "JÔ"),
          "First speaker, cabinet or guitar");
    VisitSequence prompt(gate, cabinet ? cb::Amp::Jo : cb::Amp::Own);
    enter(prompt, expected, response, skip);

    // launch() starts a copy. A failed load discards it without touching
    // the live prompt. A replay restores the committed frame, not the answer menu.
    {
        auto cancelled = prompt;
        check(cancelled.start() && cancelled.track(1000), "Discarded attempt");
    }
    check(expected.card(prompt).command(0) == Command::StartDuel, "An aborted load consumed the prompt");
    auto live = prompt;
    check(live.start(), "Stage button");
    const auto soundcheck = live;
    countIn(live, expected, response);
    check(live.track(82000, battle::Outcome::Tie) && live.frame().prompt == Prompt::Results &&
              !live.visit().initialResult() && !live.visit().slot(),
          "Tie reassigned the booking");
    live = soundcheck;
    check(live.sequence().songMs() == 0 && !live.start() && !live.skip() && !live.choose(response),
          "Stale cue or repeated choice");
    countIn(live, expected, response);
    check(origin.chapter() == before && !origin.transport() && !gate.amp() && !gate.answer(),
          "Original chapter or arrival mutated");
    ++routes;
}
} // namespace
int main() try {
    for (auto choice : {career::Choice::Rehearse, career::Choice::Promote})
        for (int guitar : {1, 2})
            for (auto arrival : {Arrival::Van, Arrival::BetoOwnAmp, Arrival::BetoLoan})
                for (auto answer : {Reply::Promise, Reply::InviteLia})
                    for (bool skip : {false, true})
                        perform(choice, guitar, arrival, answer, skip);
    check(routes == 48 && pickups == 96, "Continuity matrix incomplete");
    std::cout << "Betim continuity: " << routes << " routes, " << pickups << " count-ins, " << checks
              << " checks\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
