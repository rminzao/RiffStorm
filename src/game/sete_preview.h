#pragma once
#include "../career/betim_events.h"
#include <optional>

namespace tour::sete {
using career::betim::Visit;
using career::booking::Cents;

struct Projection {
    int payers, capacity, breakEven;
    Cents before, travel, perPayer, payout, result, balance, bhResult, vsBH;
    bool bhAvailable;
    bool operator==(const Projection &) const = default;
};

// A snapshot for the open offer, not a ticket counter. No link back to
// the caller's live history or any authority to accept or settle a show.
class Preview {
    using Route = career::booking::Route;
    static constexpr auto terms = career::booking::quote(Route::SeteLagoas);
    static constexpr auto bh = career::booking::quote(Route::BeloHorizonte);
    static constexpr Cents benchmark = bh.guarantee - bh.commission - bh.travel;
    static constexpr Cents floor = terms.guarantee - terms.commission - terms.travel;
    static_assert(terms.capacity > 0 && terms.perPayer > 0);
    static constexpr int even = floor >= 0 ? 0 : int((-floor + terms.perPayer - 1) / terms.perPayer);

    Visit band;
    int audience = 0;
    explicit Preview(const Visit &visit) : band(visit) {}

    static constexpr Cents net(int payers) { return floor + terms.perPayer * payers; }

    static constexpr bool landmark(int n) {
        if (n == 0 || n == terms.capacity || n == even)
            return true;
        // Keep the last strictly lower and first strictly higher totals,
        // even if a future ticket price makes equality possible.
        return (net(n) < benchmark && net(n + 1) >= benchmark) ||
               (net(n) > benchmark && net(n - 1) <= benchmark);
    }

  public:
    [[nodiscard]] static std::optional<Preview> open(const career::betim::events::History &history) {
        const auto visit = history.visit();
        if (!visit || visit->date() || visit->referral() != career::booking::Referral::Beto ||
            !visit->canChoose(Route::SeteLagoas))
            return std::nullopt;
        return Preview(*visit);
    }

    const Visit &visit() const { return band; }

    Projection projection() const {
        const auto before = band.balance();
        const auto result = net(audience);
        return {audience,
                terms.capacity,
                even,
                before,
                terms.travel,
                terms.perPayer,
                result + terms.travel,
                result,
                before + result,
                benchmark,
                result - benchmark,
                band.canChoose(Route::BeloHorizonte)};
    }

    bool set(int payers) {
        if (payers < 0 || payers > terms.capacity)
            return false;
        audience = payers;
        return true;
    }

    bool adjust(int direction) { return (direction == -1 || direction == 1) && set(audience + direction); }

    bool jump(int direction) {
        if (direction != -1 && direction != 1)
            return false;
        for (int n = audience + direction; n >= 0 && n <= terms.capacity; n += direction)
            if (landmark(n))
                return set(n);
        return false;
    }
};
} // namespace tour::sete
