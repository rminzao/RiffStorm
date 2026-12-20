# Vistoria independente

[[Equipe/Contratos]] · [[Qualidade/Evidencias]] · [[Tecnica/Integracao]]

Priorize perda de progresso, falha de áudio e julgamento incorreto. Considere um teste aprovado somente pelo resultado observado. Um retorno zero do processo não comprova que uma cena existe nem que há som nos alto-falantes.

| Código | Ação | Critério |
| --- | --- | --- |
| V01 | Reproduzir um toque de 2 ms entre quadros | Um acerto, sem repetição após soltar |
| V02 | Acertar duas de três cores e deixar a terceira passar | Duas notas pontuadas e uma penalidade |
| V03 | Soltar uma sustentação e retomar no ataque seguinte | Sem atraso de 400 ms para voltar a ouvir a guitarra |
| V04 | Ensaiar, tocar com 80%, comprar o captador, tocar com 90% e reiniciar | Caixa de R$ 629, reputação 32, entrosamento 75, guitarra 2 |
| V05 | Tentar repetir a confirmação do bar por outra conexão | Nenhuma recompensa extra |
| V06 | Renderizar a referência GAR-01 e inspecionar pixels e composição | Cena visível e 212 notas lidas pela DLL |
| V07 | Rodar o catálogo pessoal com leitura de stems e ataques simulados | Nenhuma colisão, nenhuma nota após o fim e 45 mapas concluídos |

Registrar reprovação com commit, dados usados, instante do erro, observado, esperado, possível causa e teste de regressão. Só refazer a parte afetada durante a investigação. Na integração, testar ambos os consumidores de uma alteração compartilhada. Nunca usar o save pessoal como banco de teste.

## B01 · Betim no DualSense

**Roteiro manual pendente.** Repetir em USB de dados e Bluetooth, uma conexão por vez, com a faixa opcional instalada e um perfil de teste. Registrar versão, transporte, saída de áudio, calibração, nível, ajuda e resultado por tentativa. O controle virtual e o áudio silencioso do teste automático não comprovam tato, som ou latência física.

| Etapa | Procedimento e aceite |
| --- | --- |
| Entrada | Em Configurações, conferir um alvo por botão. Em Jogar, selecionar **Deixa o três vazio**, Difícil e Options. X abre a partida comum. Ouvir as baquetas no um, dois e quatro, com silêncio no três. A dica muda de escudo para poderes aos 7 s. Até 16 s o aquecimento preserva o desempenho. |
| Precisão | Repetir a mesma frase com e sem Ajuda de ritmo. No Difícil conferir ±105 ms sem ajuda e ±150 ms com ajuda. O trecho adicional deve render QUASE. Em acorde, ouvir um ataque, conferir todas as cores e só uma penalidade se faltar um dedo. Só atribuir valores em ms quando houver registro de entrada sincronizado ao áudio. |
| Improviso | De Tremor, quatro toques à direita e Triângulo aos 56 s. Com Jô à frente por mais de 10, confirmar uma carga a menos e ausência de escudo. Comparar três e quatro acertos encerrando aos 74 s. Com desempenho empatado e carga, verificar a interrupção de Jô e a falta de bônus. |
| Bancada | Conferir a peça, voltar, comparar saldo e confirmar. Na nova revisão descontar a primeira peça uma vez. Nunca somar o resultado da bilheteria ao dinheiro disponível na saída. |
| Curto-circuito | No Insano com ajuda e duas cargas, reservar por Triângulo aos 25 s. Acertar L2 aos 26 e L1 aos 26,5. O escudo desaparece e restam duas cargas. Repetir sem L1 e conferir uma carga e o bloqueio sem devolução. Pausar entre reserva e nota e voltar sem soltar L2 não deve render acerto automático. |
| Defesa | Fazer quatro ataques completos em sequência entre 16 e 24 s. Com Jô atacando, testar 2 de 3 acertos em 28, 28,5 e 29,5 s para bloquear. Com uma carga e devolução ativa, acertar os três e fechar em PERFEITO. Aos 30 s o alvo passa a Jô uma única vez. Em Só bloqueio, repetir e conferir a carga intacta. |
| Inversão | Em outra partida, deixar passar a defesa. Conferir o aviso de 30 a 34 s. No Difícil, vermelho pede R2 já na entrada antecipada de 33,970 s e volta a L1 na de 37,970 s. Nota e alvo devem concordar. Na primeira nota errada da inversão, perder 3 de desempenho em vez de 5. |
| Comandos | Ganhar carga de 48 a 56 s. Escolher com esquerda ou direita. De 56 s até antes de 58 s, confirmar com Triângulo e logo pausar com Options. Ao retomar, o ataque continua armado com uma só carga gasta. Quadrado conserva o poder da guitarra. Conferir o alvo após a defesa de Jô aos 62 s. |
| Pausa | Ajustar Tremor a 0%, 50% e 100%. Quando o jogador for alvo, só as bordas se movem. Em zero, ficam hachuradas e fixas. Triângulo alterna devolução na pausa. Os ajustes sobrevivem à revanche e voltam ao padrão ao fechar e reabrir o jogo. |
| Interrupção | Tirar o foco e, em nova tentativa, desconectar o controle ativo com outro já disponível. Áudio e duelo devem parar juntos. Tentar X, L1, Enter, F11 e clique enquanto a janela está inativa. Reativar pelo mouse sobre Continuar. Reprovar comando residual, retomada sem confirmação nova, troca de tela ou nota fantasma. Reconectar, confirmar e conferir áudio sem salto, duplicação ou atraso crescente. |
| Saída | Sem eliminação, a contagem fecha aos 80 s e a cauda deve soar até o fim da faixa. Conferir desempenho, ataques completos e perfeitos, nessa ordem. X dá revanche e Círculo volta à lista. Repetir abandonando pela pausa. Comparar os recordes com e sem ajuda e o saldo da carreira antes e depois. Todos devem permanecer iguais. |

