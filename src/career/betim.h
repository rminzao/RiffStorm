#pragma once
#include "booking.h"
#include "itinerary.h"

namespace career::betim {
enum class Amp { Own, Jo };
enum class Reply { PromiseSaturday, RehearseWithLia };
enum class Result { Won, Lost };
enum class Slot { Saturday, Sunday }; // Fita Isolante's set, not Jo's
enum class Exit { LoadGear, Radio, SkipRadio };
enum class Item { VolumePedal, Connector };

// Calendar and show history belong to the campaign. Unknown elapsed time
// cannot be inferred from the player's clock or from the number of retries.
struct SinceDuel {
    int fullMonths;
    int distinctShows;
};

class Visit {
    itinerary::Plan arrival;
    std::optional<Amp> equipment;
    std::optional<Reply> backstage;
    std::optional<Result> initial;
    std::optional<Slot> opening;
    bool performed = false;
    std::optional<Exit> farewell;
    bool pedal = false, connector = false, refusedManager = false;
    std::optional<booking::Date> bookingDate;
    bool returnedFavor = false;
    std::optional<Result> second;

    static void require(bool condition, const char *message) {
        if (!condition)
            throw std::invalid_argument(message);
    }

    // An identical replay is a no-op, including after later decisions.
    template <typename T> static void confirm(std::optional<T> &field, T value) {
        require(!field || *field == value, "Essa escolha já foi confirmada de outra forma.");
        field = value;
    }

