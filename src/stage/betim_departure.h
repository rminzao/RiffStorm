#pragma once
#include "betim_contract.h"

// Read only the date already chosen at the pool table. These lines imply
// neither a settlement nor a choice about the next soundcheck or encore.
namespace riffstorm::stage::betim::departure {
using contract::Line;
using contract::Route;
using contract::Visit;
enum class Moment { Pack, Confirm, Arrival, Garage, Gear, Favor, Saturday };

[[nodiscard]] inline Line line(const Visit &v, Moment moment) {
    constexpr auto nina = "NINA   /   BATERIA";
    constexpr auto jo = "JÔ VIANA   /   PONTO DE SOLDA";
    const auto date = v.date();
    if (!date || !date->route() || date->receipt() || v.hasPracticeRecording() || v.invitedByLia())
        return {};
    const auto route = *date->route();
    const bool home = route == Route::Decline;
    const bool festival = route == Route::Divinopolis;
    const bool tickets = route == Route::SeteLagoas;
    switch (moment) {
    case Moment::Pack:
        if (home || date->departed())
            return {};
        if (festival)
            return {nina, "“O ampli vai no fundo da perua. O bumbo",
                    "vai por último, que é o primeiro a descer.”"};
        if (tickets)
            return {nina, "“Sete Lagoas é na porta. Vou levar o caderno,",
                    "o ampli e uma caneta que preste.”"};
        return {"DÁRIO   /   EMPRESÁRIO", "“O carro é por conta da casa. O ampli também.",
                "Duas curtas em BH, lembra?”"};
    case Moment::Confirm:
        if (home || date->departed())
            return {};
        if (festival)
            return {nina, "“A perua é rachada. Nossa parte é ida e volta.",
                    "O cachê fica pra depois do show.”"};
        if (tickets)
            return {nina, "“A perua sai do nosso bolso. Se a porta for",
                    "fraca, a conta cai no nosso colo.”"};
        return {nina, "“Minha via tá no estojo. O Dário só recebe",
                "pela noite de BH, depois que a gente tocar.”"};
    case Moment::Arrival:
        if (!date->departed())
            return {};
        if (festival) {
            if (v.owesJo())
                return {jo, "“Tá vendo aquelas caixas? A montagem é à tarde.",
                        "Não esqueci da outra alça, viu?”"};
            if (v.amp() == career::betim::Amp::Jo && v.exitChoice() == career::betim::Exit::Radio)
                return {jo, "“Palco de pé e favor pago. Agora liga o ampli.",
                        "Quero ouvir o refrão da garagem.”"};
            return {jo, "“Põe teu ampli do lado do bumbo. Quero ouvir",
                    "aquele refrão da garagem abrindo o festival.”"};
        }
        if (tickets)
            return {nina, "“Aqui o solo vai inteiro, porra! Os canhotos", "eu confiro com o porteiro.”"};
        return {"DÁRIO   /   NA COXIA", "“Aquele ampli ali é o de vocês. Duas curtas,",
                "sem o solo comprido. A outra banda já chegou.”"};
    case Moment::Garage:
        if (!home)
            return {};
        return {"NINA   /   GARAGEM EM CONTAGEM", "“Chega o gravador pra cá. Quero a caixa",
                "estourando nessa fita pra seleção de Sabará.”"};
    case Moment::Gear:
        if (v.hasPedal() && v.hasConnector())
            return {nina, "“O cabo da fita vermelha vai no pedal.", "É esse que a gente reformou.”"};
        if (v.hasPedal())
            return {nina, "“Testa o pedal de volume. Entra de mansinho",
                    "e deixa a guitarra crescer por cima do baixo.”"};
        if (v.hasConnector())
            return {nina, "“Pega o cabo da fita vermelha. Foi nesse", "que a gente trocou o conector.”"};
        return {};
    case Moment::Favor:
        if (v.owesJo()) {
            if (festival)
                return {nina, "“A montagem com a Jô e a passagem extra", "com a Lia caem na mesma hora.”"};
            return {nina, "“A rádio ficou com a entrevista. A gente",
                    "ainda deve uma mão pra Jô em Sabará.”"};
        }
        if (v.exitChoice() == career::betim::Exit::LoadGear)
            return {nina, "“Ainda tô com a marca daquela alça na mão.",
                    "Mas com a Jô ficou tudo certo em Betim.”"};
        return {};
    case Moment::Saturday:
        if (v.liaWantsWrittenDeal())
            return {nina, "“Depois daquele sábado, a Lia quer tudo", "por escrito. Não esquece.”"};
        if (v.ninaTrustDelta() > 0)
            return {nina, "“Cê deu tua palavra pra Jô e segurou a onda.",
                    "Naquela esticada da Lia eu arrepiei.”"};
        if (v.answer() == career::betim::Reply::PromiseSaturday)
            return {nina, "“Jô ganhou o sábado no braço. Aquela promessa",
                    "de horário ficou resolvida em Betim.”"};
        return {};
    }
    return {};
}
} // namespace riffstorm::stage::betim::departure
