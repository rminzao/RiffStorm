#include "../src/stage/betim_sequence.h"
#include <iostream>
#include <limits>

namespace {
using namespace riffstorm::stage::betim;
int checks = 0, careerPaths = 0;

void check(bool ok, const char *what) {
    ++checks;
    if (!ok)
        throw std::runtime_error(what);
}

void shot(const Sequence &s, std::string_view id, Camera camera, Actor focus) {
    const auto f = s.frame();
    check(f.shot == id && f.camera == camera && f.focus == focus && !f.plan().empty(), "Wrong shot");
    if (camera == Camera::Game || id == "BET-07")
        check(f.caption.empty(), "Speech during music");
    else
        check(!f.caption.empty(), "Missing caption");
}

void cut(Sequence &s, int duration, std::string_view id, Camera camera, Actor focus) {
    shot(s, id, camera, focus);
    check(s.frame().prompt == Prompt::None && !s.playing(), "Cut during input");
    check(s.scene(duration - 1), "Cut ended early");
    shot(s, id, camera, focus);
    check(s.scene(1), "Missed boundary");
}

void held(Sequence &s, Prompt prompt) {
    const auto elapsed = s.sceneMs();
    check(s.frame().prompt == prompt && !s.skip() && !s.scene(999999) && !s.track(82000, Result::Win) &&
              s.sceneMs() == elapsed,
          "Advanced past mandatory choice");
}

void begin(Sequence &s, Reply reply) {
    check(!s.choose(reply) && !s.start(), "Skipped pending scenes");
    cut(s, 3000, "BET-01", Camera::Wide, s.route().arrival == Arrival::Van ? Actor::Nina : Actor::Player);
    check(s.frame().caption == s.instrument(), "Pickup lost");
    cut(s, 3000, "BET-01", Camera::Guitar, Actor::Player);
    cut(s, 4000, "BET-02", Camera::Right, Actor::Jo);
    check((s.frame().caption.find("cartaz") != std::string_view::npos) == s.route().promoted,
          "Nina forgot garage decision");
    cut(s, 3000, "BET-02", Camera::Drums, Actor::Nina);
    held(s, Prompt::Reply);
    check(!s.choose(Reply::Pending) && s.choose(reply) && !s.choose(reply), "Reply not settled once");
    if (reply == Reply::InviteLia) {
        cut(s, 4000, "BET-03", Camera::Right, Actor::Lia);
        check(s.frame().caption == s.instrument(), "Instrument changed after Lia");
        cut(s, 2000, "BET-03", Camera::Guitar, Actor::Player);
    }
    cut(s, 3000, "BET-04", Camera::Right, Actor::Jo);
    cut(s, 2000, "BET-04", Camera::Drums, Actor::Nina);
    cut(s, 2000, "BET-04", Camera::Wide, Actor::Jo);
    held(s, Prompt::Start);
    check(s.start() && !s.start() && !s.scene(1000) && !s.skip() && s.playing(), "Audio handoff");
    check(s.songMs() == 0 && s.sceneMs() == 0, "Scene duration leaked into song");
}

void music() {
    Sequence s({Mode::Career});
    begin(s, Reply::Promise);
    check(!s.track(-1), "Negative clock");
    for (int i = 0; i < 4; ++i) {
        constexpr Count expected[] = {Count::One, Count::Two, Count::Rest, Count::Four};
        for (int t : {i * 500, i * 500 + 499}) {
            check(s.track(t) && s.frame().count == expected[i], "Wrong stick count");
            shot(s, "BET-05", Camera::Game, Actor::Nina);
        }
    }
    auto performance = [&](int t, Actor focus, Actor target = Actor::None) {
        check(s.track(t, Result::Playing, target) && s.frame().count == Count::None, "Music update");
        shot(s, "BET-06", Camera::Game, focus);
    };
    performance(2000, Actor::None);
    performance(15999, Actor::None);
    performance(16000, Actor::Jo);
    performance(25999, Actor::Jo);
    performance(26000, Actor::Player, Actor::Player);
    performance(29999, Actor::Player, Actor::Player);
    performance(30000, Actor::Jo, Actor::Jo);
    s.pause(true);
    check(!s.track(34000, Result::Loss) && !s.skip() && s.songMs() == 30000, "Paused clock");
    shot(s, "BET-06", Camera::Game, Actor::Jo);
    s.pause(false);
    check(!s.track(29999) && !s.track(34000, Result::Playing, Actor::Nina), "Invalid synchronization");
    performance(34000, Actor::Player, Actor::Player);
    performance(41999, Actor::Player, Actor::Player);
    performance(42000, Actor::Jo, Actor::Player);
    performance(47999, Actor::Jo);
    performance(48000, Actor::Player);
    performance(57999, Actor::Player);
    performance(58000, Actor::Jo, Actor::Jo);
    performance(61999, Actor::Jo, Actor::Jo);
    performance(62000, Actor::Player, Actor::Player);
    performance(66000, Actor::Jo, Actor::Jo);
    performance(73999, Actor::Jo, Actor::Jo);
    performance(74000, Actor::Player, Actor::Jo);
    performance(79880, Actor::Player);
    performance(79999, Actor::Player);
    check(s.track(80000, Result::Win) && !s.track(81000, Result::Loss), "Rewrote outcome");
    shot(s, "BET-07", Camera::Right, Actor::Lia);
    check(s.track(81999), "Audio tail lost");
    shot(s, "BET-07", Camera::Right, Actor::Lia);
    check(s.track(82000) && !s.playing() && s.sceneMs() == 0, "Tail boundary");
    held(s, Prompt::Saturday);
    shot(s, "BET-08", Camera::Guitar, Actor::Player);
}

void career(Setup setup, Reply reply, Result result, Saturday slot, Departure exit) {
    Sequence s(setup);
    const bool loan = setup.arrival == Arrival::BetoLoan;
    check(s.borrowed() == loan &&
              (s.instrument().find("duplo") != std::string_view::npos) == (setup.guitar == 2),
          "Wrong amp or pickup");
    begin(s, reply);
    check(s.track(82000, result) && s.reply() == reply && s.route().guitar == setup.guitar,
          "Skipped audio changed continuity");
    if (result == Result::Loss) {
        check(!s.choose(Saturday::Band), "Player chose after loss");
        cut(s, 4000, "BET-08", Camera::Right, Actor::Jo);
    } else {
        held(s, Prompt::Saturday);
        check(!s.choose(Saturday::Pending) && s.choose(slot) && !s.choose(slot), "Duplicate slot");
        if (slot == Saturday::Jo) {
            cut(s, 4000, "BET-08", Camera::Right, Actor::Jo);
            cut(s, 4000, "BET-08", Camera::Right, Actor::Lia);
        } else if (reply == Reply::Promise) {
            cut(s, 4000, "BET-08", Camera::Drums, Actor::Nina);
        } else {
            cut(s, 4000, "BET-08", Camera::Right, Actor::Beto);
        }
    }
    if (loan) {
        held(s, Prompt::Departure);
        check(!s.choose(Departure::Pending) && s.choose(exit) && !s.choose(exit), "Duplicate loan decision");
        cut(s, 4000, "BET-08", Camera::Right, Actor::Jo);
    }
    held(s, Prompt::Results);
    check(s.saturday() == slot && s.departure() == exit && s.songMs() == 82000, "Wrong ending");
    ++careerPaths;
}

void combinations() {
    for (int guitar : {1, 2})
        for (bool promoted : {false, true})
            for (auto ride : {Arrival::Van, Arrival::BetoOwnAmp, Arrival::BetoLoan})
                for (auto reply : {Reply::Promise, Reply::InviteLia})
                    for (auto exit : {Departure::Pending, Departure::HelpLoad, Departure::Radio}) {
                        if ((ride == Arrival::BetoLoan) == (exit == Departure::Pending))
                            continue;
                        const Setup setup{Mode::Career, ride, guitar, promoted};
                        career(setup, reply, Result::Win, Saturday::Jo, exit);
                        career(setup, reply, Result::Win, Saturday::Band, exit);
                        career(setup, reply, Result::Loss, Saturday::Jo, exit);
                    }
    check(careerPaths == 96, "Continuity matrix incomplete");
}

void isolation() {
    for (auto result : {Result::Playing, Result::Win, Result::Loss, Result::Tie}) {
        Sequence free;
        check(free.playing() && free.track(0), "Free mode must start on the count");
        check(free.track(80000, result) && free.frame().focus != Actor::Lia, "Free story reaction");
        check(free.track(90000) && free.songMs() == 82000 && free.saturday() == Saturday::Pending &&
                  free.departure() == Departure::Pending && !free.choose(Saturday::Band),
              "Free consequences");
        held(free, Prompt::Results);
    }

    Sequence s({Mode::Career, Arrival::BetoLoan});
    check(!s.scene(-1) && s.scene(1), "Invalid scene time");
    s.pause(true);
    check(!s.scene(2999) && s.sceneMs() == 1 && !s.skip(), "Paused scene");
    s.pause(false);
    check(s.scene(std::numeric_limits<int>::max()), "Large step");
    held(s, Prompt::Reply);
    s.pause(true);
    check(!s.choose(Reply::Promise), "Paused choice");
    s.pause(false);
    check(s.choose(Reply::InviteLia) && s.skip(), "Skipped invite");
    held(s, Prompt::Start);
    check(s.start(), "Skipped entrance");
    auto tie = s;
    check(tie.track(82000, Result::Tie) && tie.saturday() == Saturday::Pending &&
              !tie.choose(Departure::Radio),
          "Tie generated a slot or debt");
    held(tie, Prompt::Results);
    check(s.track(79999, Result::Loss) && s.saturday() == Saturday::Pending, "Elimination reaction");
    held(s, Prompt::Results);

    for (auto slot : {Saturday::Jo, Saturday::Band})
        for (auto result : {Result::Win, Result::Loss}) {
            Sequence again({Mode::Rematch, Arrival::Van, 2, true, slot});
            check(again.skip() && again.start() && again.track(82000, result), "Rematch entry");
            check(!again.choose(Saturday::Band) && again.skip() && again.saturday() == slot,
                  "Changed original slot");
            held(again, Prompt::Results);
        }
    for (Setup invalid : {Setup{Mode::Rematch}, Setup{Mode::Career, Arrival::Van, 3},
                          Setup{Mode::Free, Arrival::Van, 1, false, Saturday::Jo}}) {
        bool rejected = false;
        try {
            Sequence bad(invalid);
            (void)bad;
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        check(rejected, "Accepted inconsistent continuity");
    }
}
} // namespace

int main() {
    try {
        music();
        combinations();
        isolation();
        std::cout << "Betim sequence OK: " << careerPaths << " career paths, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
