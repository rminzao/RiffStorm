# Evidências da prévia de 20/12/2026

[[Projeto]] · [[Equipe/Vistoria]] · [[Equipe/Arte]] · [[Tecnica/Integracao]]

## Windows x64, configuração Release

Os 234 testes do CTest passaram em Release, incluindo a síntese de áudio com o ambiente científico local. O jogo e o editor passaram pelo teste de abertura e interação com áudio simulado. O teste de controle usou um dispositivo SDL virtual. O teste de entrada preservou um toque de 2 ms entre dois quadros. A simulação de eventos devolveu o mesmo resultado de 24 a 240 FPS. O teste de áudio em memória usou sinais sintéticos, publicou ganhos graduais, distinguiu os erros e verificou recuperação. O importador do editor carregou o modelo de separação já em cache e reconheceu CUDA.

O teste de carreira cobriu as duas escolhas e o banco reaberto, repetição de pagamento entre conexões, rollback, versão futura e arquivo inválido. O teste da interface percorreu derrota, nova tentativa, compra, retorno ao menu e os dois resultados, injetando 100% em cada vitória. A conta terminou em R$ 675 nesse cenário.

## Biblioteca local

Os 50 mapas completaram a simulação com a faixa correspondente, cinco dificuldades por música. As gravações pessoais ficam fora do repositório.

| Música | Fácil | Normal | Difícil | Expert | Insano |
| --- | ---: | ---: | ---: | ---: | ---: |
| Asfalto | 85 | 153 | 212 | 279 | 353 |
| Deixa o três vazio | 102 | 123 | 144 | 165 | 228 |
| Hit Me With Your Best Shot | 183 | 249 | 561 | 777 | 974 |
| Like a Stone | 151 | 217 | 304 | 416 | 427 |
| Na Sua Estante | 208 | 295 | 823 | 1008 | 1227 |
| November Rain | 269 | 401 | 554 | 849 | 1246 |
| School's Out | 173 | 282 | 516 | 788 | 1030 |
| Slow Ride | 290 | 543 | 1241 | 1823 | 2329 |
| Sunshine of Your Love | 229 | 394 | 600 | 665 | 762 |
| Thunderstruck | 301 | 475 | 991 | 1326 | 1849 |

Em Sunshine, o riff de dez ataques mantém a sequência em 31 voltas. No Insano, a quantidade de saltos rápidos de mais de dois botões caiu de 105 a zero. A primeira guitarra de November Rain entra em 48465 ms. Na dificuldade Insano o atalho de introdução salta para 46465 ms. Nas duas músicas o teste de sinal encontrou energia em cada ataque no stem. Isso não prova que toda nota tenha sido identificada corretamente.

Em Like a Stone, os tempos e as durações ficaram intactos. A subida de 183693 ms a 184904 ms termina em um som sustentado de 2570 ms. Os nove saltos rápidos de mais de duas posições foram eliminados. Onze voltas do riff mantêm a sequência em cada nível.

Em Thunderstruck, Na Sua Estante, Slow Ride, School’s Out e Hit Me With Your Best Shot, os 25 mapas mantiveram os inícios e a maior duração de cada grupo. Os saltos de mais de duas posições em intervalos menores que 310 ms caíram de 1111 para zero. Em Asfalto, os dois níveis avançados agora têm 225 ataques de guitarra cada. O total de cores é maior porque há acordes.

A abertura de Thunderstruck no Insano contém 120 gestos marcados nos 256 ataques avaliados. O teste comparou ligados e toques convencionais. A captura abaixo usa uma frase curta do editor para conferir as setas.

![[Qualidade/Quadros/Ligados.png]]

## Ensaio de Betim

