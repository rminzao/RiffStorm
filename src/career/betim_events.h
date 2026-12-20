#pragma once
#include "betim.h"
#include <cstdint>
#include <span>
#include <vector>

namespace career::betim::events {
// Stable keys within ONE career and this chapter's opening date. The ordinal
// orders choices and is deliberately independent of the key (optional purchases,
// declining Dário, helping Jo before or after the next show).
enum class Id : std::int32_t {
    Transport = 1,
    Amp = 2,
    Reply = 3,
    Duel = 4,
    Opening = 5,
    Exit = 6,
    Pedal = 7,
    Connector = 8,
    DeclineDario = 9,
    Contract = 10,
    Depart = 11,
    Settlement = 12,
    Reunion = 13,
    Rematch = 14
};

inline constexpr std::int32_t version = 1;

// Arguments are the integer enum values of the versioned scenario. Do not
// silently reinterpret an old value after changing the underlying enum.
struct Command {
    Id id{};
    std::optional<int> first{}, second{}, third{};
    bool operator==(const Command &) const = default;

    void expect(int count) const {
        if (first.has_value() != (count >= 1) || second.has_value() != (count >= 2) ||
            third.has_value() != (count >= 3))
            throw std::invalid_argument("Argumentos incompatíveis com o evento de Betim.");
    }

    template <class T> T choice() const {
        expect(1);
        return static_cast<T>(*first);
    }
};

struct Event {
    std::int32_t rules{};
    std::int64_t ordinal{};
    Command command;
    booking::Cents delta{};
    booking::Cents balance{};
    bool operator==(const Event &) const = default;
};

class History {
    itinerary::Plan chapterOne;
    std::optional<Visit> current;
    std::vector<Event> log;

    // Only dispatch. Visit owns eligibility, prices and consequences.
    Visit advance(const Command &action) const {
        if (action.id == Id::Transport)
            return Visit(chapterOne.choose(action.choice<itinerary::Transport>()));
        if (!current)
            throw std::invalid_argument("Falta a viagem depois do bar.");
        const auto &visit = *current;
        switch (action.id) {
        case Id::Amp:
            return visit.soundcheck(action.choice<Amp>());
        case Id::Reply:
            return visit.reply(action.choice<Reply>());
        case Id::Duel:
            action.expect(2);
            return visit.duel(Result(*action.first), Slot(*action.second));
        case Id::Opening:
            action.expect(0);
            return visit.finishOpening();
        case Id::Exit:
            return visit.leave(action.choice<Exit>());
        case Id::Pedal:
        case Id::Connector:
            action.expect(0);
            return visit.buy(action.id == Id::Pedal ? Item::VolumePedal : Item::Connector);
        case Id::DeclineDario:
            action.expect(0);
            return visit.declineDario();
        case Id::Contract:
            return visit.choose(action.choice<booking::Route>());
        case Id::Depart:
            action.expect(0);
            return visit.depart();
        case Id::Settlement:
            // A count of zero is distinct from a show paid at a fixed rate.
            action.expect(action.first ? 1 : 0);
            return visit.settle(action.first);
        case Id::Reunion:
            action.expect(0);
            return visit.helpAtReunion();
        case Id::Rematch:
            action.expect(3);
            return visit.rematch({*action.first, *action.second}, Result(*action.third));
        default:
            throw std::invalid_argument("Evento de Betim desconhecido.");
        }
    }

    // Return the canonical event, including its ORIGINAL running balance when
    // a confirmation is sent again. There can be at most one row per key.
    const Event &apply(const Command &action) {
        for (const auto &past : log) {
            if (past.command.id == action.id) {
                if (past.command != action)
                    throw std::invalid_argument("Evento já confirmado com outra decisão.");
                return past;
            }
        }
        const auto before = balance();
        current = advance(action);
        const auto after = balance();
        log.push_back({version, std::int64_t(log.size()) + 1, action, after - before, after});
        return log.back();
    }

  public:
    explicit History(const itinerary::Plan &source) : chapterOne(source) {
        if (source.chapter().stage != Stage::Complete || source.transport())
            throw std::invalid_argument("A origem precisa terminar no bar, antes do transporte.");
    }

    booking::Cents balance() const {
        return current ? current->balance() : booking::Cents{chapterOne.balance()} * 100;
    }
    std::optional<Visit> visit() const { return current; }
    std::span<const Event> events() const & { return log; }
    std::span<const Event> events() const && = delete;

    [[nodiscard]] History record(const Command &action) const {
        History next = *this;
        next.apply(action);
        return next;
    }

    // Never expose a partially replayed batch. The stored amounts are checked
    // against the domain result, never used as input to finance the next step.
    [[nodiscard]] History resume(std::span<const Event> batch) const {
        History next = *this;
        for (const auto &event : batch) {
            if (event.rules != version || event.ordinal <= 0 ||
                event.ordinal > std::int64_t(next.log.size()) + 1)
                throw std::invalid_argument("Versão ou sequência de eventos inválida.");
            if (next.apply(event.command) != event)
                throw std::invalid_argument("O registro não confere com a história da banda.");
        }
        return next;
    }
};
} // namespace career::betim::events
