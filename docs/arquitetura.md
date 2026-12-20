# Arquitetura do RiffStorm

## Execução

O CMake cria o jogo e o editor Win64 independentes, além da biblioteca RiffRhythm para o palco experimental. Cada aplicativo mantém seu próprio estado de SDL e áudio. A biblioteca estática `riff_audio` compila o decodificador miniaudio uma vez. O alvo de interface `riff_core` reúne dependências, caminhos de cabeçalhos e bibliotecas do Windows. Os cabeçalhos de apresentação que contêm estado global são incluídos uma vez em cada executável.

| Módulo | Responsabilidade |
|---|---|
| src/core | Biblioteca de músicas e transporte com relógio de amostras |
| src/rhythm | Regras de dificuldade, janelas de acerto, acordes, sustentações e combo em C++ sem SDL |
| src/bridge | Interface C para consumidores do núcleo em outros ambientes |
| src/career | Estados de carreira, regras de economia e persistência SQLite por evento |
| clients/unity | Cena 3D e ensaio Windows x64 com Asfalto |
| studio/obsidian/RiffStorm | Cofre de produção, decisões, responsáveis, entregas e evidências |
| src/audio | Decodificação e mistura da guitarra durante a reprodução |
| src/game | Navegação, partida, treinamento, carreira e integração com o controle |
| src/editor | Edição temporal, prévia, análise rápida e execução do analisador local |
| src/ui | SDL, desenho, palco e partículas sincronizadas pelo relógio da música |
| src/input | Fila de eventos com relógio da música, sensores, gestos, luzes, gatilhos e dispositivos de áudio do DualSense |
| tools/analysis | Separação e detecção de notas fora do processo do jogo |
| tools/charts | Geração da demo, arranjos por faixa e preservação do tempo de solos manuais |
| tools/downloader | Utilitário independente para fontes autorizadas, sem dependência do jogo |

## Dados da carreira

O banco local Perfil/carreira.sqlite3 abre por uma ligação ao winsqlite3.dll do sistema. A versão 1 mantém um evento por escolha, compra e show. O estado é recomposto pelas regras históricas em cada gravação. A transação de escrita relê o estado antes de inserir o evento. O JSON de perfil continua responsável pela calibração e pelos recordes com ou sem assistência.

O [registro da produção](../studio/obsidian/RiffStorm/Decisoes/Registro.md) documenta as razões das mudanças. A [integração do palco](../tools/unity/README.md) explica como usar a mesma DLL no Unity.

## Biblioteca

Cada subpasta de `Musicas` contém `faixa.json` com título (`titulo`), artista (`artista`), nome de arquivo local (`audio`) e, opcionalmente, `bpm`. As notas usam milissegundos absolutos. O BPM governa a animação e a grade visual. As colunas de 0 a 4 correspondem a L2, L1, R1, R2 e X.

Os nomes de arquivo são `facil.json`, `medio.json`, `dificil.json`, `especialista.json` e `insano.json`. Cada nota tem três inteiros obrigatórios `[início, coluna, duração]` e pode ter um quarto inteiro para a técnica de ligado. Duração zero representa um toque. Notas no mesmo instante formam um acorde. Os níveis permitem 3, 4, 5, 5 e 5 botões distintos.

Os mapas em `charts` usam o tempo das gravações específicas fornecidas pelo jogador. Para reaproveitá-los em outra máquina, processe a mesma edição do áudio, confira a sincronização e copie as pastas dos mapas para uma biblioteca nova. Preserve as edições manuais. O arquivo `guitarra.flac` precisa começar na mesma amostra e ter a mesma duração da mixagem estéreo `musica.flac`.

## Análise local

O instalador usa [uv](https://docs.astral.sh/uv/), Python 3.12, PyTorch e [Demucs](https://github.com/facebookresearch/demucs). A primeira preparação baixa o modelo de seis fontes e confere o SHA-256 antes de carregar os pesos. O processador usa CUDA quando possível e recorre à CPU em caso de memória de vídeo insuficiente. A importação rápida sem IA permanece disponível.

1. O editor passa o caminho do áudio ao processo Python em uma pasta de trabalho exclusiva. A janela permanece responsiva. Esc cancela a tarefa.
2. A separação usa janelas com contexto nas bordas e grava mixagem e guitarra sincronizadas a 44,1 kHz. As demais fontes são descartadas.
3. O analisador mede ataques, altura local, acordes prováveis e duração. Os níveis adicionam ataques mantendo os tempos já selecionados. Os intervalos em `solos` dos mapas preparados são pares de milissegundos que priorizam uma nota por vez. Thunderstruck tem uma introdução ajustada para a gravação usada.
4. O manifesto é gravado por último. O editor move a pasta concluída para a biblioteca, sem sobrescrever importações anteriores. O jogador pode ouvir e revisar as notas no editor.

O sinal original permanece inalterado fora dos efeitos. Durante um erro, o jogo subtrai suavemente a estimativa da guitarra. Na alavanca, duas janelas de leitura sobrepostas modificam a afinação apenas da pista isolada. A qualidade depende da separação.

## Testes e plataforma

O CTest usa diretórios isolados nos testes de interface, exercita sessões completas e verifica movimento, acordes, tempo, mistura e canais hápticos. Para avaliar uma biblioteca já preparada, execute `build/bin/Release/library_test.exe "E:\Jogos\RiffStorm"`. O argumento é a pasta que contém `Musicas`. O teste valida a jogabilidade, sem aferir fidelidade por ouvido.

Os gestos usam acelerômetro e giroscópio da SDL2. Os relatórios específicos para controle Sony PS5 seguem os formatos do [driver SDL2](https://github.com/libsdl-org/SDL/blob/SDL2/src/joystick/hidapi/SDL_hidapi_ps5.c) e do [exemplo da SDL](https://github.com/libsdl-org/SDL/blob/SDL2/test/testgamecontroller.c). A saída tátil USB é experimental e exige quatro canais. Os dois canais dianteiros ficam silenciosos nesse fluxo. O microfone é opcional e usa somente a amplitude local, sem armazenamento.

## Compatibilidade dos mapas e das carreiras

O quarto inteiro opcional de cada nota registra toque comum (0, também implícito), hammer-on (1) ou pull-off (2). Carregamento e editor validam a sequência em src/rhythm/legato.h. A ponte C do palco mantém três campos. O ensaio em SDL inclui o ataque que inicia a frase mesmo se o recorte começar na volta.

O diretório Perfil contém a primeira vaga. Banda2 e Banda3 são subdiretórios independentes, cada um com carreira.sqlite3 e Backups. O índice em carreiraAtiva seleciona a banda. Slots valida cada marco pela versão e identidade do banco, integridade e reprodução dos eventos. A prévia só lê o banco. A restauração exige destino ausente e confirmação. O banco existente, mesmo ilegível, permanece intocado. Uma cópia local não protege contra a perda do disco.

Um show em andamento usa Store(path, before). SQLite abre o banco existente sem permissão de criação e compara o estado dentro da transação de escrita. Se uma confirmação se perder, repetir o mesmo resultado apenas devolve o estado já salvo. Uma falha na cópia posterior avisa sem reverter o cachê. Se a gravação do resultado falhar, a tela oferece nova tentativa e permite confirmar a saída sem o pagamento pendente.
