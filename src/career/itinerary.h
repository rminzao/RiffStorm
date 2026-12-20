#pragma once
#include "chapter.h"
#include <array>
#include <chrono>
#include <optional>
#include <span>

namespace career::itinerary {
// The route is a projection of story facts, independent of SQLite, SDL and the
// current date. The script gives no month, day or actual date for either gig.
enum class City { Contagem, Betim };
inline constexpr std::chrono::year storyYear{2006};
inline constexpr City chapterOne = City::Contagem;
inline constexpr City nextStop = City::Betim;
inline constexpr std::chrono::minutes curbClock{40}; // 00:40, after the bar
inline constexpr std::chrono::weeks fromBarToBetim{2};

struct Record {
    v1::Event kind;
    int value;
    bool operator==(const Record &) const = default;
};

struct Milestone {
    Record record;
    int cashChange, balance; // v1 uses whole reais
};

enum class Transport { Van, LeaveWithBeto };
enum class Meeting { Backstage, AmpCollection };

struct Offer {
    Transport route;
    int cost, balance;
    bool firstSoundcheck() const { return route == Transport::Van; }
    bool practiceOnOwnGuitar() const { return firstSoundcheck(); }
    Meeting meetJo() const { return firstSoundcheck() ? Meeting::Backstage : Meeting::AmpCollection; }
    bool loanOffered() const { return meetJo() == Meeting::AmpCollection; }
    std::optional<std::chrono::hours> collectTomorrowAt() const {
        if (route == Transport::LeaveWithBeto)
            return std::chrono::hours{12};
        return std::nullopt;
    }
    bool operator==(const Offer &) const = default;
};

// Receiving the offer does not accept the loan or create an obligation to Jô.
inline std::optional<Offer> quote(int cash, Transport route) {
    if (cash < 0 || (route != Transport::Van && route != Transport::LeaveWithBeto))
        throw std::invalid_argument("Transporte ou saldo inválido.");
    const int price = route == Transport::Van ? 60 : 0;
    if (cash < price)
        return std::nullopt;
    return Offer{route, price, cash - price};
}

class Plan {
    State band;
    std::array<Milestone, 4> history{};
    std::size_t used = 0;
    int performances = 0;
    std::optional<Offer> selected;

    void append(Record event) {
        for (const auto &past : milestones()) {
            if (past.record.kind != event.kind)
                continue;
            if (past.record != event)
                throw std::invalid_argument("O mesmo marco recebeu resultados diferentes.");
            return;
        }
        const int before = band.cash;
        v1::apply(band, event.kind, event.value);
        history.at(used++) = {event, band.cash - before, band.cash};
        if (event.kind == v1::Event::Garage || event.kind == v1::Event::Club)
            ++performances;
    }

  public:
    explicit Plan(std::span<const Record> records = {}) {
        for (auto event : records)
            append(event);
    }

    std::span<const Milestone> milestones() const { return {history.data(), used}; }
    State chapter() const { return band; }
    int shows() const { return performances; }
    int balance() const { return selected ? selected->balance : band.cash; }
    std::optional<Offer> transport() const { return selected; }

    std::optional<Offer> preview(Transport route) const {
        if (band.stage != Stage::Complete || (selected && selected->route != route))
            return std::nullopt;
        return quote(band.cash, route);
    }

    // Choosing makes a new projection. Keep the v1 closing balance as the
    // reference so that reapplying the same choice can never charge it twice.
    [[nodiscard]] Plan choose(Transport route) const {
        const auto offer = preview(route);
        if (!offer)
            throw std::invalid_argument("Transporte indisponível neste ponto da carreira.");
        Plan next = *this;
        next.selected = offer;
        return next;
    }
};
} // namespace career::itinerary
