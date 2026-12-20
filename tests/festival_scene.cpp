#include "../src/stage/festival.h"
#include "../src/career/betim_recap.h"
#include <array>
#include <iostream>

namespace {
using namespace career::betim;
using enum career::v1::Event;
using career::itinerary::Plan;
using career::itinerary::Record;
using career::itinerary::Transport;
using events::Id;
using festival::Choice;
using festival::Session;
using namespace riffstorm::stage::betim::festival;
int paths = 0, checks = 0;
void check(bool ok, const char *reason) {
    ++checks;
    if (!ok)
        throw std::runtime_error(reason);
}
void inspect(const Frame &f, Cut cut, std::string_view role, std::string_view keyword) {
    check(f.visible() && f.cut == cut && f.line.role.starts_with(role), "Wrong cut or speaker");
    check(f.line.speech.starts_with("“") && f.line.continuation.ends_with("”"), "Incomplete speech");
    check(f.line.speech.find(keyword) != f.line.speech.npos ||
              f.line.continuation.find(keyword) != f.line.continuation.npos,
          "Wrong line");
    for (auto s : {f.line.role, f.line.speech, f.line.continuation, f.context, f.detail})
        check(!s.empty() && s.find_first_of("$\t\r\n") == s.npos, "Missing or multiline caption");
}

void afternoon(const events::History &arrival) {
    const Session open(arrival);
    const auto before = open.visit();
    const bool debt = before.owesJo();
    const auto start = frame(open);
    if (debt)
        inspect(start, Cut::Clash, "JÔ", "rádio");
    else {
        check(!frame(open, Choice::HelpJo).visible(), "Offer after debt was paid");
        if (before.exitChoice() == Exit::LoadGear)
            inspect(start, Cut::Free, "JÔ", "Betim");
        else
            inspect(start, Cut::Free, "LIA", before.hasPedal() ? "pedal" : "garagem");
    }
    check(!frame(open, Choice(-1)).visible(), "Invalid review");
    for (auto option : {Choice::HelpJo, Choice::ExtraLia}) {
        if (!open.canChoose(option))
            continue;
        ++paths;
        const bool jo = option == Choice::HelpJo;
        const auto review = frame(open, option);
        if (jo) {
            inspect(review, Cut::ReviewJo, "NINA", "esperando");
            check(review.context.find("quita") != review.context.npos &&
                      review.detail.find("perde") != review.detail.npos,
                  "Help tradeoff");
        } else {
            inspect(review, Cut::ReviewLia, "LIA", "quatro");
            check(review.context.find("pode") != review.context.npos &&
                      (review.detail.find("fechada") != review.detail.npos) == debt,
                  "Lia tradeoff");
        }
        check(!open.choice() && std::ranges::equal(open.history().events(), arrival.events()) &&
                  frame(open) == start,
              "Review changed history");
        const auto chosen = open.choose(option);
        const auto v = chosen.visit();
        const auto end = frame(chosen);
        if (jo)
            inspect(end, Cut::Helped, "JÔ", "pago");
        else
            inspect(end, Cut::Rehearsed, "LIA", "Se rolar bis");
        check(v.owesJo() == (debt && !jo) && v.benchOpen() == (!debt || jo) &&
                  chosen.liaEncorePossible() == !jo && !v.invitedByLia(),
              "Favor or encore");
        check((end.context.find("fechada") != end.context.npos) == v.owesJo(), "Stale debt");
        check(v.date() == before.date() && !v.date()->receipt() && chosen.balance() == open.balance() &&
                  v.ninaTrustDelta() == before.ninaTrustDelta() && v.answer() == before.answer() &&
                  v.exitChoice() == before.exitChoice() && v.reputation() == before.reputation() &&
                  v.hasPedal() == before.hasPedal(),
              "Saturday, radio, equipment or payment changed");
        const auto memory = chosen.record();
        check(frame(chosen, jo ? Choice::ExtraLia : Choice::HelpJo) == end &&
                  frame(Session::resume(arrival, memory)) == end,
              "Confirmed scene reopened");
        auto paid = chosen.history().record({Id::Settlement});
        check(!frame(Session::resume(paid, memory)).visible(), "Scene after festival settlement");
        if (v.owesJo()) {
            const auto later = Session::resume(paid.record({Id::Reunion}), memory);
            check(later.liaEncorePossible() && !frame(later).visible(),
                  "Sabará help mistaken for an earlier setup");
        }
    }
}
} // namespace

int main() {
    try {
        constexpr std::array<Record, 3> records{
            {{Decision, int(career::Choice::Promote)}, {Garage, 80}, {Club, 90}}};
        const Plan plan(records);
        for (auto reply : {Reply::PromiseSaturday, Reply::RehearseWithLia})
            for (auto amp : {Amp::Own, Amp::Jo})
                for (auto exit : {Exit::Radio, amp == Amp::Own ? Exit::SkipRadio : Exit::LoadGear}) {
                    const auto visit =
                        Visit(plan.choose(amp == Amp::Own ? Transport::Van : Transport::LeaveWithBeto))
                            .soundcheck(amp)
                            .reply(reply)
                            .duel(Result::Won, Slot::Sunday)
                            .finishOpening()
                            .leave(exit);
                    const auto table = recap::evidence(plan, visit);
                    auto depart = [](const events::History &h) {
                        return h.record({Id::Contract, int(career::booking::Route::Divinopolis)})
                            .record({Id::Depart});
                    };
                    afternoon(depart(table));
                    if (visit.benchOpen())
                        afternoon(depart(table.record({Id::Pedal}).record({Id::Connector})));
                }
        std::cout << "Festival scene OK: " << paths << " paths, " << checks << " checks\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}