# Da gravação à primeira nota

[Início](../README.md) · [Manual de comandos](LEIA-ME.txt) · [Formato e análise de áudio](arquitetura.md)

## Importar uma música

1. Abra `RiffStormEditor.exe`. Arraste um MP3, WAV ou FLAC de 1 segundo a 15 minutos. Se usar o nome `Artista - Título.mp3`, o editor separa os dois campos.
2. Segure **Shift** ao soltar para usar a análise rápida da mixagem. Para tentar separar a guitarra, instale o [uv](https://docs.astral.sh/uv/), execute `IA\Instalar.cmd` ao lado do editor e reabra o editor. A primeira preparação da IA requer internet e vários GB livres.
3. Escolha a dificuldade no editor. Antes de corrigir um solo, ouça o trecho em loop com **L**. Se houver guitarra separada, **G** alterna a escuta. Também é possível anexar uma gravação sincronizada em **+ Guitarra**.
4. Clique na grade para criar uma nota. Arraste para trocar de tempo ou cor. Com a nota selecionada, **←/→** ajusta 1 ms, **Shift + ←/→** ajusta 10 ms e **Ctrl + ←/→** muda a duração. Puxe a ponta direita para fazer uma sustentação.
5. Use **T** para testar o trecho antes de salvar. **Esc** volta ao editor. **Ctrl + S** grava o nível atual e o arquivo `.bak` preserva a versão anterior. Revise cada dificuldade separadamente.

Se todas as músicas parecem adiantadas ou atrasadas, use **Configurações → Calibrar áudio e vídeo** com o fone e o controle da partida. Se só uma frase estiver fora do tempo, ajuste as notas dessa frase no editor.

## Onde ficam os arquivos

O jogo procura `Musicas` ao lado de `RiffStorm.exe`. Em uma compilação Release, use `build\bin\Release\Musicas`. Mantenha uma cópia externa antes de apagar um build ou instalar outra versão.

```text
Musicas/
└── Asfalto/
    ├── faixa.json
    ├── musica.flac
    ├── guitarra.flac
    ├── facil.json
    ├── medio.json
    ├── dificil.json
    ├── especialista.json
    └── insano.json
```

O [manifesto da demo](../assets/Asfalto/faixa.json) aponta para a mixagem. O nome do arquivo deve coincidir com o valor de `audio`. A pista `guitarra.flac` é opcional e precisa ter o mesmo início e duração da mixagem.

```json
{"titulo":"Asfalto","artista":"RiffStorm","bpm":144,"audio":"musica.flac"}
```

Cada mapa é uma lista de notas. Este exemplo usa um toque em verde no primeiro segundo e um acorde vermelho e amarelo sustentado por meio segundo a partir do segundo seguinte.

```json
[[1000,0,0],[2000,1,500],[2000,2,500]]
```

A ordem dos três valores é `[início em ms, coluna, duração em ms]`. A prévia também aceita um quarto inteiro para ligados. Preserve esse valor ao editar um mapa que já usa a técnica. O tempo parte do início do áudio. As colunas de 0 a 4 seguem **A, S, D, F, G** ou **L2, L1, R1, R2, X**. O BPM orienta a grade e o palco. Alterá-lo mantém os tempos absolutos das notas.

| Dificuldade | Mapa | Botões |
| --- | --- | --- |
| Fácil | `facil.json` | 3 |
| Normal | `medio.json` | 4 |
| Difícil | `dificil.json` | 5 |
| Expert | `especialista.json` | 5 |
| Insano | `insano.json` | 5 |

## Usar um mapa já pronto

Por exemplo, copie a pasta [Sunshine](../charts/Sunshine) para `Musicas\Sunshine` apenas se o destino estiver livre. Confira o campo `audio` do manifesto e coloque ali a sua mixagem no formato indicado. Para esse mapa, use `musica.flac`. Renomear um MP3 não converte o áudio. Guarde uma cópia das suas edições antes de substituir qualquer arquivo.

Compare o primeiro ataque, um trecho do solo e o fim da faixa. Um corte de silêncio no início desloca todas as notas. Edições ao vivo, remasterizações e gravações com andamento diferente podem exigir outro mapa.

## Diagnóstico rápido

| Sintoma | O que conferir |
| --- | --- |
| Sem som após conectar o controle | Selecione o headset ou as caixas como saída padrão do Windows e reabra o jogo. Confira o volume do aplicativo no mixer. |
| Música ausente | Confira a pasta ao lado do executável, o arquivo `faixa.json` e o nome do áudio. Reabra o jogo após copiar os arquivos. |
| A guitarra não responde aos erros | Confira a sincronização de `guitarra.flac` e use **G** no editor para ouvir o que foi separado. |
| O solo segue a bateria ou o baixo | Escute o trecho em velocidade reduzida. Compare a guitarra e a mixagem e corrija as notas com o editor. A análise automática é um ponto de partida. |
| O controle repete comandos | Feche mapeadores adicionais, como Steam Input ou DS4Windows, e teste novamente com um único controle. |
