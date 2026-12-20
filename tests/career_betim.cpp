#include "../src/career/betim.h"
#include <iostream>

namespace {
using namespace career;
using namespace career::betim;
using booking::Referral;
using itinerary::Plan;
using itinerary::Record;
using enum itinerary::Transport;
using enum booking::Route;
using enum v1::Event;

constexpr std::array<Record, 4> rehearsal{
    {{Decision, int(Choice::Rehearse)}, {Garage, 80}, {Upgrade, 150}, {Club, 90}}};
constexpr std::array<Record, 3> promotion{{{Decision, int(Choice::Promote)}, {Garage, 80}, {Club, 90}}};

void require(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void rejects(auto operation, const char *message) {
    try {
        operation();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error(message);
}

Visit atBeto() {
    return Visit(Plan(promotion).choose(LeaveWithBeto)).soundcheck(Amp::Jo);
}

void prerequisites() {
    for (std::size_t n = 0; n <= rehearsal.size(); ++n) {
        const Plan incomplete(std::span<const Record>{rehearsal}.first(n));
        rejects([&] { (void)Visit(incomplete); }, "Reached Betim without a completed journey");
    }
    const Visit start(Plan(rehearsal).choose(Van));
    require(!start.amp() && !start.answer() && !start.initialResult() && !start.slot() &&
                !start.exitChoice() && !start.date() && !start.owesJo(),
            "Invented a story fact");
    rejects([&] { (void)start.soundcheck(Amp::Jo); }, "No amp loan after van");
    rejects([&] { (void)start.soundcheck(Amp(7)); }, "Unknown amp");
    rejects([&] { (void)start.reply(Reply::PromiseSaturday); }, "Promise before soundcheck");
    rejects([&] { (void)start.finishOpening(); }, "Opened before scheduling");
    rejects([&] { (void)start.leave(Exit::Radio); }, "Left before performing");
    rejects([&] { (void)start.buy(Item::Connector); }, "Used a closed workshop");
    rejects([&] { (void)start.choose(BeloHorizonte); }, "Booked before Betim");
    rejects([&] { (void)start.declineDario(); }, "Rejected an absent offer");
    rejects([&] { (void)start.depart(); }, "Travelled without a contract");
    rejects([&] { (void)start.settle(); }, "Paid without a contract");

    const auto borrowed = atBeto();
    require(borrowed.owesJo() && !borrowed.benchOpen(), "Accepted amp created no obligation");
    rejects([&] { (void)borrowed.soundcheck(Amp::Own); }, "Erased loan");
    rejects([&] { (void)borrowed.reply(Reply(7)); }, "Unknown backstage choice");
    rejects([&] { (void)borrowed.duel(Result::Won, Slot::Sunday); }, "Duel before reply");
    const auto promised = borrowed.reply(Reply::PromiseSaturday);
    rejects([&] { (void)promised.reply(Reply::RehearseWithLia); }, "Erased promise");
    rejects([&] { (void)promised.duel(Result(9), Slot::Sunday); }, "Unknown result");
    rejects([&] { (void)promised.duel(Result::Won, Slot(9)); }, "Unknown set");
    rejects([&] { (void)promised.duel(Result::Lost, Slot::Saturday); }, "Loss stole Saturday");
    const auto show = promised.duel(Result::Won, Slot::Sunday).finishOpening();
    rejects([&] { (void)show.leave(Exit::SkipRadio); }, "Skipped amp duty silently");
    rejects([&] { (void)show.leave(Exit(7)); }, "Unknown departure");
    rejects([&] { (void)show.choose(Divinopolis); }, "Ignored post-show choice");
    const auto helped = show.leave(Exit::LoadGear);
    rejects([&] { (void)helped.leave(Exit::Radio); }, "Got both help and interview");
    rejects([&] { (void)helped.buy(Item(7)); }, "Unknown equipment");
    require(helped.benchOpen() && !helped.owesJo() && helped.reputation() == 42,
            "Loading gear should open workshop instead of paying a radio bonus");
}

void branches() {
    struct Path {
        Reply answer;
        Result result;
        Slot slot;
        Referral referral;
        int trust;
    };
    constexpr auto promise = Reply::PromiseSaturday;
    constexpr auto rehearsalOnly = Reply::RehearseWithLia;
    constexpr Path paths[] = {{promise, Result::Won, Slot::Sunday, Referral::Jo, 5},
                              {rehearsalOnly, Result::Won, Slot::Sunday, Referral::Jo, 0},
                              {promise, Result::Won, Slot::Saturday, Referral::None, -10},
                              {rehearsalOnly, Result::Won, Slot::Saturday, Referral::Beto, 0},
                              {promise, Result::Lost, Slot::Sunday, Referral::None, 0},
                              {rehearsalOnly, Result::Lost, Slot::Sunday, Referral::None, 0}};
    int covered = 0;
    for (auto route : {Van, LeaveWithBeto}) {
        const Visit arrived(Plan(rehearsal).choose(route));
        for (auto amp : {Amp::Own, Amp::Jo}) {
            if (route == Van && amp == Amp::Jo)
                continue;
            for (const auto &path : paths) {
                const auto outcome = arrived.soundcheck(amp).reply(path.answer).duel(path.result, path.slot);
                require(outcome.balance() == arrived.balance() && !outcome.openingPlayed() &&
                            outcome.hasBlueprint() == (path.result == Result::Won) &&
                            outcome.reputation() == 32 && !outcome.canChoose(BeloHorizonte),
                        "Duel paid the opening or misplaced the blueprint");
                const bool saturday = path.slot == Slot::Saturday;
                for (auto exit : {Exit::Radio, amp == Amp::Own ? Exit::SkipRadio : Exit::LoadGear}) {
                    const auto table = outcome.finishOpening().leave(exit);
                    const bool unpaid = amp == Amp::Jo && exit == Exit::Radio;
                    require(table.amp() == amp && table.answer() == path.answer &&
                                table.slot() == path.slot && table.initialResult() == path.result &&
                                table.openingPlayed() && table.exitChoice() == exit,
                            "History mismatch");
                    require(table.ninaTrustDelta() == path.trust && table.liaDebuts() == !saturday &&
                                table.liaWantsWrittenDeal() == (path.trust == -10) &&
                                table.journey().chapter().chemistry == 75,
                            "Confused chemistry, trust and promise");
                    require(table.owesJo() == unpaid && table.benchOpen() == !unpaid &&
                                table.reputation() ==
                                    32 + (saturday ? 8 : 3) + (exit == Exit::Radio ? 3 : 0) &&
                                table.balance() == arrived.balance() + (saturday ? 36'000 : 22'000),
                            "Wrong reputation, debt or opening pay");
                    require(table.referral() == path.referral &&
                                table.canChoose(Divinopolis) == (path.referral == Referral::Jo) &&
                                table.canChoose(SeteLagoas) == (path.referral == Referral::Beto) &&
                                table.canChoose(BeloHorizonte) && table.canChoose(Decline),
                            "An amp debt or the previous city changed referrals");
                    const auto independent = table.declineDario().declineDario();
                    require(!independent.canChoose(BeloHorizonte) && independent.canChoose(Decline) &&
                                independent.canChoose(Divinopolis) == table.canChoose(Divinopolis) &&
                                independent.canChoose(SeteLagoas) == table.canChoose(SeteLagoas),
                            "Rejecting Dario erased a referral");
                    rejects([&] { (void)independent.choose(BeloHorizonte); }, "Dario came back");
                    ++covered;
                }
            }
        }
    }
    require(covered == 36, "Skipped a Betim branch");
}

void divinopolis() {
    const Plan original(rehearsal);
    const Visit arrived(original.choose(Van).choose(Van));
    require(arrived.balance() == 56'900 && arrived.journey().chapter().guitar == 2, "Transport or pickup");
    const auto sound = arrived.soundcheck(Amp::Own).reply(Reply::PromiseSaturday);
    const auto show = sound.duel(Result::Won, Slot::Sunday).finishOpening();
    rejects([&] { (void)show.leave(Exit::LoadGear); }, "Invented a loan");
    const auto table = show.leave(Exit::SkipRadio);
    require(table.balance() == 78'900 && table.ninaTrustDelta() == 5 && table.reputation() == 35,
            "Sunday cash or loyalty");
    const auto bought = table.buy(Item::VolumePedal).buy(Item::VolumePedal);
    const auto signedDate = bought.declineDario().choose(Divinopolis);
    require(signedDate.balance() == 69'900 && signedDate.hasPedal() && !signedDate.hasConnector(),
            "Pedal charged twice or contract prepaid");
    rejects([&] { (void)signedDate.settle(); }, "Paid before travel");
    const auto paid = signedDate.depart().depart().settle();
    const auto replay = paid.soundcheck(Amp::Own)
                            .reply(Reply::PromiseSaturday)
                            .duel(Result::Won, Slot::Sunday)
                            .finishOpening()
                            .leave(Exit::SkipRadio)
                            .buy(Item::VolumePedal)
                            .choose(Divinopolis)
                            .depart()
                            .settle();
    require(paid.balance() == 96'900 && replay.balance() == paid.balance() && replay.date() == paid.date() &&
                replay.ninaTrustDelta() == 5 && replay.reputation() == 35 && original.balance() == 629,
            "Duplicate money or trust after replay");
    rejects([&] { (void)paid.duel(Result::Won, Slot::Saturday); }, "Moved the show");
    rejects([&] { (void)paid.duel(Result::Lost, Slot::Sunday); }, "Lost a completed victory");
    rejects([&] { (void)paid.choose(Decline); }, "Cancelled a paid date");
    rejects([&] { (void)paid.buy(Item::Connector); }, "Spent retroactively");
    rejects([&] { (void)paid.rematch({3, 4}, Result::Won); }, "Replayed a win as a rematch");
}

void seteLagoas() {
    const auto table = atBeto()
                           .reply(Reply::RehearseWithLia)
                           .duel(Result::Won, Slot::Saturday)
                           .finishOpening()
                           .leave(Exit::Radio);
    require(table.balance() == 102'000 && table.owesJo() && table.reputation() == 50 &&
                table.hasBlueprint() && table.journey().chapter().cash == 660,
            "Wrong cash at Beto's table");
    rejects([&] { (void)table.buy(Item::VolumePedal); }, "Used Jo's bench before helping");
    rejects([&] { (void)table.buy(Item::Connector); }, "Bought a cable on credit");
    const auto away = table.choose(SeteLagoas).depart();
    require(away.balance() == 94'000 && away.settle(20).balance() == 99'000 &&
                away.settle(150).balance() == 131'500,
            "Sete Lagoas audience projections");
    rejects([&] { (void)away.helpAtReunion(); }, "Jo showed up in Sete Lagoas");
    const auto paid = away.settle(133);
    require(paid.balance() == 127'250 && paid.date().value().receipt().value().result() == 25'250 &&
                paid.settle(133).date() == paid.date(),
            "Lost 50 cents at 133 payers");
    rejects([&] { (void)paid.settle(150); }, "Re-counted audience");
    const auto cleared = paid.helpAtReunion().helpAtReunion();
    require(cleared.benchOpen() && !cleared.owesJo() && cleared.reputation() == 50 &&
                cleared.date() == paid.date(),
            "Repaying Jo changed the radio or the ledger");
}

void promises() {
    const auto won = atBeto().reply(Reply::PromiseSaturday);
    const auto sunday = won.duel(Result::Won, Slot::Sunday).finishOpening().leave(Exit::Radio);
    const auto invited = sunday.choose(Divinopolis);
    rejects([&] { (void)invited.helpAtReunion(); }, "Cleared before arriving");
    const auto joined = invited.depart().helpAtReunion();
    require(!joined.owesJo() && joined.benchOpen() && joined.ninaTrustDelta() == 5 &&
                joined.referral() == Referral::Jo && joined.settle().balance() == 115'000,
            "Debt blocked referral or changed the show");
    const auto broken = won.duel(Result::Won, Slot::Saturday).finishOpening().leave(Exit::Radio);
    rejects([&] { (void)broken.choose(SeteLagoas); }, "Beto covered for a broken promise");
    rejects([&] { (void)broken.choose(Divinopolis); }, "Kept Jo's referral after breaking promise");
    const auto bh = broken.choose(BeloHorizonte).depart().settle();
    require(bh.balance() == 127'200 && bh.date().value().receipt().value().commission == 2'800 &&
                bh.settle().balance() == bh.balance(),
            "Dario commission mismatch");
    const auto after = bh.helpAtReunion();
    require(!after.owesJo() && after.liaWantsWrittenDeal() && after.ninaTrustDelta() == -10 &&
                !after.canRematch({12, 10}),
            "Carrying gear erased a broken promise");
}

void rematches() {
    const auto loss = atBeto()
                          .reply(Reply::PromiseSaturday)
                          .duel(Result::Lost, Slot::Sunday)
                          .finishOpening()
                          .leave(Exit::LoadGear);
    require(loss.balance() == 88'000 && !loss.hasBlueprint() && !loss.owesJo() &&
                !loss.liaWantsWrittenDeal() && loss.referral() == Referral::None && !loss.canRematch({3, 4}),
            "Loss gave a referral, pedal or early rematch");
    rejects([&] { (void)loss.buy(Item::VolumePedal); }, "Pedal without blueprint");
    const auto cable = loss.buy(Item::Connector).buy(Item::Connector);
    const auto tape = cable.declineDario().choose(Decline).choose(Decline);
    require(tape.balance() == 85'500 && tape.hasConnector() && tape.date().value().route() == Decline &&
                !tape.date().value().receipt(),
            "Charged declined date or second cable");
    rejects([&] { (void)tape.depart(); }, "Charged tape travel");
    rejects([&] { (void)tape.settle(); }, "Paid for rehearsal");
    rejects([&] { (void)tape.choose(BeloHorizonte); }, "Reversed refusal");
    rejects([&] { (void)tape.rematch({2, 6}, Result::Won); }, "Too early by calendar");
    rejects([&] { (void)tape.rematch({5, 3}, Result::Won); }, "Too few completed shows");
    rejects([&] { (void)tape.rematch({3, 4}, Result(7)); }, "Unknown rematch outcome");
    require(tape.canRematch({3, 4}), "Did not unlock the rematch");
    for (auto outcome : {Result::Won, Result::Lost}) {
        const auto next = tape.rematch({3, 4}, outcome).rematch({3, 4}, outcome);
        const bool win = outcome == Result::Won;
        require(next.invitedByLia() == win && next.hasBlueprint() == win &&
                    next.hasPracticeRecording() == !win && next.initialResult() == Result::Lost &&
                    next.slot() == Slot::Sunday && !next.canRematch({8, 8}) &&
                    next.referral() == Referral::None && next.ninaTrustDelta() == 0 &&
                    next.balance() == tape.balance() && next.date() == tape.date() &&
                    next.reputation() == tape.reputation(),
                "Rematch rewrote the past");
        rejects([&] { (void)next.rematch({4, 6}, win ? Result::Lost : Result::Won); }, "Reversed rematch");
    }
}
} // namespace

int main() {
    try {
        prerequisites();
        branches();
        divinopolis();
        seteLagoas();
        promises();
        rematches();
        std::cout << "Betim OK: 36 branches, Div 96900, Sete(133) 127250, BH 127200, refusal and rematches\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