Deixa o três vazio passou pelo leitor do jogo e pelo teste de partida nas cinco dificuldades. A faixa tem 82 segundos, com 3616200 amostras por canal a 44100 Hz em FLAC estéreo de 24 bits. A soma inteira das três pistas reproduziu a mixagem. O pico do conjunto chegou a 0,91. A menor amplitude RMS de guitarra nas janelas de 95 ms dos 172 ataques foi de 0,088985. Conferimos o silêncio no terceiro tempo e a mudança de lado das chamadas. A avaliação musical por escuta ainda está pendente.

Na setlist, o botão amarelo abre o ensaio contra Jô. O teste de interface usa uma biblioteca descartável só com Betim. Na prévia do jogador existem outras nove músicas. A primeira imagem mostra a troca das teclas no instante em que a nota já pode ser tocada. A segunda mostra o desempate de uma partida simulada.

![[Qualidade/Quadros/Inversao.png]]

![[Qualidade/Quadros/Duelo.png]]

Foram exercitados 50 cenários de partida nos cinco níveis, incluindo pausa, retomada, dupla confirmação de poder, falha por desempenho, empate e revanche. Uma segunda bateria removeu, um a um, os 286 ataques obrigatórios somados entre as cinco grades para confirmar a recusa do ensaio incompleto. O replay independente de Jô com a semente 2006 foi comparado em intervalos de 5 e 311 ms. A semente usada ao entrar pelo menu é 2019. A partida curta usa o mesmo julgamento para os dois lados. A assistência configurada se aplica ao jogador.

O teste de interface chamou o executável com controle virtual e áudio simulado. A captura com o FLAC original em uma cópia isolada validou a tela antes, durante e depois da inversão. O registro do resultado não atualizou o saldo ou os recordes da setlist. Conferir o roteiro em [[Equipe/Vistoria]] para os testes físicos ainda pendentes.

## Persistência e contratos em ensaio

O teste de migração reabriu os bancos descartáveis em processos independentes antes e depois do COMMIT. Comparou os arquivos e verificou que vagas de histórias idênticas conservam identidades diferentes. Os testes de economia cobriram a recusa e as 201 lotações de Sete Lagoas, de 0 a 200 pagantes. São simulações isoladas do segundo capítulo. As ofertas e as consequências de roteiro estão em [[Design/PrimeiroContrato]].

## Visita jogável ao segundo capítulo

O teste career.visit_smoke abriu o executável com SDL oculto, áudio simulado e controle virtual. Outra execução usou uma cópia do FLAC local. Com R$ 629 na saída do bar, a banda deixou o equipamento com Beto, aceitou a caixa de Jô, prometeu o sábado e venceu a disputa por 98 a 81 ataques completos. Depois ficou com o horário e escolheu a rádio. A tela mostrou R$ 989, confiança de Nina reduzida em 10, favor pendente e nenhuma indicação. As notas do duelo foram enviadas aos juízes reais. O teste injetou o resultado da abertura após verificar uma falha sem pagamento.

![[Qualidade/Quadros/Camarim.png]]

![[Qualidade/Quadros/Horario.png]]

![[Qualidade/Quadros/Acerto.png]]

A outra trajetória usou a perua, sofreu eliminação, reservou o domingo e saiu pela pausa de Asfalto. A comparação dos bytes da v1, dos recordes e do saldo original passou. A revisão visual cobriu as nove telas de escolha e resultado, a contagem inicial e a legenda na cauda. Não houve nova atuação em 3D nem teste físico de som e controle.

![[Qualidade/Quadros/Contagem.png]]

O histórico descartável percorreu 45 pontos de retomada. A montagem do resumo confirmou 36 trajetórias e 252 prefixos. A gravação experimental manteve o acerto de 133 pagantes em R$ 1.272,50 no caminho de Sete Lagoas. A coda foi ensaiada com intervalos de quadro de 5 e 311 ms. A variação de dificuldade coincidiu nas 30 chamadas em Python e C++. Esses sistemas ainda são exclusivos dos testes.

## Bancada, contrato e partida

