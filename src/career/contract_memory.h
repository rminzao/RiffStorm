#pragma once
#include "festival_session.h"
#include "migration.h"
#include "sete_gate.h"
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

// In-memory companion to a confirmed C07 trial. History, Record and Gate have
// no UUIDs of their own. At first capture the caller must supply the Report
// verified by the same Ledger as the trip, and the evidence for that date.
namespace career::betim::memory {
struct Evidence {
    std::optional<festival::Record> afternoon;
    std::optional<sete::Gate> gate;
};

class Contract {
    migration::Report owner;
    std::vector<events::Event> trip;
    std::optional<festival::Choice> choice;
    std::optional<std::vector<sete::Stub>> tickets;

    Contract() = default;

    // C07 writes lower-case v4 UUIDs. Never treat three missing identifiers
    // as a match, even when both v1 histories and all amounts coincide.
    static bool uuid(std::string_view id) {
        if (id.size() != 36 || id[14] != '4' || std::string_view("89ab").find(id[19]) == id.npos)
            return false;
        for (std::size_t i = 0; i < id.size(); ++i) {
            const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
            if (dash ? id[i] != '-' : std::string_view("0123456789abcdef").find(id[i]) == id.npos)
                return false;
        }
        return true;
    }

    static std::span<const events::Event> departure(const migration::Report &report,
                                                    const events::History &history) {
        const auto visit = history.visit();
        if (!visit || !visit->date() || !visit->date()->departed())
            throw std::invalid_argument("A lembrança exige uma viagem confirmada.");
        const auto plan = visit->journey();
        if (plan.chapter() != report.chapter || report.cashCents != plan.chapter().cash * 100 ||
            !std::ranges::equal(plan.milestones(), report.events, std::ranges::equal_to{},
                                &itinerary::Milestone::record))
            throw std::invalid_argument("A origem da banda não confere com a viagem.");
        const auto rows = history.events();
        const auto end =
            std::ranges::find_if(rows, [](const auto &row) { return row.command.id == events::Id::Depart; });
        if (end == rows.end())
            throw std::invalid_argument("Falta o registro da partida.");
        return rows.first(std::size_t(end - rows.begin()) + 1);
    }

    // Session::resume can reconstruct a missing Reunion. This is a read of
    // confirmed events, so reject any evidence which would add such a row.
    static festival::Choice verify(const events::History &history, const festival::Record &record) {
        const auto resumed = festival::Session::resume(history, record);
        if (!std::ranges::equal(history.events(), resumed.history().events()))
            throw std::invalid_argument("A montagem com Jô ainda não foi confirmada.");
        return resumed.choice().value();
    }

    static void verify(const events::History &history, const sete::Gate &gate) {
        const auto date = history.visit()->date().value();
        const auto paid = date.receipt();
        if (date.route() != booking::Route::SeteLagoas || (paid && paid->payers != gate.tally().payers))
            throw std::invalid_argument("A portaria não corresponde à data ou ao acerto.");
    }

  public:
    [[nodiscard]] static Contract capture(const migration::Report &report, const events::History &history,
                                          const std::optional<festival::Record> &afternoon = {},
                                          const std::optional<sete::Gate> &gate = {}) {
        if (report.slot < 0 || report.slot >= 3 || !uuid(report.careerId) || !uuid(report.bandId) ||
            !uuid(report.musicianId) || report.careerId == report.bandId ||
            report.careerId == report.musicianId || report.bandId == report.musicianId)
            throw std::invalid_argument("Identidade de carreira ou formação inválida.");
        const auto prefix = departure(report, history);
        Contract result;
        result.owner = report;
        result.trip.assign(prefix.begin(), prefix.end());
        if (afternoon)
            result.choice = verify(history, *afternoon);
        if (gate) {
            verify(history, *gate);
            const auto stubs = gate->stubs();
            auto &canonical = result.tickets.emplace(stubs.begin(), stubs.end());
            std::ranges::sort(canonical, {}, &sete::Stub::id);
        }
        return result;
    }

    [[nodiscard]] Evidence restore(const migration::Report &report, const events::History &history) const {
        if (owner != report || !std::ranges::equal(trip, departure(report, history)))
            throw std::invalid_argument("A lembrança pertence a outra formação ou viagem.");
        Evidence result;
        if (choice) {
            const auto arrival = events::History(itinerary::Plan(owner.events)).resume(trip);
            result.afternoon = festival::Session(arrival).choose(*choice).record();
            verify(history, *result.afternoon);
        }
        if (tickets) {
            result.gate = sete::Gate{}.batch(*tickets);
            verify(history, *result.gate);
        }
        return result;
    }

    // A retried confirmation must match all the details, not just the payout.
    bool operator==(const Contract &) const = default;
};
} // namespace career::betim::memory
