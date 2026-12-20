#pragma once
#include "../career/festival_session.h"
#include "betim_contract.h"

// The afternoon in Divinópolis, after the ride and before settlement. This
// is only a read model. A review never calls choose() or fabricates a record.
namespace riffstorm::stage::betim::festival {
using career::betim::festival::Choice;
using career::betim::festival::Session;
using contract::Line;

enum class Cut { Hidden, Clash, Free, ReviewJo, ReviewLia, Helped, Rehearsed };
struct Frame {
    Cut cut = Cut::Hidden;
    Line line{};
    std::string_view context, detail;
    bool visible() const { return cut != Cut::Hidden; }
    bool operator==(const Frame &) const = default;
};

[[nodiscard]] inline Frame frame(const Session &session, std::optional<Choice> review = std::nullopt) {
    constexpr auto jo = "JÔ VIANA   /   PONTO DE SOLDA";
    constexpr auto lia = "LIA   /   BAIXO";
    constexpr auto nina = "NINA   /   BATERIA";
    const auto v = session.visit();
    // A resumed record can contain Sabará too. Don't replay this afternoon
    // then, or mistake help given in the next city for today's decision.
    if (v.date()->receipt())
        return {};

    // The confirmed choice supersedes stale menu focus. Neither outcome
    // implies an invitation from a rematch or a completed festival show.
    if (session.choice() == Choice::HelpJo)
        return {Cut::Helped,
                {jo, "“Desce devagar... aí! Tá pago o favor.", "Agora liga esse ampli, porra!”"},
                "Bancada liberada. Não deu pra ensaiar com Lia.",
                "Ainda dá tempo de passar o som com a banda."};
    if (session.liaEncorePossible())
        return {Cut::Rehearsed,
                {lia, "“Era essa a entrada! Se rolar bis em Sabará,", "deixa que eu puxo no baixo.”"},
                v.owesJo() ? "O favor fica pra Sabará. A bancada segue fechada."
                           : "Sem dívida com Jô. A bancada continua livre.",
                "A passagem da banda vem agora."};

    if (review) {
        if (!session.canChoose(*review))
            return {};
        if (*review == Choice::HelpJo)
            return {Cut::ReviewJo,
                    {nina, "“Vai lá dar uma força pra Jô? Então avisa", "a Lia pra não ficar te esperando.”"},
                    "Montar o palco quita o favor e libera a bancada.",
                    "Você perde a passagem extra. A da banda fica."};
        return {
            Cut::ReviewLia,
            v.hasPedal()
                ? Line{lia, "“Eu puxo no grave. Cê deixa o três vazio.", "No quatro, abre o pedal devagar.”"}
                : Line{lia, "“Eu puxo no grave. Cê deixa o três vazio", "e vem com tudo no quatro. Fechou?”"},
            "Com a passagem extra, Lia pode abrir o bis em Sabará.",
            v.owesJo() ? "Você ainda deve a Jô. Bancada fechada até ajudar."
                       : "Sem dívida com Jô. A bancada continua livre."};
    }

    if (v.owesJo())
        return {Cut::Clash,
                {jo, "“Em Betim cê correu pra rádio. Hoje cê pega",
                 "a outra alça ou vai passar o som com a Lia?”"},
                "A montagem e a passagem extra são na mesma hora.",
                "Só a montagem quita o favor da caixa."};
    if (v.exitChoice() == career::betim::Exit::LoadGear)
        return {Cut::Free,
                {jo, "“Cê já carregou essa caixa comigo em Betim.", "Vai lá que a Lia já afinou o baixo.”"},
                "Favor pago em Betim. Bancada liberada.",
                "Dá tempo de ensaiar com Lia antes da banda."};
    return {Cut::Free,
            v.hasPedal()
                ? Line{lia, "“Pisa no pedal aos pouquinhos. Quero ouvir",
                       "a guitarra crescendo em cima do baixo.”"}
                : Line{lia, "“Lembra do refrão da garagem? Tirei uma", "linha de baixo pra ele. Vem ouvir.”"},
            "O ampli é da banda. Você não deve nada a Jô.", "Dá tempo de ensaiar com Lia antes da banda."};
}
} // namespace riffstorm::stage::betim::festival