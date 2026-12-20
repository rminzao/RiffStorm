#pragma once
#include "../stage/sabara.h"
#include <optional>
#include <string_view>

// Read-only notes for the dressing room. Recalling a rehearsal does not
// grant an encore, a signed agreement or the separate invitation from a rematch.
namespace tour::sabara::entry {
using riffstorm::stage::betim::sabara::Afternoon;
using riffstorm::stage::betim::sabara::Line;

struct View {
    bool backstage{}, rejectedMemory{};
    Afternoon afternoon = Afternoon::NotApplicable;
    Line rehearsal{}, writtenDeal{}, pedal{};
    std::string_view countIn{}, missing{};
    bool operator==(const View &) const = default;
};

[[nodiscard]] inline View
project(const career::betim::events::History &history,
        const std::optional<career::betim::festival::Record> &record = std::nullopt) {
    const auto scene = riffstorm::stage::betim::sabara::prepare(history, record);
    View view;
    view.backstage = scene.previous.has_value();
    view.rejectedMemory = scene.rejectedMemory;
    view.afternoon = scene.afternoon;
    // The band's equipment and Lia's request survive a refusal. A pending
    // garage tape is not evidence that the band reached the festival.
    view.writtenDeal = scene.promise;
    view.pedal = scene.pedal;

    if (scene.rejectedMemory)
        view.missing = "A passagem informada não confere com a viagem.";
    else if (scene.afternoon == Afternoon::Pending)
        view.missing = "A passagem extra com Lia não está confirmada.";
    else if (view.backstage && scene.afternoon == Afternoon::ExtraLia) {
        // scene.rehearsal can also be Jo speaking after helping with setup.
        // Only Lia's recorded afternoon establishes this count-in.
        view.rehearsal = scene.rehearsal;
        view.countIn = view.pedal ? "Três vazio. No quatro, abra o pedal devagar."
                                  : "Três vazio. A guitarra entra no quatro.";
    }
    return view;
}
} // namespace tour::sabara::entry
