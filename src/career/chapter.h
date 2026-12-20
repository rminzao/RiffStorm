#pragma once
#include <stdexcept>

namespace career {
enum class Stage { Decision, Garage, Club, Complete };
enum class Choice { None, Rehearse, Promote };
inline constexpr int upgradeCost = 150;

struct State {
    Stage stage = Stage::Decision;
    Choice choice = Choice::None;
    int cash = 0, reputation = 0, chemistry = 50, guitar = 1, lastPay = 0, lastAccuracy = 0;
    bool operator==(const State &) const = default;
};

inline bool canUpgrade(const State &s) {
    return s.stage == Stage::Club && s.guitar == 1 && s.cash >= upgradeCost;
}

inline int payout(const State &s, int accuracy) {
    if (accuracy < 0 || accuracy > 100)
        throw std::invalid_argument("Porcentagem de acertos inválida.");
    if (s.stage == Stage::Garage)
        return 100 + accuracy + (s.choice == Choice::Promote ? 25 : 0);
    if (s.stage == Stage::Club)
        return 200 + 2 * accuracy + 3 * s.reputation + (s.chemistry >= 60 ? 80 : 0) +
               (s.guitar == 2 ? 100 : 0);
    return 0;
}

// The v1 save records the player's actions. Preserve these rules when migrating
// old campaigns, otherwise a balance patch would retroactively change payouts.
namespace v1 {
enum class Event { Decision = 1, Garage = 2, Upgrade = 3, Club = 4 };

inline bool allowed(const State &s, Event event) {
    switch (event) {
    case Event::Decision:
        return s.stage == Stage::Decision;
    case Event::Garage:
        return s.stage == Stage::Garage;
    case Event::Upgrade:
        return canUpgrade(s);
    case Event::Club:
        return s.stage == Stage::Club;
    }
    return false;
}

inline void apply(State &s, Event event, int value) {
    if (!allowed(s, event))
        throw std::runtime_error("Sequência de eventos inválida na carreira.");
    switch (event) {
    case Event::Decision:
        if (value == int(Choice::Rehearse)) {
            s.chemistry += 15;
        } else if (value == int(Choice::Promote)) {
            s.reputation += 12;
            s.chemistry -= 5;
        } else {
            throw std::invalid_argument("Escolha de carreira inválida.");
        }
        s.choice = Choice(value);
        s.stage = Stage::Garage;
        break;
    case Event::Upgrade:
        if (value != upgradeCost)
            throw std::runtime_error("Preço de guitarra inválido na carreira.");
        s.cash -= upgradeCost;
        s.guitar = 2;
        break;
    case Event::Garage:
    case Event::Club:
        s.lastPay = payout(s, value);
        s.lastAccuracy = value;
        s.cash += s.lastPay;
        s.reputation += 5 + value / 10 + (s.guitar == 2 ? 5 : 0);
        s.chemistry += value >= 80 ? 5 : value < 50 ? -5 : 0;
        s.stage = event == Event::Garage ? Stage::Club : Stage::Complete;
        break;
    }
}
} // namespace v1
} // namespace career
