#pragma once
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>

// Proposed first date after Betim. The opening balance already includes the
// bar, the ride home, Betim and any workshop purchases. No v1 event is replayed.
namespace career::booking {
using Cents = std::int64_t;
enum class Referral { None, Jo, Beto };
enum class Route { Divinopolis, SeteLagoas, BeloHorizonte, Decline };

struct Terms {
    Cents travel, guarantee, commission, perPayer;
    int capacity;
    bool operator==(const Terms &) const = default;
};

// A single show, with either a fixed guarantee or a share of paid admissions.
// Dário's fee applies only to the Belo Horizonte date he arranged.
inline constexpr Terms quote(Route route) {
    switch (route) {
    case Route::Divinopolis:
        return {8'000, 35'000, 0, 0, 0};
    case Route::SeteLagoas:
        return {8'000, 0, 0, 1'000 * 25 / 100, 200};
    case Route::BeloHorizonte:
        return {0, 28'000, 28'000 * 10 / 100, 0, 0};
    case Route::Decline:
        return {};
    }
    throw std::invalid_argument("Proposta desconhecida.");
}

struct Receipt {
    Route route;
    std::optional<int> payers;
    Cents travel, gross, commission, balance;
    Cents payout() const { return gross - commission; }
    Cents result() const { return payout() - travel; }
    bool operator==(const Receipt &) const = default;
};

class Date {
    Cents opening;
    Referral referral;
    std::optional<Route> selected;
    bool onRoad = false;
    std::optional<Receipt> paid;

  public:
    explicit Date(Cents cashAtTable, Referral contact) : opening(cashAtTable), referral(contact) {
        if (opening < 0 ||
            (contact != Referral::None && contact != Referral::Jo && contact != Referral::Beto))
            throw std::invalid_argument("Saldo ou indicação inválida.");
    }

    std::optional<Route> route() const { return selected; }
    bool departed() const { return onRoad; }
    std::optional<Receipt> receipt() const { return paid; }
    bool operator==(const Date &) const = default;

    Cents balance() const {
        if (paid)
            return paid->balance;
        return onRoad ? opening - quote(*selected).travel : opening;
    }

    bool canChoose(Route route) const {
        const auto terms = quote(route);
        if (selected)
            return *selected == route;
        if (opening < terms.travel)
            return false;
        return (route != Route::Divinopolis || referral == Referral::Jo) &&
               (route != Route::SeteLagoas || referral == Referral::Beto);
    }

    // Signing fixes a single date without paying the band. Reject an unfunded
    // trip before it could lock the player out of BH or the fallback tape.
    [[nodiscard]] Date choose(Route route) const {
        if (!canChoose(route))
            throw std::invalid_argument("Proposta indisponível para a banda.");
        Date next = *this;
        next.selected = route;
        return next;
    }

    [[nodiscard]] Date depart() const {
        if (!selected || *selected == Route::Decline)
            throw std::invalid_argument("Não há apresentação contratada.");
        Date next = *this;
        next.onRoad = true;
        return next;
    }

    // Call only after a completed show. An unsuccessful performance remains at
    // the departure stage. Replaying a confirmation never charges the ride.
    [[nodiscard]] Date settle(std::optional<int> payers = std::nullopt) const {
        if (!onRoad)
            throw std::invalid_argument("A banda ainda não saiu para a apresentação.");
        if (paid) {
            if (paid->payers != payers)
                throw std::invalid_argument("O acerto já foi confirmado com outra bilheteria.");
            return *this;
        }
        const auto terms = quote(*selected);
        if ((terms.capacity > 0) != payers.has_value() ||
            (payers && (*payers < 0 || *payers > terms.capacity)))
            throw std::invalid_argument("Quantidade de ingressos pagos inválida para esta data.");
        const Cents gross = terms.guarantee + terms.perPayer * payers.value_or(0);
        const Cents net = gross - terms.commission;
        const Cents before = balance();
        if (before > (std::numeric_limits<Cents>::max)() - net)
            throw std::overflow_error("O saldo da banda excede o limite.");
        Date next = *this;
        next.paid = Receipt{*selected, payers, terms.travel, gross, terms.commission, before + net};
        return next;
    }
};
} // namespace career::booking