    booking::Cents tableCash() const {
        const auto showPay = !performed ? 0 : opening == Slot::Saturday ? 36'000 : 22'000;
        return booking::Cents{arrival.balance()} * 100 + showPay - (pedal ? 9'000 : 0) -
               (connector ? 2'500 : 0);
    }

    bool firstDateResolved() const {
        return bookingDate && (bookingDate->route() == booking::Route::Decline || bookingDate->receipt());
    }

    bool eligibleForRematch(SinceDuel elapsed) const {
        return initial == Result::Lost && firstDateResolved() && elapsed.fullMonths >= 3 &&
               elapsed.distinctShows >= 4;
    }

  public:
    explicit Visit(const itinerary::Plan &plan) : arrival(plan) {
        require(plan.chapter().stage == Stage::Complete && plan.transport().has_value(),
                "Conclua o bar e confirme o transporte antes de Betim.");
    }

    itinerary::Plan journey() const { return arrival; }
    std::optional<Amp> amp() const { return equipment; }
    std::optional<Reply> answer() const { return backstage; }
    std::optional<Result> initialResult() const { return initial; }
    std::optional<Slot> slot() const { return opening; }
    bool openingPlayed() const { return performed; }
    std::optional<Exit> exitChoice() const { return farewell; }
    bool hasPedal() const { return pedal; }
    bool hasConnector() const { return connector; }
    bool hasBlueprint() const { return initial == Result::Won || second == Result::Won; }
    bool owesJo() const { return equipment == Amp::Jo && farewell != Exit::LoadGear && !returnedFavor; }
    bool benchOpen() const { return farewell && !owesJo(); }
    std::optional<booking::Date> date() const { return bookingDate; }
    booking::Cents balance() const { return bookingDate ? bookingDate->balance() : tableCash(); }

    int reputation() const {
        const int showBonus = !performed ? 0 : opening == Slot::Saturday ? 8 : 3;
        return arrival.chapter().reputation + showBonus + (farewell == Exit::Radio ? 3 : 0);
    }
    int ninaTrustDelta() const {
        if (initial != Result::Won || backstage != Reply::PromiseSaturday)
            return 0;
        return opening == Slot::Sunday ? 5 : -10;
    }
    bool liaWantsWrittenDeal() const {
        return initial == Result::Won && backstage == Reply::PromiseSaturday && opening == Slot::Saturday;
    }
    bool liaDebuts() const { return opening == Slot::Sunday; }

    booking::Referral referral() const {
        if (initial != Result::Won)
            return booking::Referral::None;
        if (opening == Slot::Sunday)
            return booking::Referral::Jo;
        return liaWantsWrittenDeal() ? booking::Referral::None : booking::Referral::Beto;
    }

    [[nodiscard]] Visit soundcheck(Amp source) const {
        require(source == Amp::Own || (source == Amp::Jo && arrival.transport()->loanOffered()),
                "O amplificador de Jô não foi oferecido.");
        Visit next = *this;
        confirm(next.equipment, source);
        return next;
    }

    [[nodiscard]] Visit reply(Reply choice) const {
        require(equipment && (choice == Reply::PromiseSaturday || choice == Reply::RehearseWithLia),
                "Confira a passagem de som e a resposta a Jô.");
        Visit next = *this;
        confirm(next.backstage, choice);
        return next;
    }

    [[nodiscard]] Visit duel(Result result, Slot ours) const {
        require(backstage && (result == Result::Won || result == Result::Lost) &&
                    (ours == Slot::Saturday || ours == Slot::Sunday),
                "Falta o acordo ou o resultado do duelo é inválido.");
        require(result == Result::Won || ours == Slot::Sunday, "Jô ganhou o duelo e escolheu o sábado.");
        Visit next = *this;
        confirm(next.initial, result);
        confirm(next.opening, ours);
        return next;
    }

    [[nodiscard]] Visit finishOpening() const {
        require(opening.has_value(), "Resolva o horário antes de tocar.");
        Visit next = *this;
        next.performed = true;
        return next;
    }

    [[nodiscard]] Visit leave(Exit choice) const {
        require(performed, "Falta tocar a abertura.");
        require(choice == Exit::Radio || (equipment == Amp::Jo && choice == Exit::LoadGear) ||
                    (equipment == Amp::Own && choice == Exit::SkipRadio),
                "Saída incompatível com o equipamento usado.");
        Visit next = *this;
        confirm(next.farewell, choice);
        return next;
    }

    // Purchases here belong only to the Betim workshop. Later cities cannot
    // retroactively change the funds used to sign the opening date.
    [[nodiscard]] Visit buy(Item item) const {
        require(item == Item::VolumePedal || item == Item::Connector, "Item desconhecido.");
        Visit next = *this;
        bool &purchased = item == Item::VolumePedal ? next.pedal : next.connector;
        if (purchased)
            return *this;
        require(!bookingDate && benchOpen(), "Bancada de Betim indisponível.");
        require(item != Item::VolumePedal || hasBlueprint(), "Projeto do pedal ainda indisponível.");
        purchased = true;
        require(next.tableCash() >= 0, "Saldo insuficiente para a bancada.");
        return next;
    }

    [[nodiscard]] Visit declineDario() const {
        require(farewell && (!bookingDate || refusedManager), "A negociação com Dário não está aberta.");
        Visit next = *this;
        next.refusedManager = true;
        return next;
    }

    bool canChoose(booking::Route route) const {
        if (!farewell || (refusedManager && route == booking::Route::BeloHorizonte))
            return false;
        if (bookingDate)
            return bookingDate->canChoose(route);
        return booking::Date(tableCash(), referral()).canChoose(route);
    }

    [[nodiscard]] Visit choose(booking::Route route) const {
        require(canChoose(route), "Abertura indisponível.");
        if (bookingDate)
            return *this;
        Visit next = *this;
        next.bookingDate = booking::Date(tableCash(), referral()).choose(route);
        return next;
    }

    [[nodiscard]] Visit depart() const {
        require(bookingDate.has_value(), "Escolha uma data antes de viajar.");
        Visit next = *this;
        next.bookingDate = bookingDate->depart();
        return next;
    }

    [[nodiscard]] Visit settle(std::optional<int> payers = std::nullopt) const {
        require(bookingDate.has_value(), "Não há data para acertar.");
        Visit next = *this;
        next.bookingDate = bookingDate->settle(payers);
        return next;
    }

    // Confirm afternoon setup with Jo in Divinópolis or at the later reunion
    // in Sabará. The original radio appearance and Saturday promise survive.
    [[nodiscard]] Visit helpAtReunion() const {
        if (returnedFavor)
            return *this;
        const bool atFestival =
            bookingDate && bookingDate->route() == booking::Route::Divinopolis && bookingDate->departed();
        require(owesJo() && (atFestival || firstDateResolved()), "O favor não está pendente neste encontro.");
        Visit next = *this;
        next.returnedFavor = true;
        return next;
    }

    bool invitedByLia() const { return second == Result::Won; }
    bool hasPracticeRecording() const { return second == Result::Lost; }
    bool canRematch(SinceDuel elapsed) const { return !second && eligibleForRematch(elapsed); }

    [[nodiscard]] Visit rematch(SinceDuel elapsed, Result result) const {
        require(result == Result::Won || result == Result::Lost, "Revanche inválida.");
        require(eligibleForRematch(elapsed), "Revanche indisponível.");
        Visit next = *this;
        confirm(next.second, result);
        return next;
    }
};
} // namespace career::betim