O ensaio completo de interface produziu 70 capturas de carreira com o baixo local de Betim. A rota com promessa quebrada mostrou a bancada fechada pelo favor, o contrato de BH sem adiantamento e a chegada com os mesmos R$ 989. A banda que cedeu o sábado chegou ao recibo com R$ 789. Montou o pedal por R$ 90 e reformou o conector por R$ 25. Dispensar Dário preservou a indicação de Jô.

![[Qualidade/Quadros/Pedal.png]]

![[Qualidade/Quadros/Recusa.png]]

O teste aproveitou uma cópia desse mesmo instante em memória para comparar a recusa de tudo com a ida ao festival. Na garagem sobraram R$ 674. Assinar para Divinópolis e voltar da revisão conservou esse saldo. Confirmar a partida descontou R$ 80 uma vez. No festival havia R$ 594, sem receber o próximo cachê. Os dois percursos mantiveram a carreira original e as preferências da cópia de teste.

![[Qualidade/Quadros/Viagem.png]]

O teste de navegação percorreu 9.276 estados e 20.870 transições a partir de 36 origens. Foram necessários até sete comandos de voltar para sair. Os testes de armazenamento usaram arquivos .trial, com reabertura depois de compras, recusas, assinatura, despesa e acerto simulado. Ver [[Tecnica/Migracao]].

## A nota devolvida por Jô

O duelo com a faixa local produziu 47 capturas. No Insano, com a semente 2019, a partida armou **Palhetada extra** aos 56.500 ms e Jô devolveu aos 62.000 ms. O aviso de quatro segundos antecedeu a frase dos 66 s. A nota de L1 aos 67.500 ms sobreviveu à pausa. No teste do acerto, o toque virtual levou o combo de 17 a 18. No teste sem o toque, o combo caiu a zero e o desempenho de 100 a 93. A pontuação da música permaneceu em 71.600 no instante do julgamento nos dois casos.

![[Qualidade/Quadros/Palhetada.png]]

As medições GDI cobrem 296 painéis de bancada e contrato e 92 telas de viagem. A prova em SDL usou controle virtual, saída de áudio simulada e uma segunda execução com a cópia local da faixa original. A corda rompida foi testada como observadora dos julgamentos em quadros regulares e irregulares. O ensaio combina a pista da guitarra com os avisos em tela. A saída permaneceu simulada. Ainda faltam a escuta e o teste com um DualSense físico.

## A tarde do festival e o risco da bilheteria

Em Divinópolis, a banda que deve a caixa de Betim precisa decidir como passar a tarde. A montagem quita o favor e fecha o ensaio de Lia. A passagem com Lia preserva a dívida. As duas saídas do mesmo ensaio mantiveram R$ 769 no caixa e a confiança de Nina em +5. O ensaio de Sabará em 30 históricos e 204 composições de tela distingue ausência de lembrança, registro incompatível e escolha válida.

![[Qualidade/Quadros/Festival.png]]

Em Sete Lagoas, a consulta mostrou o efeito de 0, 32, 132, 133 e 200 pagantes. Aos 133 a banda supera BH em cinquenta centavos. Os R$ 989 permaneceram no caixa durante a consulta e viraram R$ 909 na chegada. Nenhum ingresso foi vendido. A verificação isolada cobriu 20.301 combinações de pagos e cortesias. O acerto em arquivo descartável aceitou um vencedor entre duas conexões, desfez três interrupções e rejeitou a inversão do reencontro com Jô. Duas relações de canhotos com a mesma quantidade de pagantes ainda são indistinguíveis ao reabrir o arquivo.

![[Qualidade/Quadros/Bilheteria.png]]

## Corda rompida no segundo ataque

No Insano com a semente 2019, duas setas para a esquerda a partir do tremor selecionaram a corda. O ataque saiu aos 56,5 s e Jô devolveu aos 62 s. R2 aos 66 s e L1 aos 66,5 s repararam a corda verde. Sem o segundo acerto, o desempenho caiu de 100 para 93 uma única vez e o timbre voltou sozinho aos 70 s. O aviso permaneceu por mais 1,6 s. A medição do áudio usou amostras sintéticas e os dois canais. Sem guitarra separada, a opção ficou oculta.

