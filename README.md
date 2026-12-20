# RiffStorm

Jogo de ritmo e editor de notas para Windows x64, ambos em C++20. Toque guitarra no teclado ou no DualSense, repita um trecho difícil e ajuste as notas no editor. A demo **Asfalto** vem com a mixagem, a guitarra isolada e cinco dificuldades.

**Desenvolvimento em pausa.** A `main` contém a versão **1.3**. A [prévia 2.0](https://github.com/rminzao/RiffStorm/tree/codex/riffstorm-2) preserva a campanha experimental, os duelos e a garagem 3D em uma branch separada.

[Manual](docs/LEIA-ME.txt) · [Músicas e editor](docs/BIBLIOTECA.md) · [Arquitetura](docs/arquitetura.md) · [Testes e contribuição](CONTRIBUTING.md) · [Licenças](docs/LICENCAS.md)

## Como compilar

Use Windows 10 ou 11 de 64 bits, Visual Studio 2022 com **Desenvolvimento para desktop com C++**, Windows SDK e CMake 3.22 ou mais recente. Baixe o código da `main` ou use `git clone https://github.com/rminzao/RiffStorm.git` e entre em `RiffStorm`. Abra o PowerShell na raiz do projeto.

```powershell
.\compilar.cmd
.\build\bin\Release\RiffStorm.exe
```

O segundo executável, `build\bin\Release\RiffStormEditor.exe`, abre o editor. Deixe `SDL2.dll`, `Arte` e `Musicas` junto dos executáveis. A demo funciona offline, sem Python, Unity ou conta externa.

## Primeira partida

1. Conecte o DualSense por USB com um cabo de dados ou emparelhe via Bluetooth. Para jogar pelo teclado, vá direto ao menu.
2. Confira a saída de som padrão do Windows. Se o USB transferir o áudio para o controle, selecione o fone ou as caixas e reabra o jogo.
3. Escolha **Jogar → Asfalto**. Comece no Fácil com três botões ou no Normal com quatro. A partir do Difícil são cinco.
4. Aperte a cor quando a nota alcançar a linha branca. Segure as caudas até o fim e toque juntas as cores de um acorde. Para repetir um solo, pause e escolha **Treinar trecho**.

| Ação | Teclado | DualSense |
| --- | --- | --- |
| Confirmar / voltar | Enter / Esc | X / Círculo |
| Dificuldade na lista | ← / → | L1 / R1 |
| Verde, vermelho, amarelo | A, S, D | L2, L1, R1 |
| Azul, laranja | F, G | R2, X |
| Poder durante a partida | E | Quadrado |
| Pausar | Espaço | Options |

Em **Configurações**, faça a calibração de áudio e vídeo com o equipamento da partida. O menu **DualSense** controla inclinação, luzes, gatilhos e modo Showman. A resposta tátil por USB é experimental. O microfone começa desligado. Consulte o [manual](docs/LEIA-ME.txt) para os requisitos de cada efeito.

## Biblioteca e editor

Arraste um MP3, WAV ou FLAC para o editor. Ajuste o tempo com as setas, teste o trecho com **T** e salve com **Ctrl + S**. A separação de guitarra por IA é opcional. O [guia de músicas](docs/BIBLIOTECA.md) cobre a instalação, a edição e a sincronização dos mapas.

A compilação copia [Asfalto](assets/Asfalto) se a pasta da demo ainda não existir. [charts](charts) contém mapas para outras gravações. Você precisa fornecer os áudios correspondentes. Antes de trocar de versão, feche os aplicativos e faça uma cópia externa de `Musicas` e `perfil.json`.

## Por dentro do projeto

- [Jogo](src/game) e [editor](src/editor) são executáveis independentes. Compartilham [dados e tempo](src/core), [áudio](src/audio) e [interface](src/ui). Os dispositivos e gestos ficam em [src/input](src/input).
- A pasta [tools](tools) reúne os utilitários locais. Os [testes](tests) cobrem os cenários automatizados. A [arquitetura](docs/arquitetura.md) descreve os formatos e o processamento de áudio.
- Para validar uma alteração ou montar um pacote em pasta limpa, siga o [guia de contribuição](CONTRIBUTING.md).

## Licença

O código próprio do RiffStorm está sob a [licença MIT](LICENSE). Músicas, mapas, artes, textos criativos, marcas e dependências têm tratamento separado. Confira o [escopo das licenças](docs/LICENCAS.md) antes de redistribuir.
