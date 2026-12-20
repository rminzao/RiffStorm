#pragma once
#include "../career/betim_recap.h"
#include "../career/betim_workshop.h"
#include "sete_preview.h"
#include <array>
#include <optional>
#include <utility>
#include <vector>

namespace tour::table {
namespace workshop = career::betim::workshop;
using career::betim::Visit;
using career::betim::events::History;

enum class Page {
    Receipt,
    Bench,
    Guitar,
    Pedal,
    Connector,
    Pool,
    Offers,
    Offer,
    Simulation,
    Confirm,
    Refusals,
    RefuseDario,
    RefusedDario,
    RefuseAll,
    Closed,
    Exit
};
enum class Command {
    None,
    Back,
    Bench,
    Guitar,
    Pedal,
    Connector,
    Pool,
    Offers,
    Divinopolis,
    SeteLagoas,
    BeloHorizonte,
    Review,
    Simulate,
    Refusals,
    RefuseDario,
    RefuseAll,
    Buy,
    Sign,
    DeclineDario,
    DeclineAll,
    Done
};

// Navigation owns no money. All accepted decisions go through the same
// workshop as the history replay. A proposal never departs or pays a show.
class Controller {
    using Key = workshop::Action;
    struct Step {
        Page page;
        std::optional<Key> focus{};
    };
    using Rows = std::array<Command, 2>;
    static constexpr std::array offers{std::pair{Key::Divinopolis, Command::Divinopolis},
                                       std::pair{Key::SeteLagoas, Command::SeteLagoas},
                                       std::pair{Key::BeloHorizonte, Command::BeloHorizonte}};

    Visit receipt;
    History log;
    workshop::Board options;
    std::optional<tour::sete::Preview> risk;
    std::vector<Step> path{{Page::Receipt}};

    Rows proposals() const {
        Rows result{};
        std::size_t index = 0;
        // The chapter gives one local referral at most, plus Dário.
        for (const auto &[action, button] : offers)
            if (options.get(action).available())
                result.at(index++) = button;
        return result;
    }

    Rows rows() const {
        using enum Command;
        switch (page()) {
        case Page::Receipt:
            return {Bench, Pool};
        case Page::Bench:
            return {Guitar, Pool};
        case Page::Guitar:
            return {Pedal, Connector};
        case Page::Pedal:
        case Page::Connector:
            return {Back, focus()->available() ? Buy : None};
        case Page::Pool:
            return proposals()[0] == None ? Rows{RefuseAll} : Rows{Offers, Refusals};
        case Page::Offers:
            return proposals();
        case Page::Offer:
            return {Review, path.back().focus == Key::SeteLagoas ? Simulate : None};
        case Page::Simulation:
            return {Back};
        case Page::Confirm:
            return {Back, Sign};
        case Page::Refusals:
            return options.get(Key::DeclineDario).available() ? Rows{RefuseDario, RefuseAll}
                                                              : Rows{RefuseAll};
        case Page::RefuseDario:
            return {Back, DeclineDario};
        case Page::RefusedDario:
            return {proposals()[0] == None ? RefuseAll : Offers};
        case Page::RefuseAll:
            return {Back, DeclineAll};
        case Page::Closed:
            return {Done};
        case Page::Exit:
            return {};
        }
        return {};
    }

    bool open(Page next, std::optional<Key> key = std::nullopt) {
        path.push_back({next, key});
        return true;
    }

    bool accept(Command button) {
        const auto selected = focus();
        if (!selected || !selected->available())
            return false;
        auto updated = workshop::confirm(log, selected->action);
        auto board = workshop::preview(updated);
        log = std::move(updated);
        options = board;

        // Remove both refusal prompts so Back reaches the pool table with
        // the referral intact. Never leave a second live confirmation row.
        if (button == Command::DeclineDario) {
            path.pop_back();
            path.back() = {Page::RefusedDario};
        } else if (button != Command::Buy) {
            path.resize(1);
            path.front() = {Page::Closed, selected->action};
        }
        return true;
    }

    Controller(const Visit &completed, History confirmed)
        : receipt(completed), log(std::move(confirmed)), options(workshop::preview(log)) {}

