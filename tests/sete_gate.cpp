#include "../src/career/sete_gate.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <limits>

namespace {
using namespace career::sete;
using enum Kind;
using enum Source;

void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}

void reject(auto work) {
    try {
        work();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Accepted an invalid, conflicting or excess ticket");
}

void same(const Gate &left, const Gate &right) {
    check(left.tally() == right.tally() && std::ranges::equal(left.stubs(), right.stubs()),
          "Changed a prior gate on retry");
}

void identity() {
    constexpr Stub first{1, Advance, Paid};
    constexpr Stub high{4'294'967'297LL, Door, Paid};
    constexpr Stub guest{33, Door, Courtesy};
    constexpr std::array batch{first, high, guest, first, guest};
    const Gate empty;
    const auto gate = empty.batch(batch);
    same(gate, empty.record(first).record(high).record(guest));
    same(gate, gate.batch(batch));
    same(gate, gate.batch(gate.stubs()));
    same(gate, gate.batch({}));
    check(gate.stubs().size() == 3 && gate.tally() == Tally{1, 1, 2, 1, 197, 32, 500, -7'500},
          "Truncated ticket ID, charged guest or lost point of issue");
    check(empty.stubs().empty() && empty.tally() == Tally{0, 0, 0, 0, 200, 32, 0, -8'000},
          "Invented a crowd or modified the starting gate");
    for (auto invalid :
         {Stub{0, Door, Paid}, Stub{-1, Advance, Courtesy}, Stub{4, Source(8), Paid},
          Stub{4, Advance, Kind(7)}, Stub{first.id, Door, Paid}, Stub{first.id, Advance, Courtesy},
          Stub{guest.id, Door, Paid}, Stub{guest.id, Advance, Courtesy}}) {
        reject([&] { (void)gate.record(invalid); });
        const std::array lateConflict{Stub{97, Door, Paid}, invalid};
        reject([&] { (void)gate.batch(lateConflict); });
    }
    same(gate, empty.batch(batch));
    constexpr std::array internalConflict{Stub{50, Door, Courtesy}, Stub{50, Door, Paid}};
    reject([&] { (void)empty.batch(internalConflict); });
}

int capacity() {
    // Exhaust all feasible splits, including a full house of guests and
    // an all-paid show. Both sources can issue either type of stub.
    Gate sold;
    int states = 0;
    for (int paid = 0; paid <= 200; ++paid) {
        Gate gate = sold;
        for (int guests = 0; guests <= 200 - paid; ++guests) {
            ++states;
            const auto tally = gate.tally();
            check(tally.advancePaid == (paid + 1) / 2 && tally.doorPaid == paid / 2 && tally.payers == paid &&
                      tally.courtesies == guests && tally.remaining == 200 - paid - guests,
                  "Incorrect occupancy or payer count");
            check(tally.payout == paid * 250 && tally.result == paid * 250 - 8'000 && tally.breakEven == 32 &&
                      (tally.result >= 0) == (paid >= tally.breakEven),
                  "Incorrect gate share or break-even point");
            if (tally.remaining == 0) {
                same(gate, gate.record(gate.stubs().front()));
                same(gate, gate.record(gate.stubs().back()));
                reject([&] { (void)gate.record({301, Door, Paid}); });
                reject([&] { (void)gate.record({302, Advance, Courtesy}); });
                break;
            }
            if (tally.remaining == 1) {
                constexpr std::array overflow{Stub{301, Door, Paid}, Stub{302, Advance, Courtesy}};
                reject([&] { (void)gate.batch(overflow); });
                check(gate.tally() == tally, "A failed batch consumed the final place");
            }
            gate = gate.record({(std::numeric_limits<std::int64_t>::max)() - guests,
                                guests % 2 == 0 ? Door : Advance, Courtesy});
        }
        if (paid < 200)
            sold = sold.record({paid + 1, paid % 2 == 0 ? Advance : Door, Paid});
    }
    return states;
}
} // namespace

int main() {
    try {
        identity();
        const int states = capacity();
        check(states == 20'301, "Capacity matrix incomplete");
        std::cout << "Sete gate OK: " << states
                  << " occupancy splits, 201 full houses, conflicts and retries\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
