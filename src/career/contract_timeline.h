#pragma once
#include "festival_session.h"
#include <algorithm>
#include <optional>
#include <variant>
#include <vector>

// Narrative order, not a civil calendar or a source of performance IDs.
// No sequence position is a date or a count of months since the duel.
namespace career::betim::timeline {
enum class Place { Unknown, Contagem, Betim, Divinopolis, BeloHorizonte, SeteLagoas, Sabara };
enum class Moment { Unspecified, SaturdayOpening, SundayOpening, FestivalAfternoon, ShowNight, LaterMeeting };
enum class Contract { None, Declined, Signed, AwaitingSettlement, Settled };
enum class Favor { Unknown, OwnGear, Pending, PaidBetim, PaidDivinopolis, PaidSabara, PaidUnknownPlace };
enum class Afternoon { NotApplicable, Unrecorded, SetupJo, ExtraLia };
enum class Admissions { NotApplicable, Unrecorded, PayerCountOnly };

// Lia's extra rehearsal has no ledger ordinal. Its confirmed choice is
// placed just after Depart, never disguised as a synthetic event or show.
struct Step {
    std::variant<itinerary::Record, events::Event, festival::Choice> source;
    Place place;
    Moment moment = Moment::Unspecified;
    bool operator==(const Step &) const = default;
};

struct View {
    std::vector<Step> order;
    // An empty Betim History has no public v1 milestones. Use project(plan)
    // for that earlier chapter rather than deducing decisions from cash.
    std::optional<State> contagem;
    std::optional<itinerary::Offer> transport;
    booking::Cents balance{};
    int documentedShows{};
    std::optional<Reply> answer;
    std::optional<Slot> assigned;
    std::optional<int> ninaTrustDelta;
    std::optional<bool> liaDebut;
    bool writtenDealRequested{}, rematchInvitation{}, practiceRecording{};
    Favor favor = Favor::Unknown;
    Contract contract = Contract::None;
    std::optional<booking::Route> route;
    Afternoon afternoon = Afternoon::NotApplicable;
    Admissions admissions = Admissions::NotApplicable;
    std::optional<booking::Receipt> receipt;
    bool operator==(const View &) const = default;
};

[[nodiscard]] inline View project(const itinerary::Plan &plan) {
    View view;
    view.contagem = plan.chapter();
    view.balance = booking::Cents{plan.balance()} * 100;
    view.transport = plan.transport();
    view.documentedShows = plan.shows();
    for (const auto &step : plan.milestones())
        view.order.push_back({step.record, Place::Contagem});
    return view;
}

[[nodiscard]] inline View project(const events::History &history,
                                  const std::optional<festival::Record> &record = {}) {
    using booking::Route;
    using events::Id;
    bool extra = false;
    if (record) {
        const auto session = festival::Session::resume(history, *record);
        if (!std::ranges::equal(history.events(), session.history().events()))
            throw std::invalid_argument("A montagem de Divinópolis ainda não foi registrada.");
        extra = session.liaEncorePossible();
    }
    const auto band = history.visit();
    if (!band) {
        View empty;
        empty.balance = history.balance();
        return empty;
    }

    auto view = project(band->journey());
    view.balance = history.balance();
    view.answer = band->answer();
    view.assigned = band->slot();
    if (band->initialResult())
        view.ninaTrustDelta = band->ninaTrustDelta();
    if (band->openingPlayed())
        view.liaDebut = band->liaDebuts();
    view.writtenDealRequested = band->liaWantsWrittenDeal();
    view.rematchInvitation = band->invitedByLia();
    view.practiceRecording = band->hasPracticeRecording();
    if (band->amp())
        view.favor = band->amp() == Amp::Own ? Favor::OwnGear : Favor::Pending;
    if (band->exitChoice() == Exit::LoadGear)
        view.favor = Favor::PaidBetim;

    const auto date = band->date();
    if (date)
        view.route = date->route();
    Place destination = Place::Unknown;
    for (const auto &event : history.events()) {
        Step step{event, Place::Betim};
        switch (event.command.id) {
        case Id::Transport:
            step.place = Place::Contagem;
            break;
        case Id::Opening:
            step.moment = view.assigned == Slot::Saturday ? Moment::SaturdayOpening : Moment::SundayOpening;
            ++view.documentedShows;
            break;
        case Id::Contract:
            view.contract = view.route == Route::Decline ? Contract::Declined : Contract::Signed;
            if (view.route == Route::SeteLagoas)
                view.admissions = Admissions::Unrecorded;
            break;
        case Id::Depart:
            view.contract = Contract::AwaitingSettlement;
            if (view.route == Route::Divinopolis) {
                destination = Place::Divinopolis;
                view.afternoon = extra ? Afternoon::ExtraLia : Afternoon::Unrecorded;
            } else if (view.route == Route::SeteLagoas)
                destination = Place::SeteLagoas;
            else if (view.route == Route::BeloHorizonte)
                destination = Place::BeloHorizonte;
            step.place = destination;
            break;
        case Id::Settlement:
            // Only the receipt confirms this show in History. An unpaid
            // date does not distinguish a failed attempt from a pending one.
            view.receipt = date.value().receipt().value();
            view.contract = Contract::Settled;
            if (view.receipt->payers.has_value())
                view.admissions = Admissions::PayerCountOnly;
            step.place = destination;
            step.moment = Moment::ShowNight;
            ++view.documentedShows;
            break;
        case Id::Reunion:
            if (view.contract == Contract::Settled) {
                step.place = Place::Sabara;
                step.moment = Moment::LaterMeeting;
                view.favor = Favor::PaidSabara;
            } else if (view.contract == Contract::AwaitingSettlement && view.route == Route::Divinopolis) {
                step.place = Place::Divinopolis;
                step.moment = Moment::FestivalAfternoon;
                view.favor = Favor::PaidDivinopolis;
                view.afternoon = Afternoon::SetupJo;
            } else {
                // The domain also permits help after declining all dates.
                // This says nothing about a tape submission or its selection.
                step.place = Place::Unknown;
                view.favor = Favor::PaidUnknownPlace;
            }
            break;
        case Id::Rematch:
            step.place = Place::Unknown;
            break;
        case Id::Amp:
            // Jo offers the loan when collecting the amp in Contagem.
            // With the van the band selects its own amp at the venue.
            step.place = view.transport.value().loanOffered() ? Place::Contagem : Place::Betim;
            break;
        case Id::Reply:
        case Id::Duel:
        case Id::Exit:
        case Id::Pedal:
        case Id::Connector:
        case Id::DeclineDario:
            break;
        }
        view.order.push_back(step);
        if (extra && event.command.id == Id::Depart)
            view.order.push_back({festival::Choice::ExtraLia, Place::Divinopolis, Moment::FestivalAfternoon});
    }
    return view;
}
} // namespace career::betim::timeline