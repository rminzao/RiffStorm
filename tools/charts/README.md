# Mapas de guitarra

Execute os comandos na raiz do repositório. O gerador usa Python 3.12, NumPy, SciPy e SoundFile nas versões de [requirements.txt](../analysis/requirements.txt). Se a guitarra já foi separada, esta etapa dispensa Demucs e GPU.

## Conferir os mapas

O primeiro teste usa a biblioteca padrão do Python. Ele confere os dez mapas versionados, os limites de cada dificuldade, as repetições do riff, as passagens de solo e o final sustentado de November Rain.

```shell
python -B tests/analysis/test_charts.py
```

O segundo teste é local. Substitua `PASTA_MUSICAS` pelo diretório que contém as subpastas `Sunshine` e `NovemberRain`. Cada uma deve conter `musica.flac` e `guitarra.flac` sincronizados a 44,1 kHz. Os áudios ficam fora do repositório.

```shell
python -B tests/analysis/check_stems.py "PASTA_MUSICAS"
```

Ele verifica a duração e procura sinal nos primeiros 120 ms de cada nota na pista isolada. Um trecho audível ainda pode conter outra guitarra ou vazamento de instrumentos. A revisão de ouvido e no controle continua importante.

## Refazer os arranjos

```shell
python -B tools/charts/arrange.py "PASTA_MUSICAS" Sunshine
python -B tools/charts/arrange.py "PASTA_MUSICAS" NovemberRain
```

O argumento final é opcional. Sem ele, o script processa as duas faixas. A entrada é somente leitura. A execução substitui os cinco JSON de notas em `charts/<faixa>`. Confira alterações manuais nesses arquivos antes de regenerar.

Os tempos usam milissegundos a partir do início do áudio. As âncoras foram medidas nas gravações de 250019 ms e 536089 ms, respectivamente. O script recusa desvios de duração acima de 30 ms. Uma gravação com a mesma duração pode ter outra introdução ou edição. Para versões diferentes, gere um mapa pelo importador geral e ajuste os pontos no editor.

- Em **Sunshine**, cada par de âncoras delimita uma frase de dois compassos. O arranjo busca as palhetadas próximas das subdivisões e conserva a sequência de botões do riff quando a banda muda de tom.
- Em **November Rain**, o piano inicial fica livre. O solo recebe prioridade sobre a guitarra de base. O final usa sustentações medidas no registro agudo para que o acompanhamento não gere toques extras.
- O gerador geral em [chart.py](../analysis/chart.py) e [fingering.py](../analysis/fingering.py) mantém os tempos mais simples nos níveis seguintes. Ele evita saltos rápidos, conserva a cor da nota repetida e exige uma segunda altura estável para sugerir acordes. Os solos usam um botão por vez.

## M03 · Seis arranjos revisados

A referência anterior é `706f0ef`. Os valores separados por barras seguem a ordem Fácil, Médio, Difícil, Especialista e Insano. Um ataque é um instante distinto. Um acorde de três botões conta como um ataque, um acorde e três notas. Um salto rápido liga duas notas simples consecutivas a mais de duas posições de distância em menos de 310 ms.

Nos primeiros cinco arranjos, os 25 mapas mantiveram os instantes de ataque e a duração máxima de cada grupo. Os saltos rápidos passaram de 1.111 para zero. O mínimo aceito é de 90 ms entre grupos e 85 ms entre soltar e apertar a mesma cor. Esses limites também valem para Asfalto.

| Faixa | Notas antes → depois | Acordes antes → depois | Saltos antes → depois |
|---|---|---|---|
| Thunderstruck | 301/475/991/1326/1849 mantidas | 0/0/175/258/213 mantidos | 0/0/26/57/248 → 0/0/0/0/0 |
| Na Sua Estante | 208/295/827/1015/1235 → 208/295/823/1008/1227 | 0/0/149/223/266 → 0/0/145/216/258 | 0/0/35/35/72 → 0/0/0/0/0 |
| Slow Ride | 290/543/1247/1835/2342 → 290/543/1241/1823/2329 | 0/0/271/404/415 → 0/0/265/394/404 | 0/0/34/108/247 → 0/0/0/0/0 |
| School’s Out | 173/282/524/801/1040 → 173/282/516/788/1030 | 0/0/122/180/176 → 0/0/114/170/167 | 0/0/6/42/89 → 0/0/0/0/0 |
| Hit Me With Your Best Shot | 183/249/561/777/974 mantidas | 0/0/121/183/217 mantidos | 0/0/25/36/51 → 0/0/0/0/0 |
| Asfalto | 85/153/212/287/458 → 85/153/212/279/353 | 0/0/19/57/113 → 0/0/19/49/105 | 0/0/1/1/19 → 0/0/1/0/0 |

