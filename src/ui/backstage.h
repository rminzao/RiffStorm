#pragma once
namespace tour {
void draw() {
    if (preview::run)
        return preview::drawPanel();
    const bool decision = band.stage == Stage::Decision;
    const bool garage = band.stage == Stage::Garage;
    const bool done = band.stage == Stage::Complete;
    const bool rehearsed = band.choice == Choice::Rehearse;
    blit(menuArt);
    box(0, 0, 1600, 900, alpha(black, 69));
    box(50, 46, 864, 808, alpha(black, 235));
    tape(88, 71, 480, 57);
    txt("CARREIRA   /   CAPÍTULO 01", 111, 100, 33, black);
    small("CONTAGEM, MG     •     2006", 604, 99, 18, cyan, false, 265);
    txt(!issue.empty() ? "ARQUIVO INDISPONÍVEL"
        : recovery     ? "DE VOLTA À ESTRADA"
        : done         ? "A PORTA ABRIU"
        : decision     ? "ANTES DO BARULHO"
        : garage       ? "GARAGEM DA NINA"
                       : "BAR DO VIADUTO",
        93, 196, 76, white, false, 760);
    auto line = [](string text, int y, C c = white) { small(text, 99, y, 24, c, false, 754); };
    auto choice = [](int index, string label) {
        chip(96, 577 + 91 * index, 758, 76, label, row == index, 31);
    };
    box(1082, 62, 468, 278, alpha(black, 235));
    tape(1105, 83, 351, 54);
    txt("FITA ISOLANTE", 1126, 110, 37, black);
    txt("0" + to_string(profile + 1), 1499, 111, 37, cyan, true);
    chip(1082, 350, 468, 64, pad ? "TRIÂNGULO    TROCAR CARREIRA" : "P    TROCAR CARREIRA", false, 26);
    if (!issue.empty()) {
        small("Dados indisponíveis", 1119, 225, 26, yellow);
    } else {
        txt("R$ " + to_string(band.cash), 1117, 184, 67, white);
        small("Reputação   " + to_string(band.reputation) + "     /     Entrosamento   " +
                  to_string(band.chemistry),
              1119, 247, 20, cyan, false, 406);
        small(band.guitar == 1 ? "Guitarra 01    •    Seis cordas usadas"
                               : "Guitarra 02    •    Captador duplo",
              1119, 298, 19, white, false, 405);
    }
    if (!issue.empty()) {
        line("Não foi possível abrir esta carreira.", 294, yellow);
        line(issue, 358);
        line("Seu arquivo foi preservado. Você pode usar outra carreira.", 434);
        choice(0, "TROCAR CARREIRA");
    } else if (recovery) {
        line("O arquivo principal está ausente.", 294, cyan);
        line("Encontramos uma cópia de segurança válida desta banda.", 358);
        line("A restauração recupera o último marco disponível.", 434);
        choice(0, "RESTAURAR CARREIRA");
    } else if (decision) {
        line("NINA   /   BATERIA", 285, cyan);
        line("“A gente tem meia hora antes do meu pai chegar.", 336);
        line("Passa o refrão ou sai colando cartaz nessa porra?”", 375);
        line("Ensaiar dá 15 de entrosamento. Divulgar dá 12 de reputação", 456);
        line("e R$ 25 no primeiro show, mas custa 5 de entrosamento.", 494);
        line("A escolha fica gravada.", 538, yellow);
        choice(0, "ENSAIAR MAIS UMA VEZ");
        choice(1, "CHAMAR O BAIRRO INTEIRO");
    } else if (done) {
        line("NINA   /   DEPOIS DO BIS", 285, cyan);
        line(rehearsed ? "“Ouviu a galera cantando o refrão? Valeu o ensaio.”"
                       : "“O cara do som ainda tá tirando cartaz do banheiro.”",
             340);
        line(band.guitar == 2 ? "“E o captador novo fez o teto tremer, porra!”"
                              : "“Essa guitarra velha ainda vai pegar estrada.”",
             383);
        line("Cap. 1 salvo     /     Último cachê   R$ " + to_string(band.lastPay) + "     /     Acertos   " +
                 to_string(band.lastAccuracy) + "%",
             461, yellow);
        if (preview::available()) {
            chip(96, 500, 758, 57,
                 string(pad ? "L1      " : "<      ") + diffName[diff] + (pad ? "      R1" : "      >"),
                 false, 29);
            choice(0, "ENSAIAR BETIM    /    CAPÍTULO 02 SEM SALVAR");
            choice(1, "VOLTAR AO MENU");
        } else {
            line("Fim do primeiro capítulo. O progresso está salvo.", 516);
            choice(0, "VOLTAR AO MENU");
        }
    } else {
        line(garage ? "NINA   /   O PORTÃO VAI ABRIR" : "BETO   /   DONO DO BAR", 272, cyan);
        line(garage ? (rehearsed ? "“Conta até quatro e entra comigo. Igual no ensaio.”"
                                 : "“Tem gente até na calçada. E agora, rockstar?”")
                    : (band.chemistry >= 60 ? "“A banda tá redonda. Pago mais oitenta pelo bis.”"
                                            : "“Casa cheia. Agora segura essa turma até o fim.”"),
             319);
        const int index = track();
        line(index < 0 ? "Faixa Asfalto ausente" : songs[index].artist + "    /    " + songs[index].title,
             385, yellow);
        line("Cachê com 80% de acertos     R$ " + to_string(payout(band, 80)), 429);
        if (!garage)
            line(band.guitar == 2   ? "Captador instalado. Bônus de R$ 100 e 5 de reputação."
                 : canUpgrade(band) ? "O captador rende R$ 100 e 5 de reputação no bar."
                                    : "O captador de R$ 150 ficou fora do orçamento.",
                 469, dim);
        chip(96, 500, 758, 57,
             string(pad ? "L1      " : "<      ") + diffName[diff] + (pad ? "      R1" : "      >"), false,
             29);
        choice(0, "SUBIR NO PALCO");
        if (canUpgrade(band))
            choice(1, "INSTALAR CAPTADOR DUPLO    /    R$ 150");
    }
    txt(pad ? "CÍRCULO   VOLTAR" : "ESC   VOLTAR", 99, 805, 27, dim);
    small(pad ? "Direcional   /   X para confirmar" : "Setas   /   Enter para confirmar", 646, 805, 19, white,
          true, 395);
}
} // namespace tour
