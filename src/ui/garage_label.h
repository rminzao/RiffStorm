#pragma once
#include "../game/garage_label.h"
#include "betim_route.h"

namespace betimui {
// The result screen owns retry, change cut and exit. Both overlay pages
// return to that same result with row zero or the ordinary Back command.
[[nodiscard]] inline Panel garageLabelPanel(const tour::garage::label::Menu &menu) {
    using tour::garage::Cut;
    using tour::garage::label::Page;
    const bool review = menu.page() == Page::Review;
    if (!review && menu.page() != Page::Separated)
        return {};

    const auto cut = review ? menu.candidate() : menu.separated();
    if (!cut || (*cut != Cut::ShortNoLongSolo && *cut != Cut::LongFullSolo))
        return {};
    const bool full = *cut == Cut::LongFullSolo;
    const auto band = menu.history().visit().value();
    auto p = route::card(band.journey().chapter(), menu.history().balance(), band.reputation());
    p.place = "CONTAGEM, MG   •   2006";
    p.role = "NINA   /   BATERIA";
    p.amp = full ? "ASFALTO   /   INTEGRAL COM SOLO" : "ASFALTO   /   CURTA SEM SOLO";
    route::choice(p, 0, "VOLTAR AO RESULTADO");
    p.buttons[0].action = Command::Back;
    if (review) {
        const auto previous = menu.separated();
        p.title = "ETIQUETAR A FITA?";
        if (full) {
            p.speech = "“Quer a integral? O solo é comprido,";
            p.continuation = "mas o nome cabe na etiqueta.”";
        } else {
            p.speech = "“Anoto ‘curta’ bem grande? É pra ninguém";
            p.continuation = "rebobinar a fita caçando o solo.”";
        }
        if (!previous)
            p.context = "A tomada fica separada só durante este ensaio.";
        else if (*previous == *cut)
            p.context = "Esta tomada substitui a anterior da mesma versão.";
        else
            p.context = full ? "Esta tomada substitui a curta sem solo."
                             : "Esta tomada substitui a integral com solo.";
        p.detail = previous ? "Voltar cancela a troca. Sem envio nem avaliação."
                            : "Voltar cancela a etiqueta. Sem envio nem avaliação.";
        route::choice(p, 1, previous ? "SUBSTITUIR A TOMADA SEPARADA" : "SEPARAR ESTA TOMADA");
    } else {
        p.title = "FITA SEPARADA";
        if (full) {
            p.speech = "“Asfalto com o solo inteiro. Até risquei";
            p.continuation = "um raio no fim, igual ao do meu bumbo.”";
        } else {
            p.speech = "“Curta sem solo. Ó o tamanho da letra!";
            p.continuation = "Dá pra ler lá do portão da garagem.”";
        }
        p.context = "A etiqueta só vale até sair deste ensaio.";
        p.detail = "A fita fica em Contagem, sem envio nem avaliação.";
    }
    return p;
}
} // namespace betimui