Distribuição das notas do Insano nas posições 0 a 4, na ordem L2, L1, R1, R2 e X. O objetivo musical foi preservar a repetição de cada frase. Por isso, a quantidade de notas varia entre os botões.

| Faixa | Antes | Depois |
|---|---|---|
| Thunderstruck | 467/357/428/320/277 | 354/459/489/362/185 |
| Na Sua Estante | 243/354/320/183/135 | 206/369/340/212/100 |
| Slow Ride | 442/500/411/482/507 | 340/571/472/557/389 |
| School’s Out | 181/240/207/222/190 | 137/263/242/243/145 |
| Hit Me With Your Best Shot | 170/253/211/190/150 | 148/264/228/209/125 |
| Asfalto | 46/117/95/115/85 | 31/99/77/88/58 |

### O que cada revisão cobre

- **Thunderstruck.** A introdução do Insano tem 256 notas entre 870 e 29.485 ms. O Si da corda solta apareceu entre os picos de 125 das 128 posições pares. A primeira metade repete 0–1–0–2. A descida muda a posição da mão para limitar cada ida e volta a uma ou duas casas. Nos quatro blocos iniciais dos níveis acima do Fácil, o quarto campo opcional indica hammer-on (1) ou pull-off (2). As bordas dos blocos deixam a mão livre.
- **Na Sua Estante.** A guitarra aguda repete Ré–Sol♯–Lá em 7.937–9.878 e 16.912–19.476 ms. A melodia orienta o dedilhado sobre a base. Em 10.371–10.591 ms, o Insano repete a mesma cor onde antes alternava 4–0–4.
- **Slow Ride.** O canal direito evidencia respostas ascendentes em 5.193, 6.216, 9.279 e 13.380 ms. O Insano repete 1–2–3 nas quatro. A revisão também mantém o mesmo botão em 464.270 e 464.469 ms. A sustentação de 853 ms em 274.232 ms mudou de botão para evitar um salto.
- **School’s Out.** O canal direito ajuda a distinguir o Lá de seu harmônico. As respostas aos 2.814, 6.465 e 10.322 ms repetem 4–2–2–3–1–0 no Insano, com a última passagem abreviada. Os acordes de 1.207 ms foram mantidos.
- **Hit Me With Your Best Shot.** As quatro voltas da introdução usam uma tecla principal por acorde de Mi–Lá–Dó♯ menor–Si. Nos níveis altos, as combinações mantêm essa tecla. As notas omitidas pelos níveis menores continuam fora do mapa.
- **Asfalto.** A partitura de [asfalto.py](asfalto.py) contém 225 instantes de guitarra. O Especialista e o Insano agora seguem todos. O Insano perdeu 97 entradas de baixo ou viradas que também interrompiam sustentações. Os acordes de apoio preservam a diferença de dificuldade. Entre 43.333 e 56.667 ms, os dois mapas trazem 64 notas simples, com cada frase tocada ao contrário na segunda metade. Fácil, Médio, Difícil e áudio permaneceram intactos para preservar a referência do Unity. O Difícil ainda tem um salto de 3 para 0 em 6.458–6.667 ms.

### Reproduzir e validar

Na raiz do projeto, use Python 3.12. Os comandos abaixo conferem os mapas sem gravá-los. Acrescente `--write` a um dos seis scripts para aplicar a revisão correspondente. Os cinco primeiros partem dos JSON existentes em `charts`, incluindo seus tempos manuais. [asfalto_lead.py](asfalto_lead.py) parte do gerador legado e grava apenas os dois níveis superiores em `assets/Asfalto`. Rodar o gerador legado diretamente no destino sobrescreve a revisão.

```shell
python -B tools/charts/thunderstruck.py
python -B tools/charts/pitty.py
python -B tools/charts/slow_ride.py
python -B tools/charts/schools_out.py
python -B tools/charts/best_shot.py
python -B tools/charts/asfalto_lead.py
python -B -m unittest discover -s tests/analysis -p "test_*.py"
```

Para isolar um arranjo, execute seu teste com o mesmo nome do script, por exemplo `python -B tests/analysis/test_slow_ride.py -v`. Os testes dos arranjos usam a biblioteca padrão. A suíte completa inclui testes de instalação que precisam criar junções temporárias no Windows.

A análise musical usou trechos das guitarras isoladas já disponíveis localmente. No restante das cinco gravações, a revisão limitou os saltos físicos. A presença de sinal foi conferida nos primeiros 120 ms de cada um dos 5.983 ataques distintos dessas faixas, com RMS mínimo acima de 0,003. Isso permite detectar silêncio. Ainda é preciso avaliar por ouvido a separação dos instrumentos e testar o conforto das sequências no controle.