![[Qualidade/Quadros/Corda.png]]
![[Qualidade/Quadros/Reparo.png]]

A investigação do roubo cobriu 864 combinações sintéticas e 810 cenários de cobrança. Outros 2.400 caminhos nos mapas de duas e quatro rodadas deram 600 turnos sem ataque, 1.170 bloqueios, 360 transferências, 90 devoluções de um custo e 180 de dois custos. A simulação usou a corda como substituta apenas para pagar o ataque e testar a defesa. A integração seguinte usou o próprio roubo.

## O que acontece quando Jô devolve o roubo

A consulta de saldos passou por 108 combinações. Nos 1.755 cenários com mapas, os 810 recibos com entradas comparáveis coincidiram com a previsão. A integração verificou 195 partidas, 30 saltos de relógio e 40 variações da seleção. A captura local usou o instrumental de 82 segundos com saída simulada, controle virtual e semente 2019.

![[Qualidade/Quadros/Roubo.png]]

Com duas cargas, armar gastou uma e a devolução entregou a última a Jô. Com apenas uma, a devolução não encontrou carga livre. Os dois músicos recuperaram o custo. O recibo sumiu na pausa e reapareceu na volta. Repetir a leitura até 69.999 ms não repetiu a transferência. Aos 70.000 ms o quadro desapareceu.

![[Qualidade/Quadros/Reembolso.png]]

## Repertório de contrato em teste isolado

Nos cinco níveis, os quatro cortes somaram 2.729 notas. A abertura do festival começa aos 2.000 ms e não corta uma sustentação no meio. A checagem de 42.108 finais variou o atraso de −300 a +300 ms, com e sem ajuda. A menor folga foi de 39 ms na segunda faixa de BH no Insano. Restaram 6 ms com o último quadro antecipado em 33 ms.

Das 36 origens simuladas saíram 68 acertos, 68 saídas sem receber e 36 recomeços da segunda faixa. Em Divinópolis houve 12 passagens extras e duas montagens com Jô. Os 18 cenários de portaria usaram números de teste. Seis tentativas sem portaria foram recusadas. As 36 voltas à garagem mantiveram a fita pendente. BH e Divinópolis também foram conferidos no cliente. A portaria de Sete continua na simulação.

## Asfalto no palco e a saideira de BH

No Difícil, a partida em SDL tocou as 106 notas do primeiro corte e as 67 da segunda música. Ausência de uma das faixas, interrupção antes do fim e derrota na segunda mantiveram a posição do show. O caixa foi de R$ 989 a R$ 1.241 só depois da confirmação de R$ 252.

![[Qualidade/Quadros/Repertorio.png]]
![[Qualidade/Quadros/Comissao.png]]

Em Divinópolis, 146 notas entraram no recorte de 52 segundos. O refrão começou depois de dois segundos. Quem chegou com R$ 594 saiu do acerto com R$ 944. O teste com a dívida de Jô e a passagem de Lia conservou os R$ 1.119 e a possibilidade de bis depois de quitar o favor. Voltar na primeira fala encerrou o ensaio. Só confirmar a ajuda acrescentou o evento.

![[Qualidade/Quadros/CamarimSabara.png]]
![[Qualidade/Quadros/Ajuda.png]]

Os 20 mapas do ensaio de contrato passaram com entradas simuladas. O juiz reconheceu 2.729 notas, incluindo 446 acordes, 1.198 sustentações e 44 ligados. O teste da leitura do áudio simulou quadros de 40, 340 e 640 ms sem abrir dispositivo. Todos os testes de gravação usaram bancos descartáveis e o perfil de origem do ensaio permaneceu igual, byte por byte. A execução com áudio real nos alto-falantes e a resposta no controle físico ainda precisam de conferência.

