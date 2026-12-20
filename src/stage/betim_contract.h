#pragma once
#include "../career/betim.h"
#include <string_view>

// Dialogue only. The host provides the current paid Visit. The workshop board
// owns the price, enabled actions and terms. No line commits an action.
namespace riffstorm::stage::betim::contract {
using career::betim::Visit;
using career::booking::Route;

enum class Moment {
    Table,
    Garage,
    Saturday,
    Lia,
    Bench,
    Pedal,
    Connector,
    Carbon,
    Dario,
    Nina,
    DeclineDario,
    DeclinedDario,
    Signed,
    Setup,
    Settled,
    Reunion
};

// Static literals map directly to the three caption rows in betimui::Panel.
struct Line {
    std::string_view role, speech, continuation{};
    explicit operator bool() const { return !speech.empty(); }
    bool operator==(const Line &) const = default;
};

namespace detail {
inline constexpr auto nina = "NINA   /   BATERIA";
inline constexpr auto jo = "JÔ VIANA   /   PONTO DE SOLDA";
inline constexpr auto lia = "LIA   /   BAIXO";
inline constexpr auto dario = "DÁRIO   /   EMPRESÁRIO";
inline constexpr auto player = "VOCÊ   /   GUITARRA";

inline Line saturday(const Visit &v) {
    if (v.liaWantsWrittenDeal())
        return {nina, "“Cê vai assinar por mim também?", "O sábado da Lia cê resolveu sozinho.”"};
    switch (v.referral()) {
    case career::booking::Referral::Jo:
        if (v.answer() == career::betim::Reply::PromiseSaturday)
            return {jo, "“Cê prometeu e cumpriu. Passei teu telefone",
                    "pro pessoal do festival em Divinópolis.”"};
        return {jo, "“Lia já gastou a palheta da estreia.", "Passei teu telefone pra Divinópolis.”"};
    case career::booking::Referral::Beto:
        return {"BETO   /   BILHETE NO ESTOJO", "“Sete Lagoas. Leva gente.", "E alguém bom de conta.”"};
    case career::booking::Referral::None:
        return {jo, "“A Lia tocou. Agora eu quero ouvir vocês", "com esse ampli no talo.”"};
    }
    return {};
}

inline Line bench(const Visit &v, Moment moment) {
    if (moment == Moment::Bench) {
        if (v.owesJo())
            return {jo, "“O sábado a gente já resolveu. E aquelas",
                    "duas alças lá, cê lembra pra que servem?”"};
        if (v.exitChoice() == career::betim::Exit::LoadGear)
            return {jo, "“Valeu pela força com a caixa.", "A chave da bancada tá no meu bolso.”"};
        return {jo, "“Puxa um banco. E não encosta o cotovelo", "na ponta desse ferro, pelo amor de Deus.”"};
    }
    if (moment == Moment::Pedal) {
        if (v.hasPedal())
            return {jo, "“Agora pisa devagar. Ouviu a nota crescer?", "Foi assim que eu entrei no refrão.”"};
        if (!v.hasBlueprint())
            return {jo, "“Quer o desenho do pedal de volume?", "Ganha de mim primeiro.”"};
        if (!v.benchOpen())
            return {jo, "“O desenho é teu. A chave da bancada", "eu entrego quando cê me der aquela mão.”"};
        return {jo, "“Tá aqui o desenho. Com esse pedal dá pra", "fazer a guitarra entrar de fininho.”"};
    }
    if (v.hasConnector())
        return {nina, "“Botei fita vermelha no cabo que cê arrumou.",
                "Se alguém pedir emprestado, eu acho.”"};
    if (!v.benchOpen())
        return {jo, "“O plugue espera. Primeiro a gente acerta", "aquela história da caixa.”"};
    return {nina, "“Dobra o cabo perto do plugue. Ouviu?", "Troca o conector antes que ele morra de vez.”"};
}

// Dates are already confirmed here. A signature gives no evidence of travel
// or of a later show having been played.
inline Line onRoad(const Visit &v, Moment moment, const career::booking::Date &date) {
    const auto route = date.route();
    if (moment == Moment::Signed && !date.departed()) {
        if (route == Route::Decline)
            return {nina, "“Então escreve um refrão, porra.", "O aluguel vence do mesmo jeito.”"};
        if (route == Route::BeloHorizonte)
            return {nina, "“Dário fica com uma via. Eu fico com a outra.",
                    "Tá escrito aqui, ó. Só a noite de BH.”"};
        if (route == Route::Divinopolis)
            return {nina, "“Divinópolis fechou. Separa o ampli da banda.",
                    "Do acerto com o festival cuido eu.”"};
        if (route == Route::SeteLagoas)
            return {nina, "“Sete Lagoas fechou. Vou contar os canhotos", "junto com o porteiro. Um por um.”"};
    }
    if (moment == Moment::Setup && date.departed() && !date.receipt()) {
        if (route == Route::Divinopolis) {
            if (v.owesJo())
                return {jo, "“Me ajuda a montar o palco à tarde?", "É na hora da passagem extra com a Lia.”"};
            if (v.amp() == career::betim::Amp::Jo && v.exitChoice() == career::betim::Exit::Radio)
                return {jo, "“Tá montado. Não me deve mais nada.", "A bancada tá liberada.”"};
            return {lia, "“Tem um tempo antes da passagem da banda.", "Quer tirar a entrada comigo?”"};
        }
        if (route == Route::SeteLagoas)
            return {nina, "“Aqui o solo vai até o fim.", "Eu conto a entrada e depois conto a porta.”"};
        if (route == Route::BeloHorizonte)
            return {dario, "“A casa pôs o ampli no palco. Duas curtas,",
                    "que a banda principal já tá na coxia.”"};
    }
    if (moment == Moment::Settled && date.receipt()) {
        if (route == Route::SeteLagoas) {
            const auto net = date.receipt()->result();
            if (net < 0)
                return {nina, "“Nem a perua a gente pagou com a porta.",
                        "Da próxima vez eu quero garantia.”"};
            if (net == 0)
                return {nina, "“Deu a conta da viagem, cravado.", "Vou colar esses canhotos no bumbo.”"};
            return {nina, "“Pagamos a perua e ainda sobrou.", "Na próxima eu pego a porta de novo.”"};
        }
        if (route == Route::BeloHorizonte)
            return {nina, "“A parte do Dário já saiu. Guarda essa via.",
                    "Quero ver ele cobrar de novo em Sabará.”"};
        if (route == Route::Divinopolis)
            return {nina, "“O festival acertou com a gente.", "E o refrão da garagem voltou da plateia.”"};
    }
    if (moment == Moment::Reunion && (route == Route::Decline || date.receipt())) {
        if (v.owesJo())
            return {jo, "“Sabará, montagem da tarde. Trouxe os braços",
                    "ou vai me deixar com as duas alças de novo?”"};
        if (v.liaWantsWrittenDeal())
            return {lia, "“Se tiver bis, põe minha entrada no papel.", "E deixa a via de cima comigo.”"};
        if (route == Route::Decline)
            return {nina, "“Se a fita passar na seleção de Sabará,", "a gente abre cedo. Sem bis.”"};
        return {lia, "“Chega mais. Quero te mostrar a volta", "que eu tirei no baixo.”"};
    }
    return {};
}
} // namespace detail

// Only call for a route shown by the board. A refused manager can leave
// another proposal on the table, whereas returning the booklet closes it.
[[nodiscard]] inline Line offer(const Visit &v, Route route) {
    using namespace detail;
    if (!v.openingPlayed() || !v.exitChoice() || v.date() || !v.canChoose(route))
        return {};
    switch (route) {
    case Route::Divinopolis:
        return {jo, "“O festival garante o cachê. A perua é rateada.",
                "Leva teu ampli e aquele refrão da garagem.”"};
    case Route::SeteLagoas:
        return {nina, "“Pra encher a casa vale primo.", "Pra pagar a perua, primo com ingresso.”"};
    case Route::BeloHorizonte:
        return {dario, "“Duas curtas em BH. A casa banca a viagem",
                "e o ampli. Minha parte é só dessa noite.”"};
    case Route::Decline:
        return {player, "“A gente fica em Contagem.", "Bora gravar uma fita pra Sabará.”"};
    }
    return {};
}

[[nodiscard]] inline Line line(const Visit &v, Moment moment) {
    using namespace detail;
    if (!v.openingPlayed() || !v.exitChoice())
        return {};
    if (const auto date = v.date())
        return onRoad(v, moment, *date);
    switch (moment) {
    case Moment::Table:
        return {"NINA   /   NA MESA DE SINUCA", "“Tá ouvindo? Até a caixa quer a parte dela.”"};
    case Moment::Garage:
        if (v.journey().chapter().choice == career::Choice::Promote)
            return {nina, "“O moleque do cartaz pediu um autógrafo.",
                    "Escreveu o nome da banda errado de novo.”"};
        return {nina, "“Aquela pausa que a gente tirou na garagem?",
                "O galpão inteiro segurou o três com a gente.”"};
    case Moment::Saturday:
        return saturday(v);
    case Moment::Lia:
        if (v.liaWantsWrittenDeal())
            return {lia, "“Da próxima vez eu quero por escrito.",
                    "Minha entrada, minha letra e a minha via.”"};
        if (v.liaDebuts())
            return {lia, "“Na estreia me deu um branco do caralho.",
                    "Aí a Jô abriu o acorde e minha mão voltou.”"};
        return {lia, "“Guarda a frase que a gente tirou no baixo.", "Domingo eu tava de plantão.”"};
    case Moment::Bench:
    case Moment::Pedal:
    case Moment::Connector:
        return bench(v, moment);
    case Moment::Carbon:
    case Moment::Dario:
    case Moment::Nina:
    case Moment::DeclineDario:
        if (!v.canChoose(Route::BeloHorizonte))
            return {};
        if (moment == Moment::Carbon)
            return {"NINA   /   DE OLHO NO TALÃO", "“Uai. Põe o preço primeiro.",
                    "Tem carbono aí. Quero ler a minha via.”"};
        if (moment == Moment::Dario)
            return {dario, "“Cê é a baterista ou a tesoureira?”"};
        if (moment == Moment::Nina)
            return {nina, "“Vê se eu posso largar um desses dois empregos.”"};
        return {player, "“Valeu, Dário. Essa a gente fecha em casa.”"};
    case Moment::DeclinedDario:
        if (v.canChoose(Route::BeloHorizonte))
            return {};
        if (v.canChoose(Route::Divinopolis))
            return {nina, "“Ele rasgou a via dele. O telefone", "que a Jô passou ainda tá aqui.”"};
        if (v.canChoose(Route::SeteLagoas))
            return {nina, "“Ele rasgou a via dele. O bilhete do Beto", "ainda tá no estojo.”"};
        return {nina, "“Sobrou o talão. Devolve pra outra banda", "pegar a data.”"};
    default:
        return {};
    }
}
} // namespace riffstorm::stage::betim::contract
