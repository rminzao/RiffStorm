# Direção de arte e palco

[[Equipe/Contratos]] · [[Tecnica/Integracao]] · [[Design/Garagem]]

## Intenção

A câmera acompanha uma banda no espaço apertado de uma oficina brasileira. O foco é a mão do guitarrista. A bateria explica o pulso e o baixista ajuda a medir o espaço. Na pista, cada cor precisa ser legível contra uma cena movimentada.

## Ficha da tomada GAR-01

| Parâmetro | Valor para revisão |
| --- | --- |
| Fonte | Asfalto, 144 BPM, mapa Difícil, início da faixa como origem |
| Cliente | Unity, Windows x64, D3D11, URP, modo demo |
| Referência | 6200 ms, 1280 × 720, câmera definida em StageCamera |
| Continuidade | Posição das caixas, lado do instrumento, entrada de luz e paleta do quadro anterior |
| Controle de qualidade | Profundidade, contato dos pés, mão no braço, recorte de cabeça, oclusão de pista e contraste de notas |
| Rejeição | Frame preto, textura de erro, instrumento flutuando, placa sobre o ponto de acerto ou mudança de roupa sem corte |

Uma imagem nova ou vídeo só se justifica quando a cena exige material que ainda não existe. Registrar composição, referência de figurino, duração e plano de uso antes de gerar. Revisar uma pose e um quadro em baixa resolução antes de investir na sequência. Reutilizar malhas e configurações aprovadas. Modelos externos não recebem os arquivos pessoais do jogador.

## P03 · Betim, o três vazio

[[Design/Duelo]] · [[Equipe/Roteiro]] · [[Equipe/Vistoria]] · [[Roadmap]]

**Plano de direção.** O cliente SDL apresenta as falas, os painéis de decisão e as marcações de Nina e Lia. As tomadas com atuação em 3D abaixo continuam em planejamento. O ensaio jogável com Jô em C++ e a garagem 3D com Asfalto no Unity são apresentações separadas. A primeira montagem proposta usa os 80 s das duas rodadas de Betim. A versão longa da campanha exigirá outra marcação.

### Eixo da garagem

Em `clients/unity/Assets/RiffStorm/Stage`, `StageCamera.Pose` oferece estes pontos de partida. Coordenadas locais em metros, no formato `(x, y, z)`, com a plateia em z negativo. Os ângulos são verticais a 16∶9. Usar as posições como referências de enquadramento. Hoje o código troca os planos sem pista a cada 16 batidas e ainda não aceita uma lista de cortes.

| Plano | Câmera → ponto de interesse | Recorte |
| --- | --- | --- |
| Geral | `(0, 1.88, -8.36) → (0, 1.69, 1.85)`, 28,5° | Banda de corpo inteiro, torres de amplificadores nas laterais, bateria ao fundo |
| Guitarra | `(-0.53, 1.07, -3.04) → (-2.14, 1.37, 0)`, 26° | Da cintura à cabeça, mão direita sobre a ponte, braço da guitarra entrando no quadro |
| Direita | `(0.53, 1.07, -3.04) → (2.14, 1.37, 0)`, 26° | Mesmo recorte do outro lado. Hoje há um baixista nessa marca |
| Bateria | `(-0.50, 2.57, -2.42) → (0, 1.62, 2)`, 28,5° | Três quartos de cima, com os pulsos acima dos tons e o rosto entre os pratos |
| Jogo | Geral com foco inicial em `(0, 1.47, 1.85)` | Movimento leve de `Pose` com `playing` ativo. Manter os músicos fora do centro da pista |

### Ordem das tomadas

Os tempos de cena são estimativas de atuação, fora do relógio da partida. Segurar a ação durante uma decisão. A música só começa depois que o jogador confirmar a entrada.

| Tomada | Duração e quadro | Ação e continuidade |
| --- | --- | --- |
| BET-01 · Passagem de som | 3 s, Geral → 3 s, Guitarra | O jogador testa um acorde e deixa a nota morrer. Pela rota da perua, Nina arma o kit, a banda passa o som primeiro e Jô fica fora de quadro. Pela rota de Beto, mostrar o gabinete escolhido após o encontro na oficina. |
| BET-02 · Camarim | 4 s, Direita → 3 s, Bateria | Em um cenário próprio, repetir o eixo lateral para o plano médio de Jô marcando o plugue com esmalte vermelho. Cortar para Nina no eixo central da bateria. Ela repete a contagem se a banda ensaiou ou aponta o cartaz se divulgou. É o primeiro encontro com Jô só na rota da perua. |
| BET-03 · Última passagem | 4 s, Direita → 2 s, Guitarra | Se o jogador pediu para ouvir Lia, ela ocupa a direita com o baixo. O jogador responde com a guitarra que trouxe de Contagem. Se houve promessa de sábado, omitir essa passagem e mostrar Nina ouvindo a promessa antes do corte. |
| BET-04 · Chamada | 3 s, Direita → 2 s, Bateria → 2 s, Geral | Jô abafa a Boca de Lata com a palma e chama Betim. Nina responde da bateria. Jô dá a deixa para o jogador. Encerrar as falas antes do primeiro toque de baqueta. |
| BET-05 · Entrada | 0–2 s do áudio, Jogo | Nina bate em 0, 500 e 1.500 ms. Em 1.000 ms, suspende a mão. A primeira nota de 2.000 ms já entra no horizonte aos 220 ms com a antecedência atual do Unity. A câmera de jogo precisa estar pronta desde o início. |
| BET-06 · Duas rodadas | 2–80 s do áudio, Jogo | Preservar a passagem até 16 s. Jô conduz a primeira rodada e o jogador a segunda. Durante a defesa, a prévia e o efeito, de 26 a 38 s e de 58 a 70 s, evitar cortes e luz branca sobre as notas. O foco da atuação acompanha o alvo real em caso de devolução. |
| BET-07 · Respiro | 2 s após o resultado de carreira, Direita | A última cauda do mapa chega a 79.880 ms. Só depois do fechamento em 80.000 ms Lia reage ao último acorde. Se houve eliminação antecipada, cortar direto ao resultado. Na partida completa do ensaio, os comandos encerram aos 80 s e a gravação segue até os 82 s. |
| BET-08 · Pós-show de carreira | 4–6 s por resposta, Guitarra → Direita ou Bateria | Voltar ao jogador antes da escolha. Se a banda ceder o sábado a Jô, cortar dela para Lia. Se ficar com sábado sem promessa, Beto confirma a hora. Nina interrompe se quebraram a promessa. Na derrota, Jô escolhe primeiro. Em empate ou ensaio livre, manter a tela de resultado sem atribuir horário, cachê ou dívida. |