## Betim em memória

| Teste | Evidência | Limite |
| --- | --- | --- |
| career.betim | 36 ramificações com transporte, acordo, convite, dívida, compra e revanche | O calendário recebe os meses completos e os shows distintos do chamador |
| stage.betim | 96 combinações em 8.267 verificações dos oito planos | Posições de câmera e legendas, sem render |
| stage.visit | 36 trajetórias em 1.034 verificações de palco e saldo | Sem gravação no perfil |
| career.duel_flow | 20 partidas com carga dos mapas de Betim, duas chegadas e vitória ou eliminação nas cinco dificuldades | Um comando de teste confirma a abertura posterior |
| career.migration | Troca do supervisor antes e depois da confirmação, três identidades preservadas, seis arquivos comparados | Cópias consolidadas e processo encerrado de forma controlada |
| charts.betim_long | 20 pares de nível e rodada, 80 combinações de inversão, 325 instantes de ataque na união dos mapas | Grade separada, sem gravação de 152 s |
| battle.long_chart e battle.long_match | Validação dos cinco mapas e disputa de quatro rodadas com pausa, defesa e confirmação aos 121.999 ms ou 122.000 ms | O empate de desempenho é induzido em metade das partidas |
| battle.coda | 11, 13, 13, 15 e 17 ataques do Fácil ao Insano. Na última nota, soltar aos 151.724 ms quebra a sustentação. Aos 151.725 ms a sustentação já vale | O teste entrega os eventos completos dos dois músicos ao comparador |

## Quadro do palco e áudio

A primeira captura ficou preta. A revisão da textura de renderização produziu três quadros válidos, com 385788 pixels classificados como claros na amostra de 6200 ms. O executável Windows de 64 bits percorreu a faixa Asfalto de 3234000 amostras por canal, 44100 Hz, estéreo, com a fonte silenciada. A DLL registrou 212 de 212 acertos, combo 212 e 96200 pontos. O processo terminou com status 0.

![[Qualidade/Quadros/Palco.png]]

O novo enquadramento deixa o baterista visível acima da pista e afasta os microfones dos rostos. Há refletores parcialmente cortados no alto. Os personagens seguem o pulso e usam poses genéricas. O cliente Unity aceita teclado com leitura por quadro. Ainda faltam o teste de latência presencial e a integração do controle neste cliente.

## Aplicativo principal

![[Qualidade/Quadros/Pista.png]]

![[Qualidade/Quadros/Garagem.png]]

A segunda banda escolheu divulgação. O cartão da cópia mostrou reputação 12 e entrosamento 45. Na simulação, o arquivo sumiu durante o show. Restaurar e repetir a confirmação manteve o cachê em R$ 225. Um bloqueio persistente de gravação também permitiu sair pelo aviso de descarte sem alterar o saldo anterior.

![[Qualidade/Quadros/Recuperacao.png]]

Falta ouvir a mixagem em caixas e fone, jogar com DualSense físico por cabo e Bluetooth, medir o conforto do dedilhado e avaliar a resposta do controle. A inspeção de quadros e os testes automáticos não substituem essas verificações.

### A fita da garagem

A saída da mesa levou a banda de volta a Contagem com R$ 674. Em Difícil, o teste tocou 106 de 106 notas em 36.866 ms na versão curta e 212 de 212 em 73.333 ms na integral, com 43.800 e 96.200 pontos. A prova também passou por falha de desempenho, pausa, treino, troca, repetição, cancelamento, áudio ausente, arquivo ilegível e interrupção a 1 ms do final. O caixa, o arquivo v1 e os recordes ficaram intactos. O controle é virtual e a saída de áudio é simulada.

![[Qualidade/Quadros/FitaVersoes.png]]
![[Qualidade/Quadros/FitaCurta.png]]
![[Qualidade/Quadros/FitaSolo.png]]

### Provas independentes do cliente

