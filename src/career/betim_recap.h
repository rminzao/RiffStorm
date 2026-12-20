#pragma once
#include "betim_events.h"
#include <algorithm>
#include <array>
#include <vector>

namespace career::betim::recap {
// The stage's pending departure is intentionally not evidence of a paid
// opening. Accept exactly the endpoint immediately after the six decisions.
[[nodiscard]] inline events::History evidence(const events::History &prior, const Visit &completed) {
    const auto journey = completed.journey();
    const auto transport = journey.transport();
    if (!transport || !completed.amp() || !completed.answer() || !completed.initialResult() ||
        !completed.slot() || !completed.openingPlayed() || !completed.exitChoice())
        throw std::invalid_argument("A abertura de Betim e a saída ainda não foram confirmadas.");

    // Recover an untravelled v1 plan from the ordered records, never from a
    // guessed starting balance. History derives the amounts and consequences.
    std::vector<itinerary::Record> records;
    for (const auto &step : journey.milestones())
        records.push_back(step.record);
    events::History proof{itinerary::Plan(records)};
    using events::Id;
    const std::array<events::Command, 6> commands{
        {{Id::Transport, int(transport->route)},
         {Id::Amp, int(*completed.amp())},
         {Id::Reply, int(*completed.answer())},
         {Id::Duel, int(*completed.initialResult()), int(*completed.slot())},
         {Id::Opening},
         {Id::Exit, int(*completed.exitChoice())}}};
    for (const auto &command : commands)
        proof = proof.record(command);

    // Refusing Dário changes the available dates without changing the cash.
    // Purchases, contracts and later encounters need their own ordered events.
    const auto replay = proof.visit().value();
    if (completed.date() || completed.hasPedal() || completed.hasConnector() ||
        completed.canChoose(booking::Route::BeloHorizonte) !=
            replay.canChoose(booking::Route::BeloHorizonte) ||
        completed.balance() != replay.balance() || completed.reputation() != replay.reputation() ||
        completed.ninaTrustDelta() != replay.ninaTrustDelta() || completed.owesJo() != replay.owesJo() ||
        completed.referral() != replay.referral())
        throw std::invalid_argument("A projeção contém decisões além da saída de Betim.");

    // Merge locally: matching replays leave any subsequent contract intact.
    // Two different v1 performances can yield exactly the same closing cash.
    auto result = prior.resume(proof.events());
    const auto actual = result.visit().value().journey();
    if (actual.chapter() != journey.chapter() ||
        !std::ranges::equal(actual.milestones(), journey.milestones(), std::ranges::equal_to{},
                            &itinerary::Milestone::record, &itinerary::Milestone::record))
        throw std::invalid_argument("A apresentação veio de outra história de Contagem.");
    return result;
}

[[nodiscard]] inline events::History evidence(const itinerary::Plan &source, const Visit &completed) {
    return evidence(events::History(source), completed);
}
} // namespace career::betim::recap
