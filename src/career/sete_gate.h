#pragma once
#include "booking.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>

// One Sete Lagoas date. Source describes where the stub was issued, so
// presenting an advance ticket at the entrance does not make it a door sale.
namespace career::sete {
enum class Source { Advance, Door };
enum class Kind { Paid, Courtesy };

struct Stub {
    std::int64_t id; // Positive, unique across both issuing desks for this date.
    Source source;
    Kind kind;
    bool operator==(const Stub &) const = default;
};

struct Tally {
    int advancePaid{}, doorPaid{}, payers{}, courtesies{}, remaining{}, breakEven{};
    booking::Cents payout{}, result{}; // projected band share, then net of travel
    bool operator==(const Tally &) const = default;
};

class Gate {
    static constexpr auto terms = booking::quote(booking::Route::SeteLagoas);
    static_assert(terms.capacity > 0 && terms.perPayer > 0);
    std::array<Stub, terms.capacity> issued{};
    std::size_t used = 0;

    void include(Stub stub) {
        if (stub.id <= 0 || (stub.source != Source::Advance && stub.source != Source::Door) ||
            (stub.kind != Kind::Paid && stub.kind != Kind::Courtesy))
            throw std::invalid_argument("Canhoto, origem ou modalidade inválida.");
        const auto entries = stubs();
        const auto existing = std::ranges::find(entries, stub.id, &Stub::id);
        if (existing != entries.end()) {
            if (*existing != stub)
                throw std::invalid_argument("O mesmo canhoto recebeu informações diferentes.");
            return;
        }
        if (used == issued.size())
            throw std::invalid_argument("Lotação de Sete Lagoas atingida.");
        issued[used++] = stub;
    }

  public:
    std::span<const Stub> stubs() const & { return {issued.data(), used}; }
    std::span<const Stub> stubs() const && = delete;

    [[nodiscard]] Gate record(Stub stub) const {
        Gate next = *this;
        next.include(stub);
        return next;
    }

    // No partial door count is visible when the last stub conflicts or
    // exceeds capacity. Exact retries work even after the house sells out.
    [[nodiscard]] Gate batch(std::span<const Stub> arrivals) const {
        Gate next = *this;
        for (const auto &stub : arrivals)
            next.include(stub);
        return next;
    }

    Tally tally() const {
        Tally result;
        for (const auto &stub : stubs()) {
            if (stub.kind == Kind::Courtesy)
                ++result.courtesies;
            else if (stub.source == Source::Advance)
                ++result.advancePaid;
            else
                ++result.doorPaid;
        }
        result.payers = result.advancePaid + result.doorPaid;
        result.remaining = terms.capacity - result.payers - result.courtesies;
        const auto fixed = terms.guarantee - terms.commission;
        if (fixed < terms.travel)
            result.breakEven = int((terms.travel - fixed + terms.perPayer - 1) / terms.perPayer);
        result.payout = fixed + terms.perPayer * result.payers;
        result.result = result.payout - terms.travel;
        return result;
    }
};
} // namespace career::sete