- A cronologia passou por 32 reaberturas e quatro reversões de transação em seis bases descartáveis. O calendário aceitou 24 pares coerentes e recusou 264 cruzamentos entre origens e ordens de escolhas diferentes.
- O levantamento de Sete Lagoas varreu 33.229 origens da primeira etapa. Seis amostras renderam 50.652 cenários de bilheteria e 1.272 caminhos de volta à garagem. Esses números descrevem simulações.
- A prova de Curto-circuito comparou 300 execuções da versão curta e 600 da longa nos cinco níveis. Em 60 controles sem subdivisão de tempo, a defesa já tinha encerrado antes da entrega do corte. A longa permanece em estudo.

### Curto-circuito e entrada em Betim

O mapa Insano com ajuda, duas cargas e devolução ligada foi executado no cliente de três maneiras. O corte aos 25 s terminou em 26,5 s sem custo. Errar o vermelho custou uma carga e permitiu bloquear. Tentar reservar apenas aos 25.890 ms não armou o corte e a defesa devolveu a inversão a Jô. A perda de foco com 1.250 ms de atraso voltou ao tempo da solicitação. O botão já segurado na retomada não gerou novo ataque.

![[Qualidade/Quadros/CorteReserva.png]]
![[Qualidade/Quadros/CorteSucesso.png]]
![[Qualidade/Quadros/CorteFalha.png]]

A contagem de carreira mostra as baquetas levantadas aos 1.150 ms, o quarto ataque aos 1.500 ms e a indicação de palco estático no canto superior. São poses do instrumento já disponível. Uma atuação específica da personagem e a avaliação física da latência continuam pendentes.

![[Qualidade/Quadros/TempoVazio.png]]
![[Qualidade/Quadros/TempoEstatico.png]]
![[Qualidade/Quadros/TempoQuatro.png]]

### Caixa da banda e passagem com Lia

A conferência da mesa percorreu 34 compras, 92 viagens e 8 opções bloqueadas. Outra prova comparou 19 projeções a 25 saídas. A leitura por GDI cobriu 272 combinações de tela. A visita em SDL conferiu o caixa real durante as duas revisões e a entrada em Divinópolis. Oito trajetos de teste cruzaram pedal, ajuda a Jô e passagem com Lia.

![[Qualidade/Quadros/CaixaPedal.png]]
![[Qualidade/Quadros/CaixaCabo.png]]
![[Qualidade/Quadros/LiaPedal.png]]

### Recuperação em Betim

Os testes de partida compararam 180 percursos no ensaio e 360 na formação longa de laboratório. O cliente percorreu o Insano com duas cargas aos 56 s. Em duas partidas, Jô tinha 100 e o jogador 65 por causa de notas perdidas. O cartão marcou 3/4 aos 72 s. Aos 74 s, as tentativas terminaram em 77 com três acertos e 90 com quatro. O bônus entrou uma vez, sem alterar a pontuação ou a contagem de notas. Com os dois a 100 ao armar, Jô cortou a frase. Controle SDL virtual e áudio simulado. Falta medir o gesto e ouvir a mixagem no PC.

![[Qualidade/Quadros/ImprovisoEscolha.png]]
![[Qualidade/Quadros/ImprovisoCorte.png]]
![[Qualidade/Quadros/Improviso.png]]
![[Qualidade/Quadros/ImprovisoSeis.png]]
![[Qualidade/Quadros/ImprovisoDez.png]]

### Último acorde e camarim de Sabará

No Difícil, os 144 ataques da execução de Betim passaram pelos dois julgadores. A cena no instante de 80.500 ms manteve a mensagem de Lia nas duas apresentações. A mão repousa na ponte quando o palco está animado.

![[Qualidade/Quadros/AcordeFinal.png]]
![[Qualidade/Quadros/AcordeEstatico.png]]

