#pragma once
#include "betim_events.h"
#include <algorithm>
#include <optional>
#include <stdexcept>

// In-memory rehearsal only. Lia's extra soundcheck has no event ID and
// cannot be inferred from a trip that happens to have no Reunion yet.
namespace career::betim::festival {
enum class Choice { HelpJo, ExtraLia };

class Record {
    friend class Session;
    events::History arrival;
    Choice selected;

    Record(const events::History &origin, Choice choice) : arrival(origin), selected(choice) {}
};

class Session {
    using History = events::History;
    using Id = events::Id;
    History log;
    std::optional<Record> confirmed;

    // A History has no career, band or musician UUID. The exact v1 records
    // plus the complete ordered trip are the strongest available binding.
    static bool sameTrip(const History &candidate, const History &origin) {
        const auto band = candidate.visit();
        if (!band || candidate.events().size() < origin.events().size())
            return false;
        const auto left = band->journey();
        const auto right = origin.visit().value().journey();
        return left.chapter() == right.chapter() &&
               std::ranges::equal(left.milestones(), right.milestones(), std::ranges::equal_to{},
                                  &itinerary::Milestone::record, &itinerary::Milestone::record) &&
               std::ranges::equal(candidate.events().first(origin.events().size()), origin.events());
    }

  public:
    explicit Session(const History &arrival) : log(arrival) {
        const auto band = log.visit();
        const auto date = band ? band->date() : std::nullopt;
        if (log.events().empty() || log.events().back().command.id != Id::Depart || !date ||
            date->route() != booking::Route::Divinopolis || !date->departed() || date->receipt())
            throw std::invalid_argument("A passagem extra exige a chegada ao festival de Divinópolis.");
    }

    const History &history() const { return log; }
    Visit visit() const { return log.visit().value(); }
    booking::Cents balance() const { return log.balance(); }
    std::optional<Choice> choice() const {
        if (confirmed)
            return confirmed->selected;
        return std::nullopt;
    }

    // Participation at Sabará is separate from an invitation after a rematch.
    bool liaEncorePossible() const { return choice() == Choice::ExtraLia; }

    bool canChoose(Choice option) const {
        return !confirmed && (option == Choice::ExtraLia || (option == Choice::HelpJo && visit().owesJo()));
    }

    [[nodiscard]] Session choose(Choice option) const {
        if (choice() == option)
            return *this;
        if (!canChoose(option))
            throw std::invalid_argument("Horário ocupado ou favor indisponível no festival.");
        Session next = *this;
        next.confirmed = Record(log, option);
        if (option == Choice::HelpJo)
            next.log = log.record({Id::Reunion});
        return next;
    }

    [[nodiscard]] Record record() const {
        if (!confirmed)
            throw std::invalid_argument("Ainda não há uma escolha para guardar no festival.");
        return *confirmed;
    }

    [[nodiscard]] static Session resume(const History &saved, const Record &memory) {
        if (!sameTrip(saved, memory.arrival))
            throw std::invalid_argument("A escolha não pertence a esta viagem.");
        auto restored = Session(memory.arrival).choose(memory.selected);
        const auto tail = saved.events().subspan(memory.arrival.events().size());
        if (tail.empty())
            return restored;

        // A setup before payment is in Divinópolis. After payment the same
        // Reunion ID can mean Sabará. Never reinterpret one as the other.
        if (tail.front().command.id != (memory.selected == Choice::HelpJo ? Id::Reunion : Id::Settlement))
            throw std::invalid_argument("A montagem e a passagem extra ocupam o mesmo horário.");
        restored.log = saved;
        return restored;
    }

    [[nodiscard]] Session resume(const Record &memory) const {
        if (confirmed && confirmed->selected != memory.selected)
            throw std::invalid_argument("A banda já confirmou outra escolha para a tarde.");
        return resume(log, memory);
    }
};
} // namespace career::betim::festival
