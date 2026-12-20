#pragma once
#include "../career/festival_session.h"
#include "betim_contract.h"
#include <optional>
#include <stdexcept>

// Only facts from the previous date and Betim can be recalled. No Sabará
// ticket, payment, written agreement or submitted tape is recorded here.
namespace riffstorm::stage::betim::sabara {
using career::betim::events::History;
using career::betim::festival::Record;
using contract::Line;
using contract::Route;

enum class Afternoon { NotApplicable, Pending, HelpedJo, ExtraLia };
struct Scene {
    std::optional<Route> origin;
    std::optional<career::booking::Receipt> previous;
    Afternoon afternoon = Afternoon::NotApplicable;
    bool rejectedMemory = false;
    Line entrance{}, road{}, terms{}, rehearsal{}, favor{}, promise{}, pedal{}, cable{};
    bool visible() const { return origin.has_value(); }
    bool tapePending() const { return origin == Route::Decline; }
    bool operator==(const Scene &) const = default;
};

[[nodiscard]] inline Scene prepare(const History &history,
                                   const std::optional<Record> &memory = std::nullopt) {
    using career::betim::events::Id;
    using career::betim::festival::Session;
    const auto band = history.visit();
    const auto date = band ? band->date() : std::nullopt;
    if (!date || !date->route() || (date->route() != Route::Decline && !date->receipt()))
        return {};

    Scene scene;
    scene.origin = date->route();
    scene.previous = date->receipt();
    constexpr auto nina = "NINA   /   BATERIA";
    constexpr auto lia = "LIA   /   BAIXO";
    constexpr auto jo = "JÔ VIANA   /   PONTO DE SOLDA";
    constexpr auto dario = "DÁRIO   /   EMPRESÁRIO";

    // Reunion has two possible venues. It proves a festival setup only
    // before settlement. A later favour must never replace Lia's take.
    bool settled = false, helpedHere = false;
    for (const auto &e : history.events()) {
        if (e.command.id == Id::Settlement)
            settled = true;
        if (e.command.id == Id::Reunion) {
            if (settled || scene.tapePending())
                helpedHere = true;
            else
                scene.afternoon = Afternoon::HelpedJo;
        }
    }
    if (scene.origin == Route::Divinopolis) {
        if (scene.afternoon != Afternoon::HelpedJo)
            scene.afternoon = Afternoon::Pending;
        if (memory) {
            try {
                const auto session = Session::resume(history, *memory);
                scene.afternoon = session.liaEncorePossible() ? Afternoon::ExtraLia : Afternoon::HelpedJo;
            } catch (const std::invalid_argument &) {
                // Preserve the confirmed history even when handed another
                // band's rehearsal or an incompatible copy of this one.
                scene.rejectedMemory = true;
            }
        }
    } else
        scene.rejectedMemory = memory.has_value();

    if (scene.tapePending()) {
        scene.entrance = {nina, "“Cadê a caneta? Preciso pôr o nome", "da música na ficha de Sabará.”"};
    } else {
        scene.entrance = {lia, "“Desliga esse ventilador, porra!", "Pisei na ficha de vocês. Tá aqui, ó.”"};
    }
    switch (*scene.origin) {
    case Route::Divinopolis:
        scene.road = {nina, "“Divinópolis pagou o combinado. O refrão",
                      "da garagem até hoje tá na minha cabeça.”"};
        if (scene.afternoon == Afternoon::HelpedJo)
            scene.rehearsal = {jo, "“Em Divinópolis cê segurou a outra alça.",
                               "Abri a bancada. Quer testar a guitarra?”"};
        else if (scene.afternoon == Afternoon::ExtraLia)
            scene.rehearsal = {lia, "“Lembra da nossa passagem em Divinópolis?",
                               "Se tiver bis, eu abro com aquele baixo.”"};
        break;
    case Route::SeteLagoas: {
        const auto net = scene.previous->result();
        scene.road = scene.previous->payers == 0 ? Line{nina, "“Em Sete Lagoas o solo foi inteiro. E nem",
                                                        "um canhoto pago pra colar no bumbo.”"}
                                                 : Line{nina, "“Em Sete Lagoas o solo foi inteiro. Vira",
                                                        "esse saco de canhotos aqui no banco.”"};
        if (net < 0)
            scene.terms = {nina, "“Ficamos no prejuízo. Na próxima eu negocio",
                           "e quero garantia pra tirar a perua da garagem.”"};
        else if (net == 0)
            scene.terms = {nina, "“Deu certinho pra pagar a perua. Vou colar",
                           "cada um desses canhotos no bumbo.”"};
        else
            scene.terms = {nina, "“Pagamos a perua e sobrou. Se pintar outra",
                           "dessas, eu confiro a porta de novo.”"};
        break;
    }
    case Route::BeloHorizonte:
        scene.road = {dario, "“Tem lugar pro meu nome aí na ficha?", "Em BH eu consegui o cachê garantido.”"};
        scene.terms = {nina, "“Duas curtas, sem o solo. Lê a minha via,",
                       "Dário. Tua comissão era só em BH.”"};
        break;
    case Route::Decline:
        scene.road = {nina, "“Se a fita passar na seleção, a gente", "abre cedo e sem bis. Bora caprichar.”"};
        break;
    }

    if (band->owesJo())
        scene.favor = {jo, "“Tô contando com teu braço em Sabará.", "A bancada só abre depois da montagem.”"};
    else if (helpedHere)
        scene.favor = {jo, "“A última caixa já tá no lugar. Aqui em",
                       "Sabará a gente acertou. Bancada aberta!”"};
    if (band->liaWantsWrittenDeal())
        scene.promise = {lia, "“Depois daquele sábado, quero por escrito.",
                         "Minha entrada, minha música e a via de cima.”"};
    if (band->hasPedal())
        scene.pedal = {nina, "“Pisa devagar no pedal de volume. Deixa",
                       "a primeira nota crescer por cima do baixo.”"};
    if (band->hasConnector())
        scene.cable = scene.tapePending()
                          ? Line{nina, "“Se pedirem o cabo emprestado, procura",
                                 "a fita vermelha na hora de devolver.”"}
                          : Line{"GUITARRISTA   /   OUTRA BANDA", "“Me empresta esse cabo da fita vermelha?",
                                 "O meu foi pro saco na passagem.”"};
    return scene;
}
} // namespace riffstorm::stage::betim::sabara