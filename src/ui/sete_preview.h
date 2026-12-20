#pragma once
#include "../game/sete_preview.h"
#include "betim_route.h"

// The right card keeps the actual balance. Every other monetary figure comes
// from the open offer's projection, including the comparison after declining BH.
namespace betimui {
namespace sete_ui {
inline std::string signedMoney(career::booking::Cents amount) {
    if (amount < 0)
        return "−" + money(-amount);
    return (amount > 0 ? "+" : "") + money(amount);
}

struct Adjustment {
    Rect area;
    int step;
    const char *label;
};
// Reuse the vacant second row without adding options to directional navigation.
inline constexpr std::array<Adjustment, 4> controls{{{{96, 668, 184, 76}, -2, "MARCO ANTERIOR"},
                                                     {{288, 668, 183, 76}, -1, "−1 PAGANTE"},
                                                     {{479, 668, 183, 76}, 1, "+1 PAGANTE"},
                                                     {{670, 668, 184, 76}, 2, "PRÓXIMO MARCO"}}};
} // namespace sete_ui

[[nodiscard]] inline Panel setePreviewPanel(const tour::sete::Preview &preview) {
    using sete_ui::signedMoney;
    const auto &v = preview.visit();
    const auto q = preview.projection();
    auto p = route::card(v.journey().chapter(), q.before, v.reputation());
    p.title = "SETE LAGOAS";
    p.role = "SIMULAÇÃO   /   " + std::to_string(q.payers) + " de " + std::to_string(q.capacity) +
             " pagantes hipotéticos";
    p.speech = "Parte da banda   " + money(q.payout) + "    /    Viagem   " + signedMoney(-q.travel);
    const auto outcome = q.result < 0 ? "Prejuízo" : q.result > 0 ? "Lucro" : "Equilíbrio";
    p.continuation = std::string(outcome) + "   " + signedMoney(q.result) + "    /    Caixa projetado   " +
                     money(q.balance);
    p.context = std::string(q.bhAvailable ? "Proposta de BH" : "BH só como referência") + "   " +
                money(q.bhResult) + "    /    Diferença   " + signedMoney(q.vsBH);
    p.detail = "Esq./dir.   ±1 pagante    /    Cima/baixo   marcos";
    p.notice = "Sem venda real. A carreira salva não muda.";
    p.amp = money(q.perPayer) + " POR PAGANTE   /   EMPATA COM " + std::to_string(q.breakEven);
    route::choice(p, 0, "VOLTAR À PROPOSTA");
    p.buttons[0].action = Command::Back;
    return p;
}

// Call directly after draw(panel,0,profile). Mouse shortcuts are independent
// of the single return button and footer. Both continue to use Panel::hit.
inline void drawSeteAdjustments() {
    for (const auto &[r, step, label] : sete_ui::controls)
        chip(r.x, r.y, r.w, r.h, label, false, 21);
}

// ±1 means adjust by one, ±2 jumps to the previous/next landmark. Zero
// leaves the click to the existing menu. Preview owns the bounds.
[[nodiscard]] inline int seteAdjustmentAt(int x, int y) {
    for (const auto &control : sete_ui::controls)
        if (control.area.contains(x, y))
            return control.step;
    return 0;
}
} // namespace betimui