  public:
    Controller(const career::itinerary::Plan &plan, const Visit &completed)
        : Controller(completed, career::betim::recap::evidence(plan, completed)) {}

    // Recover the opening separately from the decisions already made at the
    // table. No cursor, menu stack or unconfirmed purchase is part of a save.
    [[nodiscard]] static Controller resume(const career::itinerary::Plan &plan, const History &saved) {
        using career::betim::events::Id;
        constexpr std::size_t openingSize = 6;
        const auto rows = saved.events();
        if (rows.size() < openingSize || rows[openingSize - 1].command.id != Id::Exit)
            throw std::invalid_argument("Falta confirmar a saída de Betim.");
        for (const auto &row : rows.subspan(openingSize)) {
            const auto id = row.command.id;
            if (id != Id::Pedal && id != Id::Connector && id != Id::DeclineDario && id != Id::Contract)
                throw std::invalid_argument("A história já avançou além da mesa de Betim.");
        }

        // The replay verifies cash. Evidence also compares the original v1
        // milestones, even when two different performances paid the same.
        const auto opening = History(plan).resume(rows.first(openingSize)).visit().value();
        Controller table(opening, career::betim::recap::evidence(saved, opening));
        if (table.options.selected) {
            for (const auto &option : table.options.options) {
                if (option.route == table.options.selected) {
                    table.path.front() = {Page::Closed, option.action};
                    return table;
                }
            }
            throw std::invalid_argument("A data registrada não pertence à mesa de Betim.");
        }
        return table;
    }

    Page page() const { return path.back().page; }
    const Visit &opening() const { return receipt; }
    Visit visit() const { return log.visit().value(); }
    const History &history() const { return log; }
    const workshop::Board &board() const { return options; }
    // The projection belongs to a single visit to the simulation page.
    tour::sete::Preview &simulation() { return risk.value(); }
    const tour::sete::Preview &simulation() const { return risk.value(); }
    std::optional<workshop::Option> focus() const {
        if (const auto key = path.back().focus)
            return options.get(*key);
        return std::nullopt;
    }

    int count() const {
        const auto buttons = rows();
        return buttons[0] == Command::None ? 0 : buttons[1] == Command::None ? 1 : 2;
    }

    Command command(int row) const { return row < 0 || row > 1 ? Command::None : rows()[row]; }

    bool back() {
        if (page() == Page::Exit)
            return false;
        if (page() == Page::Simulation)
            risk.reset();
        if (path.size() > 1)
            path.pop_back();
        else
            path.front() = {Page::Exit};
        return true;
    }

    bool choose(int row) {
        const auto button = command(row);
        switch (button) {
        case Command::None:
            return false;
        case Command::Back:
        case Command::Done:
            return back();
        case Command::Bench:
            return open(Page::Bench);
        case Command::Guitar:
            return open(Page::Guitar);
        case Command::Pedal:
            return open(Page::Pedal, Key::Pedal);
        case Command::Connector:
            return open(Page::Connector, Key::Connector);
        case Command::Pool:
            return open(Page::Pool);
        case Command::Offers:
            return open(Page::Offers);
        case Command::Divinopolis:
        case Command::SeteLagoas:
        case Command::BeloHorizonte:
            for (const auto &[key, command] : offers)
                if (button == command)
                    return open(Page::Offer, key);
            return false;
        case Command::Simulate: {
            auto fresh = tour::sete::Preview::open(log);
            if (!fresh)
                return false;
            open(Page::Simulation, Key::SeteLagoas);
            risk = std::move(fresh);
            return true;
        }
        case Command::Review:
            return open(Page::Confirm, path.back().focus);
        case Command::Refusals:
            return open(Page::Refusals);
        case Command::RefuseDario:
            return open(Page::RefuseDario, Key::DeclineDario);
        case Command::RefuseAll:
            return open(Page::RefuseAll, Key::DeclineAll);
        case Command::Buy:
        case Command::Sign:
        case Command::DeclineDario:
        case Command::DeclineAll:
            return accept(button);
        }
        return false;
    }
};
} // namespace tour::table
