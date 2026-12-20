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
