#pragma once
#include "../game/sabara_entry.h"
#include "sabara.h"

namespace betimui {
namespace sabara_ui {
using Entry = tour::sabara::entry::View;

inline bool hasReprise(const Entry &entry) {
    return entry.backstage && !entry.rejectedMemory && entry.afternoon == Afternoon::ExtraLia &&
           entry.rehearsal && !entry.countIn.empty() && entry.missing.empty();
}
} // namespace sabara_ui

// Both views come from the same visit and festival record. Add the optional
// row after the host sets row zero (leave, talk to Jo or inspect the cable).
// The host handles this row without advancing or skipping the review.
inline bool offerSabaraReprise(Panel &summary, const SabaraReview &review, const sabara_ui::Entry &entry,
                               bool audioReady) {
    if (!audioReady || !review.atSummary() || !sabara_ui::hasReprise(entry) || summary.count() != 1)
        return false;
    route::choice(summary, 1, "OUVIR A PASSAGEM COM LIA    /    6 S");
    return true;
}

// Clip-local audio time, with no gameplay offset or independent UI timer.
// An empty panel hands control back to the same summary, without a choice.
[[nodiscard]] inline Panel sabaraReprisePanel(const SabaraReview &review, const sabara_ui::Entry &entry,
                                              int audioMs, bool playing) {
    if (!playing || audioMs < 0 || audioMs >= 6000 || !review.atSummary() || !sabara_ui::hasReprise(entry))
        return {};

    auto p = review.panel();
    // Only the large heading changes on the beat. The count-in stays in
    // place so the short rest and the 380 ms band entry need no speed-reading.
    p.title = audioMs < 3000   ? "SÓ O BAIXO"
              : audioMs < 3500 ? "TRÊS VAZIO"
              : audioMs < 3880 ? "ENTRA A BANDA"
                               : "FIM DA FRASE";
    p.role = entry.rehearsal.role;
    p.speech = "“Lembra da passagem em Divinópolis?";
    p.continuation = "Escuta o espaço que eu deixei pra guitarra.”";
    p.context = entry.countIn;
    p.detail = "Passagem de som    /    6 segundos";
    route::choice(p, 0, "PARAR E VOLTAR");
    p.buttons[0].action = Command::Back;
    return p;
}
} // namespace betimui
