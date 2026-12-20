#pragma once
#include "../career/festival_session.h"
#include "../career/sete_gate.h"
#include <algorithm>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <utility>

namespace tour::settlement {
using career::betim::Visit;
using career::betim::events::History;
using career::betim::events::Id;
using career::booking::Route;
using career::sete::Gate;
namespace afternoon = career::betim::festival;

enum class Outcome { Failed, Abandoned, Practice, Completed };
enum class Page { Review, Paid, Exit };
enum class Command { None, Back, Confirm, Done };

// An explicit result supplied by the rehearsal host for one completed show.
// Copies of THIS proof share the same one-time confirmation. Neither ticket
// IDs nor the festival record can be recovered from the event count alone.
class Proof {
    friend class Controller;

    struct Payment {
        History paid;
        std::optional<Gate> tickets;
    };

    struct Show {
        const History origin;
        const std::optional<afternoon::Record> record;
        std::mutex lock;
        std::optional<Payment> accepted;
        Show(const History &start, std::optional<afternoon::Record> memory)
            : origin(start), record(std::move(memory)) {}
    };

    std::shared_ptr<Show> show;

  public:
    Proof(const History &start, Outcome outcome, std::optional<afternoon::Record> record = std::nullopt) {
        const auto band = start.visit();
        const auto date = band ? band->date() : std::nullopt;
        const auto rows = start.events();
        if (outcome != Outcome::Completed || !date || !date->departed() || date->receipt() ||
            date->route() == Route::Decline || rows.empty() ||
            (rows.back().command.id != Id::Depart && rows.back().command.id != Id::Reunion))
            throw std::invalid_argument("É preciso concluir o show contratado antes de receber.");

        if (record) {
            if (date->route() != Route::Divinopolis)
                throw std::invalid_argument("A escolha do festival pertence a Divinópolis.");
            // A saved setup cannot insert a missing Reunion at payment time.
            const auto festival = afternoon::Session::resume(start, *record);
            if (!std::ranges::equal(rows, festival.history().events()))
                throw std::invalid_argument("A montagem de Divinópolis ainda não foi confirmada.");
        }
        show = std::make_shared<Show>(start, std::move(record));
    }
};

class Controller {
    Proof proof;
    History log;
    std::optional<Gate> tickets;
    Page current = Page::Review;

    // History carries the complete v1 facts and ordered trip, not a band
    // UUID. Identical histories from different profiles require host identity.
    static bool extends(const History &saved, const History &start) {
        const auto visit = saved.visit();
        if (!visit || saved.events().size() < start.events().size())
            return false;
        const auto left = visit->journey();
        const auto right = start.visit().value().journey();
        return left.chapter() == right.chapter() &&
               std::ranges::equal(left.milestones(), right.milestones(), std::ranges::equal_to{},
                                  &career::itinerary::Milestone::record,
                                  &career::itinerary::Milestone::record) &&
               std::ranges::equal(saved.events().first(start.events().size()), start.events());
    }

    std::optional<int> payers() const {
        if (tickets)
            return tickets->tally().payers;
        return std::nullopt;
    }

    // Call under the proof's lock. A different presentation order is fine,
    // replacing any ticket (including a guest) is not.
    void restore(const Proof::Payment &payment) {
        if (tickets.has_value() != payment.tickets.has_value() ||
            (tickets && !std::ranges::is_permutation(tickets->stubs(), payment.tickets->stubs())))
            throw std::invalid_argument("Os canhotos não são os mesmos do acerto confirmado.");
        if (log.events().size() == proof.show->origin.events().size())
            log = payment.paid;
        else if (!extends(log, payment.paid))
            throw std::invalid_argument("O acerto não confere com a história do show.");
        current = Page::Paid;
    }

    void confirm() {
        auto &show = *proof.show;
        const std::lock_guard guard(show.lock);
        if (show.accepted) {
            restore(*show.accepted);
            return;
        }
        auto paid = log.record({Id::Settlement, payers()});
        show.accepted.emplace(Proof::Payment{paid, tickets});
        log = std::move(paid);
        current = Page::Paid;
    }

  public:
    Controller(const History &saved, const Proof &completed, std::optional<Gate> gate = std::nullopt)
        : proof(completed), log(saved), tickets(std::move(gate)) {
        if (!proof.show || !extends(log, proof.show->origin))
            throw std::invalid_argument("O comprovante pertence a outra apresentação.");
        if ((route() == Route::SeteLagoas) != tickets.has_value())
            throw std::invalid_argument("Só Sete Lagoas exige a conferência dos canhotos.");
        const std::lock_guard guard(proof.show->lock);
        if (proof.show->accepted)
            restore(*proof.show->accepted);
        else if (log.events().size() != proof.show->origin.events().size())
            throw std::invalid_argument("O show já avançou sem este comprovante.");
    }

    Page page() const { return current; }
    const History &history() const { return log; }
    Visit visit() const { return log.visit().value(); }
    Route route() const { return visit().date().value().route().value(); }
    career::booking::Cents balance() const { return log.balance(); }
    std::optional<career::sete::Tally> tally() const {
        if (tickets)
            return tickets->tally();
        return std::nullopt;
    }
    std::optional<afternoon::Session> festival() const {
        if (proof.show->record)
            return afternoon::Session::resume(log, *proof.show->record);
        return std::nullopt;
    }
    // Date::settle is a pure projection. Only the confirmation writes an event.
    career::booking::Receipt receipt() const {
        return visit().date().value().settle(payers()).receipt().value();
    }

    Command command(int row) const {
        if (current == Page::Review) {
            if (row == 0)
                return Command::Back;
            if (row == 1)
                return Command::Confirm;
        }
        if (current == Page::Paid && row == 0)
            return Command::Done;
        return Command::None;
    }

    int count() const { return current == Page::Review ? 2 : current == Page::Paid ? 1 : 0; }

    bool back() {
        if (current == Page::Exit)
            return false;
        current = Page::Exit;
        return true;
    }

    bool choose(int row) {
        switch (command(row)) {
        case Command::Back:
        case Command::Done:
            return back();
        case Command::Confirm:
            confirm();
            return true;
        case Command::None:
            return false;
        }
        return false;
    }
};
} // namespace tour::settlement