No percurso de Divinópolis a banda chegou ao resumo com R$ 944, uma passagem com Lia, o pedal e o cabo. As ações de ouvir, parar, interromper e repetir preservaram o saldo, a linha principal e o estado da visita. A comparação da passagem com as fontes originais confirmou 529.200 valores idênticos. O teste do leitor reproduziu a leitura parcial da mixagem em memória. A checagem do tamanho na função pública foi revisada no código.

![[Qualidade/Quadros/OuvirLia.png]]
![[Qualidade/Quadros/BaixoLia.png]]
![[Qualidade/Quadros/TresLia.png]]
![[Qualidade/Quadros/QuatroLia.png]]

O teste de caminhos percorreu 300 acertos de viagem e 140 pedidos de cabo. A prova de interface em SDL verificou a revisão de guardar, o empréstimo, a proteção de eventos repetidos e o reconhecimento por Nina. A leitura de 7.800 composições conferiu os estados de equipamento das viagens. A montagem e a dívida não foram usadas como prova do ensaio com Lia.

![[Qualidade/Quadros/CaboPedido.png]]
![[Qualidade/Quadros/CaboBusca.png]]
![[Qualidade/Quadros/CaboVolta.png]]

Em Sete Lagoas, duas simulações de público com zero e 200 pessoas terminaram com o mesmo repasse de R$ 5 no teste isolado com dois ingressos pagos e uma cortesia. Esses canhotos só existem na prova. A prévia continua na portaria. As avaliações de controle físico e de som pelos alto-falantes continuam abertas.

### Escudo, chamada e confiança da banda

A prova de leitura em duas partidas comparou 2.381 estados na formação curta e 4.219 na longa. Os dois observadores usaram os mesmos comandos e o segundo repetiu leituras sem alterar acertos, saldos ou resultado. Para comparar os aros sobre a mesma nota verde, o teste ajustou a velocidade visual para 85% somente nas duas capturas de 28.400 ms. O ensaio restaurou a velocidade anterior antes de continuar. O tempo de julgamento é o mesmo nas duas imagens.

![[Qualidade/Quadros/DepoisDaDupla.png]]
![[Qualidade/Quadros/EscudoSimples.png]]
![[Qualidade/Quadros/EscudoDuplo.png]]
![[Qualidade/Quadros/SemBloqueio.png]]

Com a semente 2019, no Fácil Jô responde ao desafio. No Insano ela devolve e o jogador vê os quatro comandos. O Difícil bloqueia e não exibe uma falsa chamada. Conferência do painel aos 66.500 e 70.000 ms.

![[Qualidade/Quadros/RiffRival.png]]
![[Qualidade/Quadros/RiffJogador.png]]
![[Qualidade/Quadros/RiffResposta.png]]

Em Sabará, o resumo mantém a passagem de Lia e a variação assinada de confiança de Nina. Na outra visita, o favor foi pago com trabalho e o texto esclarece a ausência de compras.

![[Qualidade/Quadros/ConfiancaNina.png]]
![[Qualidade/Quadros/FavorEmSabara.png]]

### Articulação de guitarra

Em [[Qualidade/Solos]], a comparação de Sunshine orienta o treino nos mapas Expert e Insano. O segundo gesto aos 147.969 ms tem pouca evidência de um ataque novo no sinal analisado. O trecho de Like a Stone tem duas opções para sustentar a nota nos três primeiros níveis. Dependem de avaliação musical. Os dez mapas das duas músicas permanecem intactos.

## Controle, acerto e reencontro

O diagnóstico de eventos iguais encontrou 50 divergências na sessão e 30 no duelo. Na mesma grade corrigida, os dois contadores chegaram a zero. A regressão cobre 280 percursos e 20 mudanças de lote, nas cinco dificuldades com e sem ajuda. Em controller.chords há 80 pares de teclado e controle, além de testes de soltura, foco, retomada, volta do relógio e velocidade de 25% no editor. O dispositivo foi simulado.

