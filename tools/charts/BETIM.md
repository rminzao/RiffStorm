# Deixa o três vazio

Instrumental original para o ensaio B01. A faixa tem duas rodadas de duelo de 16 compassos após oito compassos de passagem, a 120 BPM em 4/4. A última sustentação termina em 79.880 ms. O áudio reserva mais dois segundos de cauda depois da grade de 80 s.

## Gerar localmente

Na raiz do repositório, use Python 3.12 com NumPy 2.2.6, SciPy 1.16.3 e SoundFile 0.14.0. A síntese funciona sem samples externos, Demucs ou reprodução de som.

Para preparar um ambiente dedicado no Windows, abra o PowerShell na raiz do projeto. Se você já tem um ambiente compatível, ajuste o caminho do Python nos exemplos.

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install numpy==2.2.6 scipy==1.16.3 soundfile==0.14.0
```

Para testar a síntese sozinha, crie uma pasta que ainda não exista com os comandos abaixo. Para jogar, vá direto à [instalação pessoal no Windows](#instalação-pessoal-nova-no-windows). O instalador gera o instrumental uma vez e organiza as pistas para a campanha.

```powershell
$python = '.\.venv\Scripts\python.exe'
& $python -B tests/analysis/test_betim.py
& $python -B tests/analysis/test_betim_audio.py
& $python -B tools/charts/betim_audio.py '.\out\Betim'
& $python -B tools/charts/betim_audio.py '.\out\Betim' --verify
```

A geração já valida a gravação. Use `--verify` para conferir uma pasta existente sem sintetizar novamente. Os testes de áudio usam compassos isolados e FLAC em memória. Com o Python básico, a suíte informa quais módulos faltam e pula apenas os testes de síntese. Use o Python de áudio para executar esses testes. A semente é 20060401. Use o mesmo ambiente de bibliotecas para comparar resultados binários.

## Arquivos e critérios

- `faixa.json` aponta para `musica.flac`. O jogo também lê `guitarra.flac` e os cinco mapas de `facil.json` a `insano.json`. Os arquivos de baixo e bateria permitem revisar a mixagem.
- As três pistas usam ganho comum e 3.616.200 quadros estéreo a 44.100 Hz em FLAC PCM de 24 bits. A soma dos inteiros de `guitarra.flac`, `baixo.flac` e `bateria.flac` deve reproduzir cada amostra de `musica.flac`.
- [betim.py](betim.py) define a grade. `python -B tools/charts/betim.py 2` imprime o Difícil em JSON. [betim_audio.py](betim_audio.py) usa a união dos instantes dos níveis para articular 172 ataques. Os primeiros dois segundos têm apenas contagem de baquetas.
- O terceiro tempo de cada compasso fica em silêncio inclusive nas reflexões da sala. A primeira chamada vem da esquerda e a resposta da direita. Na segunda rodada as posições se invertem. A validação mede os canais e a presença de sinal nos primeiros 95 ms de cada ataque.

Essas verificações cobrem sincronismo, separação e integridade digital. A avaliação artística de timbre e equilíbrio depende de escuta.

## Relógio do duelo e fechamento das frases

Os tempos abaixo são milissegundos absolutos do áudio, com o início incluído e o fim excluído. A passagem ocupa 0–16.000. O primeiro ataque cai em 2.000. A contagem de baquetas abre a primeira passagem. Configure [Duel](../../src/battle/duel.h) com **duas rodadas** para este ensaio. O valor padrão do construtor é quatro.

| Fase | Rodada 1, Jô ataca | Rodada 2, jogador ataca |
|---|---|---|
| Ganhar carga | 16.000–24.000 | 48.000–56.000 |
| Armar habilidade | 24.000–26.000 | 56.000–58.000 |
| Corte e defesa | 26.000–30.000 | 58.000–62.000 |
| Prévia | 30.000–34.000 | 62.000–66.000 |
| Chamada ou inversão | 34.000–38.000 | 66.000–70.000 |
| Resposta pontuada do riff | 38.000–42.000 | 70.000–74.000 |
| Continuação musical | 42.000–46.000 | 74.000–78.000 |
| Resultado | 46.000–48.000 | 78.000–80.000 |

A carga fecha em **24.000 e 56.000**, a defesa em **30.000 e 62.000** e o bônus da resposta em **42.000 e 74.000**. Ao avançar o relógio até o limite, o motor consolida a fase. Envie um julgamento por grupo resolvido antes do fechamento, preservando a ordem temporal em quadros demorados. Um acorde incompleto ainda está pendente. Um evento recebido depois de fechar a fase não reabre a contagem.

### Ataques marcados

Os dois cortes previstos no desenho caem em 26.000 e 26.500 na primeira rodada e em 58.000 e 58.500 na segunda. [O analisador](duel_phrases.py) identifica esses ataques. A classe `Duel` reconhece atualmente as três notas da defesa. O efeito de interrupção pelo corte permanece separado dessa regra.

| Nível | Defesa 1 | Defesa 2 |
|---|---|---|
| Fácil | 27.500, 28.500, 29.500 | 59.500, 60.500, 61.500 |
| Médio a Insano | 28.000, 28.500, 29.500 | 60.000, 60.500, 61.500 |

| Nível | Rodada | Chamada | Resposta |
|---|---|---|---|
| Fácil | 1 | 34.000, 35.500, 36.000, 37.500 | 38.000, 39.500, 40.000, 41.500 |
| Fácil | 2 | 66.000, 67.500, 68.000, 69.500 | 70.000, 71.500, 72.000, 73.500 |
| Médio a Insano | 1 | 34.000, 34.500, 36.000, 37.500 | 38.000, 38.500, 40.000, 41.500 |
| Médio a Insano | 2 | 66.000, 66.500, 68.000, 69.500 | 70.000, 70.500, 72.000, 73.500 |

A resposta repete a mesma sequência de botões 4.000 ms depois da chamada. O tremor dura no máximo 1.000 ms desde a entrada da chamada. Só o primeiro ataque do Fácil cabe nesse intervalo. Nos outros níveis cabem dois. O áudio tem mais 2.000 ms de cauda depois do fim do duelo.

### Tolerâncias por nível

As janelas em ms valem para ambos os lados do instante da nota. A ajuda acrescenta 45 ms. Ao completar um acorde, o motor admite até 70 ms adicionais a partir do primeiro dedo. A tabela usa [as regras de ritmo](../../src/rhythm/chart.h) e o [perfil de Jô](../../src/battle/opponent.h).

| Nível | Perfeito | Normal | Com ajuda | Desvio máximo de Jô | Chance-alvo de pular o ataque | Ataques de carga por rodada | Mínimo para 75% |
|---|---:|---:|---:|---:|---:|---:|---:|
| Fácil | ±75 | ±155 | ±200 | ±106 | 24% | 12 | 9 |
| Médio | ±55 | ±130 | ±175 | ±83 | 18% | 16 | 12 |
| Difícil | ±45 | ±105 | ±150 | ±64 | 13% | 16 | 12 |
| Especialista | ±35 | ±85 | ±130 | ±48 | 9% | 20 | 15 |
| Insano | ±26 | ±65 | ±110 | ±32 | 6% | 24 | 18 |

Cada instante conta uma vez para a carga. Quatro acertos completos seguidos dão a segunda oportunidade de carga. A grade exige ao menos 90 ms entre grupos e 85 ms entre a soltura e o próximo toque na mesma cor. Na medição abaixo, as margens de fechamento consideram a ajuda ligada, a extensão de acordes e a cauda mais longa do grupo. A última coluna combina os extremos teóricos de adiantamento e atraso de Jô, com toques de até 52 ms.

| Nível | Menor intervalo no mapa | Folga até fechar a carga | Folga até fechar defesa ou resposta | Folga mínima de Jô na mesma tecla |
|---|---:|---:|---:|---:|
| Fácil | 500 ms | 240 ms | 300 ms | 236 ms |
| Médio | 250 ms | 240 ms | 325 ms | 157 ms |
| Difícil | 250 ms | 240 ms | 350 ms | 176 ms |
| Especialista | 250 ms | 240 ms | 370 ms | 192 ms |
| Insano | 250 ms | 140 ms | 390 ms | 134 ms |

O replay fixa as entradas de Jô a partir do mapa, do nível e da semente fornecida ao construtor. Ele sorteia omissão e desvio por ataque inteiro. Usa o julgamento sem ajuda, pressiona simultaneamente as teclas dos acordes e aceita ligados pelo toque convencional. A fita guarda comandos lógicos. Quem integra a fita ao duelo precisa tratar a inversão e a penalidade especial. Para repetir um trecho anterior, reinicie o oponente com os mesmos dados. `advance` aceita tempos monotônicos e rejeita retrocessos.

## Instalação pessoal nova no Windows

Use o PowerShell na raiz do repositório com uma compilação Release pronta. Ajuste os três caminhos iniciais, mantendo o destino em uma pasta que ainda não exista. O exemplo pressupõe que o CMake e o Python de áudio com as dependências acima estão disponíveis. Uma compilação feita por `compilar.cmd` fica em `build` dentro do repositório.

```powershell
$ErrorActionPreference = 'Stop'
$build = '.\build'
$python = '.\.venv\Scripts\python.exe'
$destino = 'E:\Jogos\RiffStorm-Betim-01'

