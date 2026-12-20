# RiffStorm · prévia 2.0

Jogo de ritmo e editor de notas para Windows x64, ambos em C++20. Toque guitarra no teclado ou no DualSense, repita um trecho difícil e ajuste as notas no editor. A demo **Asfalto** vem com a mixagem, a guitarra isolada e cinco dificuldades.

**Desenvolvimento em pausa.** Esta é a prévia da campanha da banda Fita Isolante. Para jogar a versão 1.3 ou editar músicas sem a campanha, use a [branch principal](https://github.com/rminzao/RiffStorm/tree/main).

[Manual](docs/LEIA-ME.txt) · [Músicas e editor](docs/BIBLIOTECA.md) · [Arquitetura](docs/arquitetura.md) · [Testes e contribuição](CONTRIBUTING.md) · [Licenças](docs/LICENCAS.md)

![Pista do RiffStorm no Windows](studio/obsidian/RiffStorm/Qualidade/Quadros/Pista.png)

## Como compilar

Use Windows 10 ou 11 de 64 bits, Visual Studio 2022 com **Desenvolvimento para desktop com C++**, Windows SDK e CMake 3.22 ou mais recente. Para baixar só a prévia, use `git clone --branch codex/riffstorm-2 --single-branch https://github.com/rminzao/RiffStorm.git RiffStorm-2` e entre em `RiffStorm-2`. Abra o PowerShell na raiz do projeto.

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

Use **L2, L1, R1, R2 e X** ou **A, S, D, F e G**. A ajuda de ritmo vem ligada e tem recordes separados. No Expert ela aceita até 130 ms de diferença. Se aparecer **ACORDE 1/2**, ainda falta uma cor. O primeiro acerto garante pelo menos 70 ms para completar as outras cores. Se faltar uma, você perde o combo e conserva os pontos das cores acertadas. Em músicas com introdução longa, Triângulo ou P avança para perto do primeiro ataque.

## Campanha e duelo

| Onde entrar | O que esperar | Progresso |
| --- | --- | --- |
| **Carreira → Contagem** | Ensaio ou divulgação, primeiro cachê, captador e show no Bar do Viaduto. A demo usa Asfalto nos dois shows. | O capítulo 1 salva decisões em SQLite. **Triângulo** ou **P** alterna entre três bandas independentes. |
| **Carreira → Ensaiar Betim** | Termine o bar e instale a faixa de Betim. Escolha transporte, amplificador e o rumo da banda depois do duelo. | O capítulo 2 é um ensaio. Ao sair, a banda volta ao fim do capítulo 1. |
| **Jogar → Deixa o três vazio** | **Options** ou **Espaço** inicia o duelo com Jô. **X** ou **Enter** toca a faixa normalmente. | O duelo avulso preserva o caixa e os recordes. |

**Para liberar Betim**, siga a [receita de geração e instalação](tools/charts/BETIM.md) em um destino novo. Ela usa Python 3.12 com NumPy, SciPy e SoundFile. O jogo identifica as pastas `Musicas/Asfalto` e `Musicas/Betim` pelo nome. Para o trecho com Lia, mantenha também `Producao/Betim/baixo.flac`.

A primeira banda usa `Perfil/carreira.sqlite3`. As demais ficam em `Perfil/Banda2` e `Perfil/Banda3`. As pastas `Backups` guardam cópias por banda. Calibração e recordes da lista de músicas ficam no `perfil.json` compartilhado. Veja como recuperar uma partida no [manual](docs/LEIA-ME.txt).

<details>
<summary>Ver caminhos do ensaio, escolhas e finais da prévia</summary>

Em Betim, responda a Jô, dispute a vaga de sábado e toque **Asfalto** para receber o cachê. A bancada mostra as peças que cabem no orçamento. Confira o recibo antes de seguir para a mesa de sinuca e escolher a próxima data.

- **Sete Lagoas** permite simular a bilheteria antes de assinar. A prévia termina na portaria.
- **Divinópolis** coloca a montagem com Jô e a passagem de som com Lia no mesmo horário. Abra o festival com o refrão de Asfalto e siga para o camarim em Sabará.
- **Belo Horizonte** tem duas músicas curtas e a comissão de Dário. Em Sabará, decida se quer ouvir a próxima proposta ou dispensar o empresário.
- **Sabará** retoma decisões da viagem. Se reformou o cabo, você pode emprestá-lo. Se ainda deve a Jô, decida se vai carregar as caixas. A passagem extra com Lia libera seis segundos para ouvir o baixo, a pausa no três e a entrada da guitarra no quatro. F8 alterna a animação da mão.

Recusou todas as datas na mesa de sinuca? Em Contagem, escolha **Ensaiar a fita**. Toque **Asfalto** em cerca de 37 segundos sem solo ou em 1 minuto e 13 segundos com solo. No resultado, **Quadrado** ou **R** repete, **X** ou **Enter** troca a versão e **Círculo** ou **Esc** sai. Depois de concluir uma tomada, **Triângulo** ou **P** abre a etiqueta de Nina. Você pode separar a versão que prefere ou substituí-la depois de tocar outra. A escolha só dura até sair do ensaio. A banda não recebe cachê nem envia a fita para Sabará.

</details>

<details>
<summary>Ver como bloquear e devolver os ataques de Jô</summary>

O instrumental original [Deixa o três vazio](tools/charts/BETIM.md) tem cinco mapas de ensaio. Selecione a faixa em **Jogar** e use **Options** no DualSense ou **Espaço** no teclado para enfrentar Jô em duas rodadas. X ou Enter toca a faixa normalmente. Quando Jô atacar, dá para cortar a inversão. Com carga disponível, aperte **Triângulo** ou **P** perto dos 25 s, depois toque **L2** aos 26 s e **L1** aos 26,5 s. Acertar as duas preserva a carga. Uma falha gasta uma carga e ainda permite bloquear. Mesmo sem reservar, toque a dupla de 26 e 26,5 s. Use **A** e **S** no teclado.

As notas com **escudo** começam aos 27,5 s no Fácil e aos 28 s nos outros níveis. Acertar duas das três bloqueia o ataque. O aro duplo na última indica que ainda dá para devolver. Acerte as três, com um Perfeito na última e uma carga disponível. Se aparecer **Sem bloqueio**, as notas ainda valem pontos.

Nos mapas originais, parta de Tremor e aperte uma vez para a direita para escolher **Desafio de riff**. A chamada mostra quem responde e os quatro comandos. Se for a sua vez, acerte pelo menos três entre 70 e 74 s para recuperar até 4 de desempenho.

Para recuperar desempenho com **Improviso**, parta de Tremor e aperte quatro vezes para a direita. Triângulo ou P entre 56 e 58 segundos gasta uma carga no lugar do ataque. Se Jô não cortar sua frase, toque as quatro notas de 70 a 74 segundos. Três acertos recuperam 6 de desempenho e quatro recuperam 10. O bônus entra ao fim da frase e respeita o limite de 100.

Para selecionar **Roubo de carga**, parta de Tremor e aperte duas vezes para a direita. Confira os dois saldos e confirme com Triângulo ou P entre 56 e 58 segundos. Se Jô devolver a **Palhetada extra**, toque uma vez a nota marcada com **+** no botão indicado. Com **Corda rompida**, acerte as duas primeiras palhetadas do riff para recuperar o timbre da guitarra. Essa opção requer a pista de guitarra separada. A prévia do duelo preserva o caixa da carreira e os recordes.

</details>

## Garagem e bastidores

O [cliente Unity](tools/unity/README.md) é um experimento separado com teclado e Asfalto. A cena padrão abre em silêncio. O argumento `--demo` inicia a música com entrada pelo teclado. O jogo principal em SDL2 reúne a biblioteca, a carreira e o suporte ao DualSense.

O [cofre do projeto](studio/obsidian/RiffStorm/Projeto.md) pode ser lido no GitHub ou aberto como cofre independente no Obsidian. O [roadmap](studio/obsidian/RiffStorm/Roadmap.md) e o [registro de decisões](studio/obsidian/RiffStorm/Decisoes/Registro.md) preservam os planos e as escolhas técnicas da época da pausa.

## Biblioteca e editor

Arraste um MP3, WAV ou FLAC para o editor. Ajuste o tempo com as setas, teste o trecho com **T** e salve com **Ctrl + S**. A separação de guitarra por IA é opcional. O [guia de músicas](docs/BIBLIOTECA.md) cobre a instalação, a edição e a sincronização dos mapas. No editor, **H** marca ligados. Consulte o manual para praticar a técnica no controle.

A compilação copia [Asfalto](assets/Asfalto) se a pasta da demo ainda não existir. [charts](charts) contém mapas para outras gravações. Você precisa fornecer os áudios correspondentes. Antes de trocar de versão, feche os aplicativos e faça uma cópia externa de `Musicas`, `perfil.json` e `Perfil`.

## Por dentro do projeto

- [Jogo](src/game) e [editor](src/editor) são executáveis independentes. Compartilham [dados e tempo](src/core), [áudio](src/audio) e [interface](src/ui). Os dispositivos e gestos ficam em [src/input](src/input).
- [Ritmo](src/rhythm), [carreira](src/career) e [duelos](src/battle) concentram as regras da prévia. A [ponte nativa](src/bridge) expõe o núcleo de ritmo para o cliente experimental.
- A pasta [tools](tools) reúne os utilitários locais. Os [testes](tests) cobrem os cenários automatizados. A [arquitetura](docs/arquitetura.md) descreve os formatos e o processamento de áudio.
- Para validar uma alteração ou montar um pacote em pasta limpa, siga o [guia de contribuição](CONTRIBUTING.md).

## Licença

O código próprio do RiffStorm está sob a [licença MIT](LICENSE). Músicas, mapas, artes, textos criativos, marcas e dependências têm tratamento separado. Confira o [escopo das licenças](docs/LICENCAS.md) antes de redistribuir.