Aos 56,5 s no Insano, a semente 2019 devolve a Palhetada extra de Jô. Deixar passar 14 ataques reduz o desempenho para 2. Segurar L1 desde 67.450 ms e acrescentar L2 em 67.500 ms resulta em derrota com 0, sem ganho de ataque. L1 sozinho mantém a partida em 4. A prova inclui as duas durações de laboratório. No cliente a faixa curta produziu 48 capturas de duelo.

![[Qualidade/Quadros/EliminacaoExtra.png]]

Na volta da bancada, o recibo do domingo preservou os R$ 674. Na escuta de Lia, as capturas da mesma passagem com e sem F8 mostram a mão em repouso no três e a indicação de entrada mesmo em modo estático.

![[Qualidade/Quadros/TotalBancada.png]]
![[Qualidade/Quadros/MaoNoTres.png]]
![[Qualidade/Quadros/MaoNoQuatro.png]]
![[Qualidade/Quadros/MaoEstatica.png]]

O ensaio com os arquivos locais incluiu 75 capturas de visita na revisão com Dário. A banda veio de BH com R$ 1.241. Cancelou a dispensa, ouviu a proposta e reencontrou Jô com o mesmo saldo e a mesma dívida. A revisão de perfis usou a banda sintética em diretório de teste.

![[Qualidade/Quadros/SegundaVia.png]]
![[Qualidade/Quadros/ReverDario.png]]
![[Qualidade/Quadros/SoloEmBH.png]]

Os testes de frases conferem a volta da mão e o fim da sustentação em Sunshine e o contorno de três respostas em Like a Stone. Continuam aceitas as duas articulações em discussão aos 147.969 ms. A prova lê os mapas sem decidir por audição entre as variantes.

## Indicações de ataque e decisões de Contagem

A revisão com os instrumentais locais gerou 53 capturas de duelo e 81 de visita, com o dispositivo SDL virtual e o áudio de saída simulado. No Insano, em 26.430 ms, o jogo reconheceu a chegada de L1 e aguardou o tempo do corte. No Tremor devolvido, após a falta de R2, as bordas estáticas continuaram até o fim do efeito e a instrução deixou de exigir um ataque impossível.

![[Qualidade/Quadros/CorteRecebido.png]]
![[Qualidade/Quadros/TremorParcial.png]]

No Desafio de riff a semente 2019 devolveu a resposta ao jogador. O relógio mostrou a pausa do três em 71.100 ms, a meta atingida em 72.175 e o bônus apenas em 74.000. No segundo percurso os dois primeiros ataques expiraram e o aviso de meta perdida apareceu em 70.750. A banda ainda podia ganhar pontos nas notas restantes.

![[Qualidade/Quadros/MetaRiff.png]]
![[Qualidade/Quadros/RiffPerdido.png]]

Na abertura do Difícil, L1 em 2.000 e R2 em 2.040 ms produziram os quadros de 2.020 e 2.060 ms. A primeira indicação mostrou uma cor de duas e 100 pontos. A segunda confirmou os dois dedos e 200 pontos. Nos mapas instalados de Fácil e Normal não há acordes. A prova das três cores nesses níveis usa exemplos sintéticos para verificar os limites do juiz.

![[Qualidade/Quadros/FaltaR2.png]]
![[Qualidade/Quadros/AcordeInteiro.png]]

A etiqueta de Nina passou por cancelamento, confirmação, nova tentativa interrompida e substituição pela versão com solo, mantendo o caixa em R$ 674. O teste também enviou duas confirmações no mesmo lote de eventos e verificou que a escolha não foi pulada. Em outro percurso a chegada a Sete manteve os R$ 909 depois do deslocamento. O número 200 é o limite de pessoas. O cliente não confirmou vendas.

![[Qualidade/Quadros/EtiquetaPlacar.png]]
![[Qualidade/Quadros/TrocarFita.png]]
![[Qualidade/Quadros/PortariaPendente.png]]