if (Test-Path -LiteralPath $destino) { throw 'Escolha um destino novo.' }
if (-not (Test-Path -LiteralPath (Join-Path $build 'cmake_install.cmake'))) {
    throw 'Confira o caminho da compilação Release.'
}
New-Item -ItemType Directory -Path $destino | Out-Null
cmake --install $build --config Release --prefix $destino
if ($LASTEXITCODE -ne 0) { throw 'Falha na instalação dos aplicativos.' }
Copy-Item -LiteralPath .\LICENSE -Destination $destino

$musica = Join-Path $destino 'Musicas\Betim'
$producao = Join-Path $destino 'Producao\Betim'
if ((Test-Path -LiteralPath $musica) -or (Test-Path -LiteralPath $producao)) {
    throw 'O pacote já inclui Betim. Preserve a cópia existente.'
}
& $python -B tools/charts/betim_audio.py $producao
if ($LASTEXITCODE -ne 0) { throw 'Falha na geração ou verificação do instrumental.' }

New-Item -ItemType Directory -Path $musica | Out-Null
$arquivos = 'faixa.json', 'musica.flac', 'guitarra.flac', 'facil.json', 'medio.json',
            'dificil.json', 'especialista.json', 'insano.json'
foreach ($nome in $arquivos) {
    Move-Item -LiteralPath (Join-Path $producao $nome) -Destination $musica
}
```

O gerador verifica os dez arquivos juntos antes da separação. Abra `RiffStorm.exe` no novo destino e procure **Deixa o três vazio** na biblioteca. O jogo recebe oito arquivos em `Musicas/Betim`. As pistas opcionais `baixo.flac` e `bateria.flac` ficam em `Producao/Betim`, fora da biblioteca. Para conferir a soma das pistas novamente, reúna cópias dos dez arquivos em outra pasta vazia e execute `--verify` nela. Em caso de falha, preserve a pasta parcial e escolha outro destino para uma instalação nova.

## Proposta futura · Versão de palco de 152 segundos

A gravação atual de 82 s continua sendo o ensaio. Para o encontro no galpão de Betim, a proposta de [Design/Duelo](../../studio/obsidian/RiffStorm/Design/Duelo.md) reserva oito compassos de passagem, quatro rodadas de dezesseis e quatro de saída. Em 4/4 a 120 BPM, são **76 compassos de 2 s**, com 6.703.200 quadros estéreo a 44.100 Hz. A saída ocupa os últimos oito segundos do arquivo. Esta seção descreve a composição e as regras pendentes. Nenhum áudio longo foi gerado.

### O que muda no palco

A segunda rodada termina com a mão do jogador descendo pelo braço da guitarra. Na versão longa, abafar o Mi do quarto tempo depois dos 380 ms tocáveis, em 79.880 ms. A sobra de sala do ensaio cobriria a entrada de Jô aos 80 s. Deixar 120 ms para ouvir a troca de mão e entrar seco.

| Compassos de cada rodada | Rodada 3, Jô | Rodada 4, jogador |
|---|---|---|
| 1–4 | **80–88 s**. Mi5, Lá5, Sol5 e Lá5 com a palma junto à ponte. Lia dobra as raízes uma oitava abaixo. | **112–120 s**. Lá5, Sol5, Mi5 e Mi5. Abrir o último acorde, com a caixa de Nina no quatro. |
| 5–7 | **88–94 s**. Jô tenta o desafio de riff se tiver carga. Corte em 90 e 90,5 s. | **120–126 s**. Escolha do jogador até antes de 122 s. Corte em 122 e 122,5 s. |
| 8–9 | **94–98 s**. Baixo e bumbo marcam o um. Jô abre o volume no quatro, mantendo a palhetada audível. | **126–130 s**. O jogador repete a levada. Nina prepara a entrada nos tons, antes da pausa. |
| 10–11 | **98–102 s**. Jô à esquerda sobe de Mi4 a Ré5 e recua a Si4. | **130–134 s**. À direita, o jogador parte do Ré5 e resolve no Mi4. |
| 12–13 | **102–106 s**. A outra guitarra responde à direita. | **134–138 s**. Resposta à esquerda. |
| 14–16 | **106–112 s**. Retomar a base. No último compasso, duas entradas deixam o placar legível. | **138–144 s**. Guitarras em uníssono. A caixa chama a saída no último quatro. |

Nas raízes, o 5 indica acorde de quinta. Nas linhas solistas, os algarismos são oitavas. A guitarra segue a pentatônica menor de Mi. Em cada compasso, **calar todas as pistas entre +1.000 e +1.500 ms**, inclusive pratos e reflexões. Abafar antes da pausa. O ruído de corda e a palhetada de volta entram no quatro. Usar a posição estéreo da rodada para separar as vozes mesmo se a defesa mudar o alvo.

### Relógio e digitação

Os tempos são absolutos em milissegundos. A última defesa cai no quatro. O alvo fica definido na abertura da prévia, que dura 4.000 ms completos. A resposta repete os quatro instantes e botões **4.000 ms depois**.

| Rodada | Nível | Defesa | Prévia | Chamada |
|---|---|---|---|---|
| 3 | Fácil | 91.500, 92.500, 93.500 | 94.000–98.000 | 98.000, 99.500, 100.000, 101.500 |
| 3 | Normal a Insano | 92.000, 92.500, 93.500 | 94.000–98.000 | 98.000, 98.500, 100.000, 101.500 |
| 4 | Fácil | 123.500, 124.500, 125.500 | 126.000–130.000 | 130.000, 131.500, 132.000, 133.500 |
| 4 | Normal a Insano | 124.000, 124.500, 125.500 | 126.000–130.000 | 130.000, 130.500, 132.000, 133.500 |

| Frase | Notas | Fácil, 3 botões | Normal, 4 | Difícil a Insano, 5 |
|---|---|---|---|---|
| Jô | Mi4, Lá4, Ré5, Si4 | 0 1 2 1 | 0 1 3 2 | 0 2 4 3 |
| Jogador | Ré5, Lá4, Si4, Mi4 | 2 1 2 0 | 3 1 2 0 | 4 2 3 0 |

Contar botões a partir de zero. Palhetar o Lá4 no dois e repetir no quatro para que a mesma gravação sirva ao Fácil. Cada mapa escolhe uma dessas duas entradas. Preservar notas simples, sem ligados ou sustentações na chamada. Os quatro compassos de carga mantêm 12, 16, 16, 20 e 24 ataques por nível. Nos compassos de base, reaproveitar o motivo do ensaio, com retornos ligados só no Especialista e Insano.

Se o defensor completar duas notas, bloqueia. Com as três completas, a última Perfeita, devolução habilitada e uma carga disponível, **o desafio volta uma vez**. Aos 94 s, por exemplo, o aviso passa a apontar Jô. Ela precisa acertar três dos quatro grupos entre 102 e 106 s para ganhar quatro pontos de desempenho. Manter a frase, a mixagem e o relógio. O corte do compasso 6 continua separado da defesa até existir uma regra própria no núcleo.

### Coda · 144–152 s

Com vencedor definido, a banda toca a saída sozinha. Em empate de desempenho aos 144 s, propor a mesma frase para os dois, com 30 de desempenho por lado e sem poderes. O desenho de desempate de oito compassos extras exigiria outra duração. Para estes quatro, a proposta é descontar 1, 2, 3 e 4 pontos ao fim de cada compasso, respectivamente. Comparar desempenho, ataques completos e desvio absoluto médio das entradas, nessa ordem. Empate exato deixa a escolha do horário com o jogador.

- **144 e 146 s**. Retomar os dois primeiros compassos do motivo do ensaio, em Mi e Sol, com a mesma digitação de cada nível.
- **148 s**. Três palhetadas em Lá, Sol e Mi, nos tempos um, dois e quatro, botões 2, 1 e 0.
- **150 s**. Dois acordes de Mi na gravação. Exigir só o botão 0 em 150.000 e 151.500 ms, por 640 e 300 ms. Abafar a última corda em 151.800 ms e usar os 200 ms finais para a sala.

### Compatibilidade e conferência

1. Manter a instalação curta, o arquivo de 82 s, seus cinco mapas, os comandos atuais e o fim do ensaio aos 80 s. Selecionar a versão longa explicitamente, com arquivos próprios. Reutilizar os ataques até 80 s e encurtar a cauda de áudio na transição. Nunca anexar 72 s ao FLAC curto.
2. [Duel](../../src/battle/duel.h), [Match](../../src/battle/match.h) e [o validador](../../src/battle/rehearsal_chart.h) aceitam a versão de quatro rodadas quando solicitada por código. O relógio das habilidades fecha em 144 s. Uma igualdade de desempenho reserva a coda. O [comparador](../../src/battle/coda.h) recebe os eventos das duas execuções completas. O cliente ainda usa somente o ensaio.
3. A [grade de palco](betim_long.py) reutiliza os motivos e as defesas de [betim.py](betim.py). No Insano os ataques de preparação aos 97.750 e 129.750 ms usam o centro para afastar os saltos de três casas em 250 ms. As 20 combinações de rodada e dificuldade passaram nos testes com 325 ataques distintos na união dos cinco mapas. A coda contém 11, 13, 13, 15 e 17 ataques do Fácil ao Insano.
4. A integração das entradas ao cruzar a coda, a gravação, a escuta e a atuação em palco permanecem pendentes. A síntese deve separar a escolha da frase e a posição estéreo de cada rodada. Confirmar a soma das pistas isoladas e os 200 ms finais da sala antes de qualquer instalação.
