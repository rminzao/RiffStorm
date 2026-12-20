# Evidências da prévia de 20/12/2026

[[Projeto]] · [[Equipe/Vistoria]] · [[Equipe/Arte]] · [[Tecnica/Integracao]]

## Windows x64, configuração Release

Os testes de integração de jogo e editor foram executados em Release. O jogo e o editor passaram pelo teste de abertura e interação com áudio simulado. O teste de controle usou um dispositivo SDL virtual. O teste de entrada preservou um toque de 2 ms entre dois quadros. A simulação de eventos devolveu o mesmo resultado de 24 a 240 FPS. O teste de áudio em memória usou sinais sintéticos, publicou ganhos graduais, distinguiu os erros e verificou recuperação. O importador do editor carregou o modelo de separação já em cache e reconheceu CUDA.

O teste de carreira cobriu as duas escolhas e o banco reaberto, repetição de pagamento entre conexões, rollback, versão futura e arquivo inválido. O teste da interface percorreu derrota, nova tentativa, compra, retorno ao menu e os dois resultados, injetando 100% em cada vitória. A conta terminou em R$ 675 nesse cenário.

## Biblioteca local

Os 45 mapas completaram a simulação com a faixa correspondente, cinco dificuldades por música. As gravações pessoais ficam fora do repositório.

| Música | Fácil | Normal | Difícil | Expert | Insano |
| --- | ---: | ---: | ---: | ---: | ---: |
| Asfalto | 85 | 153 | 212 | 279 | 353 |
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
