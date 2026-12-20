#pragma once
#include "betim_sequence.h"
#include "../battle/match.h"
#include "../career/betim.h"

namespace riffstorm::stage::betim {
// In-memory rehearsal of the first career visit. The free-play host must not
// create this adapter. All accounting stays in Visit, including idempotence.
class VisitSequence {
    using Visit = career::betim::Visit;
    using Amp = career::betim::Amp;
    using Exit = career::betim::Exit;
    using Slot = career::betim::Slot;
    using Answer = career::betim::Reply;
    using Verdict = career::betim::Result;

    Visit story;
    Sequence shots;
    battle::Outcome outcome = battle::Outcome::Playing;
    std::optional<Exit> pending;
    bool frozen = false;

    static Setup continuity(const Visit &visit) {
        if (visit.initialResult())
            throw std::invalid_argument("A primeira disputa de Betim já foi resolvida.");
        const auto journey = visit.journey();
        const auto band = journey.chapter();
        const auto arrival = visit.amp() == Amp::Jo                   ? Arrival::BetoLoan
                             : journey.transport()->firstSoundcheck() ? Arrival::Van
                                                                      : Arrival::BetoOwnAmp;
        return {Mode::Career, arrival, band.guitar, band.choice == career::Choice::Promote};
    }

    // A retry after a tie may already carry a signed answer. Reuse it only at
    // the corresponding cut, leaving a genuinely undecided prompt untouched.
    bool restoreReply(bool moved) {
        if (moved && shots.frame().prompt == Prompt::Reply && story.answer())
            return shots.choose(story.answer() == Answer::PromiseSaturday ? Reply::Promise
                                                                          : Reply::InviteLia);
        return moved;
    }

  public:
    explicit VisitSequence(const Visit &arrival, std::optional<Amp> amp = std::nullopt)
        : story(arrival.soundcheck(amp.value_or(arrival.amp().value_or(Amp::Own)))),
          shots(continuity(story)) {}

    const Visit &visit() const { return story; }
    const Sequence &sequence() const { return shots; }
    std::optional<Exit> pendingExit() const { return pending; }
    bool readyForOpening() const { return pending.has_value(); }

    // Sequence cuts directly to results on elimination. The career still
    // needs a slot for an early win, and a radio decision for either amp.
    Frame frame() const {
        if (readyForOpening())
            return {"BET-08", Camera::Guitar, Actor::Player,
                    story.slot() == Slot::Saturday ? "Abertura de sábado às 22h"
                                                   : "Abertura de domingo às 16h"};
        const auto cut = shots.frame();
        if (cut.prompt != Prompt::Results || story.openingPlayed())
            return cut;
        if (!story.slot() && outcome == battle::Outcome::Win)
            return {"BET-08", Camera::Guitar, Actor::Player, "Quem toca sábado às dez?", Prompt::Saturday};
        if (story.slot())
            return {"BET-08", Camera::Guitar, Actor::Player,
                    shots.borrowed() ? "Ajudar com a caixa ou correr pra rádio?"
                                     : "Dar entrevista ou ir embora?",
                    Prompt::Departure};
        return cut;
    }

    void pause(bool value) {
        frozen = value;
        shots.pause(value);
    }

    bool scene(int deltaMs) { return !pending && restoreReply(shots.scene(deltaMs)); }
    bool skip() { return !pending && restoreReply(shots.skip()); }
    bool start() { return shots.start(); }

    bool choose(Reply choice) {
        if (!shots.choose(choice))
            return false;
        story = story.reply(choice == Reply::Promise ? Answer::PromiseSaturday : Answer::RehearseWithLia);
        return true;
    }

    // Only the host decides who won. A completed 80 s judgement may precede
    // the end of playback by 2 s. Keep its result during the remaining tail.
    bool track(int songMs, battle::Outcome result = battle::Outcome::Playing,
               battle::Side target = battle::Side::None) {
        if (target != battle::Side::None && target != battle::Side::Player && target != battle::Side::Rival)
            return false;
        const Actor actor = target == battle::Side::Player  ? Actor::Player
                            : target == battle::Side::Rival ? Actor::Jo
                                                            : Actor::None;
        Result verdict;
        switch (result) {
        case battle::Outcome::Playing:
            verdict = Result::Playing;
            break;
        case battle::Outcome::Win:
            verdict = Result::Win;
            break;
        case battle::Outcome::Loss:
            verdict = Result::Loss;
            break;
        case battle::Outcome::Tie:
            verdict = Result::Tie;
            break;
        default:
            return false;
        }
        if (!shots.track(songMs, verdict, actor))
            return false;
        if (result != battle::Outcome::Playing)
            outcome = result;
        if (!shots.playing() && outcome == battle::Outcome::Loss)
            story = story.duel(Verdict::Lost, Slot::Sunday);
        return true;
    }

    bool choose(Saturday who) {
        if (frozen || frame().prompt != Prompt::Saturday || outcome != battle::Outcome::Win ||
            (who != Saturday::Jo && who != Saturday::Band))
            return false;
        // Sequence records who owns Saturday. Visit stores Fita Isolante's day.
        if (shots.frame().prompt == Prompt::Saturday && !shots.choose(who))
            return false;
        story = story.duel(Verdict::Won, who == Saturday::Jo ? Slot::Sunday : Slot::Saturday);
        return true;
    }

    bool choose(Exit choice) {
        if (frozen || frame().prompt != Prompt::Departure ||
            (choice != Exit::Radio && choice != (shots.borrowed() ? Exit::LoadGear : Exit::SkipRadio)))
            return false;
        pending = choice;
        return true;
    }

    // Called only when the separate opening set succeeds. No cash, radio
    // bonus or workshop access can be earned by skipping the cinematic.
    bool finishOpening() {
        if (frozen || !readyForOpening())
            return false;
        const auto paid = story.finishOpening().leave(*pending);
        if (shots.frame().prompt == Prompt::Departure &&
            !shots.choose(*pending == Exit::LoadGear ? Departure::HelpLoad : Departure::Radio))
            return false;
        story = paid;
        pending.reset();
        return true;
    }
};
} // namespace riffstorm::stage::betim