Anotar a primeira divergência com tempo, tecla, lado afetado e saída de som. Caso o transporte não tenha sido testado ou o efeito não tenha atingido o jogador, manter o respectivo item pendente.

## Passagem de carreira em Betim

1. Com uma banda que já tocou no bar, conferir a dificuldade e selecionar **Ensaiar Betim**. Trocar de perfil permanece disponível no capítulo 1.
2. No caminho de Beto, conferir o empréstimo, a promessa no camarim e o preço informado antes de decidir o horário. Verificar se duas confirmações simultâneas deixam a pergunta aberta.
3. Em Deixa o três vazio, ouvir a pausa do terceiro tempo enquanto Nina conta. Conferir o texto de Lia ao término normal, sem esconder notas ou prolongar uma eliminação. Comparar a nitidez com F8 ligado e desligado.
4. Em Asfalto, tocar uma nota e pausar imediatamente. Conferir que o acerto anterior à pausa permanece. Perder, tentar de novo e verificar um único cachê. A saída pela pausa deve encerrar a prévia sem gravar um resultado de carreira ou da lista de músicas.
5. Voltar ao capítulo 1 e comparar a banda, o saldo e a guitarra. Registrar separadamente as verificações de USB e Bluetooth.

## Sabará e o fim do duelo

1. Em Betim, compare o fim de uma vitória com F8 ligado e desligado aos 80.500 ms. Mantenha as mãos da guitarrista, o aviso de Lia e os botões visíveis. O último acorde termina antes do placar.
2. Com pedal e conector comprados, siga para Divinópolis, ensaie com Lia e termine o show. No resumo, confira a escuta de seis segundos. Verifique o baixo, o espaço no três e a entrada da guitarra no quatro. Repita, pare, troque de janela e desconecte o controle em execuções separadas.
3. Volte para a primeira linha e fale com a outra banda. Confira a opção de guardar, cancele e empreste. Não aceite a devolução até usar a ação de conferir a marca. Sair durante o empréstimo mantém a devolução sem confirmação.
4. Faça outra visita com ajuda devida a Jô e passagem extra com Lia. Verifique que a conversa com Jô continua disponível. Se faltar o áudio, mantenha visível que houve ensaio.