### Instrumento e objetos por rota

- **Guitarra 01** conserva as seis cordas usadas e o captador de origem. A **02** mantém o mesmo corpo vermelho e ganha o captador duplo comprado antes do bar. Dar ao acorde de prova a distorção mais cheia apenas na 02. A caixa escolhida não altera a compra. A malha atual de `Guitar.Build` tem três linhas de corda estilizadas e peças fixas. Adiar o detalhe da ponte até distinguir seis cordas e as duas versões do captador.
- A banda usa o **próprio amplificador** se pagar a perua ou recuperar a caixa com Beto e recusar o empréstimo. Se aceitar o **empréstimo**, entra a caixa de Jô na passagem, com a marca do bar que Nina reconhece. Na saída, enquadrar a alça se a banda ficar para carregar ou o equipamento ainda no chão se correr para a entrevista. O plugue com esmalte e a fita vermelha do futuro reparo são objetos diferentes.
- **Jô** conserva a Boca de Lata azul de portão, captador na ponte, escudo de alumínio fosco e dois furos no lugar do segundo potenciômetro. **Lia** toca baixo. Na troca de plano, manter os instrumentos com as donas. O baixo azul da garagem só serve para ensaiar o recorte da direita. Não substituir Jô por uma recoloração do baixista.

### Viabilidade e aceites

1. **Primeiro ensaio visual.** Partir de GAR-01 em 1280 × 720. Reaproveitar o tablado, o bumbo vermelho com raio, os amplificadores, os pedestais e a luz âmbar à esquerda e azul à direita de `Backline`. Conservar a guitarra em x = −2,36, o baixo em x = 2,36 e a cabeça da bateria em `(0, 2.12, 2.375)`. Conferir a mão sobre a guitarra e os dois rostos sem microfone à frente. O galpão do motoclube precisa de sinalização e fundo próprios para se distinguir da garagem.
2. **Atuação e objetos pendentes.** `GarageBand.Pose` já move tronco, cabeça, palhetada e baquetas. As pernas estão fixas e não há dedos independentes nem fala animada. Preparar Nina, Jô, Lia e Beto, uma posição de palco para a segunda guitarra, variantes do captador, gabinete marcado, plugue, retrovisor do camarim e gestos de abafar, girar o volume e esperar no três. Evitar mostrar caminhada ou troca de músico com o corpo ainda preso às pernas da garagem.
3. **Leitura e tempo.** `Bridge/Highway.cs` usa uma pista em 1600 × 900, horizonte y = 386, alvo y = 792 e rótulos y = 853. Manter essa malha fixa e as legendas fora do corredor das notas. A segunda pista e os avisos do duelo ainda precisam de integração no Unity. Para Betim, derivar `StageFrame.Beat` do mesmo áudio calibrado a 120 BPM e substituir a grade fixa de 144 BPM do ensaio Asfalto. Ao pausar, congelar pose, luz e contagem.
4. **Continuidade antes da aprovação.** Rever as combinações de guitarra 01 e 02 com caixa própria e emprestada. Conferir fala de Nina com a decisão da garagem, primeiro encontro com Jô conforme o transporte, entrada de Lia com o convite e pós-show com a promessa. A revanche de carreira preserva o horário original. A revanche livre reinicia o ensaio sem reescrever a história.

### Revisão de continuidade na planta

- **Saída do bar → passagem.** O transporte acontece às 00h40 após o bar. Cortar para Betim duas semanas depois. O empréstimo só muda a caixa na passagem. Nina reconhece a marca se a caixa foi aceita. Conferir a guitarra do jogador pelo nível salvo antes de entrar na oficina, no palco e ao sair.
- **Contagem → disputa.** Na projeção de referência a 1280 × 720, o horizonte da pista Unity cai em y ≈ 309. A cabeça do baterista em pose neutra chega a y ≈ 298 na varredura da câmera de jogo. Restam cerca de 11 px para movimento. Conferir o queixo de Nina ao baixar a cabeça e os pratos laterais nas duas batidas fortes.
- **Cortes laterais.** A projeção aproximada dos volumes da face e do microfone indica risco de oclusão na direita quando o músico inclina o tronco. Na maquete de Betim, testar a cápsula em x = ±2,00 em vez de ±2,11, mantendo y = 1,625 e z = −0,24. Comparar com GAR-01 antes de decidir. O gesto de cantar precisa aproximar a boca sem atravessar o equipamento.

Essas verificações são de roteiro, coordenadas e projeção. A aprovação visual exige a atuação e o figurino de cada personagem no enquadramento final.
