# RiffStorm · 2.0 em desenvolvimento

Jogo de ritmo local em C++20 e editor de notas separado para Windows x64. A demo autoral **Asfalto** inclui áudio, guitarra isolada e cinco níveis. O controle DualSense é opcional.

## Primeira partida

**Jogar** abre a seleção de música e dificuldade. **Carreira** começa em Contagem, na garagem da Nina. Escolha entre ensaiar e divulgar o show. O caixa, a reputação, o entrosamento e o captador mudam o segundo show. O primeiro capítulo fica salvo depois do Bar do Viaduto. Use **Triângulo** ou **P** na carreira para alternar entre três bandas com cópias independentes. A primeira mantém o banco local `Perfil/carreira.sqlite3`.

Use **L2, L1, R1, R2 e X** ou **A, S, D, F e G**. A ajuda de ritmo vem ligada e tem recordes separados. No Expert ela aceita até 130 ms de diferença. Em um acorde, o primeiro acerto garante pelo menos 70 ms para completar as outras cores. Se faltar uma, você perde o combo e conserva os pontos das cores acertadas. Em músicas com introdução longa, Triângulo ou P avança para perto do primeiro ataque.

Com **Asfalto** e **Deixa o três vazio** instaladas, abra uma banda que concluiu o bar e escolha **Ensaiar Betim**. Defina o transporte e o amplificador, responda a Jô e dispute a vaga de sábado. Depois toque **Asfalto** para receber o cachê. Na bancada de Jô, veja quais peças a banda pode pagar. Volte ao recibo para conferir o que havia na chegada, o cachê e o gasto com peças. Na mesa de sinuca, confira o contrato, recuse uma proposta ou assine a data. O custo da viagem aparece antes de confirmar a saída. Em Sete Lagoas, você pode simular a bilheteria antes de assinar. Em Divinópolis, decida se vai ajudar Jô na montagem ou passar o som com Lia quando os dois compromissos caírem no mesmo horário. Em BH, faça duas músicas curtas e confira a comissão de Dário. Em Divinópolis, abra o festival com o refrão de Asfalto. Depois do acerto, siga para o camarim em Sabará. Se ainda dever a Jô, você decide se vai carregar as caixas. Sete Lagoas termina na portaria. As decisões do capítulo 2 duram só até o fim do ensaio. Ao sair, a banda permanece no fim do capítulo 1.

Em Sabará, abra o resumo da viagem. Depois de BH, escolha **Falar com Dário**. Você pode ouvir a proposta para a próxima casa ou dispensar o empresário. A comissão ficou em BH. Se reformou o cabo de guitarra, escolha **Falar com a outra banda**. Você decide se vai emprestar o cabo e pode conferir a fita vermelha com Nina quando ele voltar. Se fez a passagem extra em Divinópolis, **Ouvir a passagem com Lia** relembra o baixo, a pausa no três e a entrada da guitarra no quatro. Acompanhe a mão nas cordas ou use F8 para deixá-la parada. São seis segundos sem pontuação. A opção depende da mixagem original de Betim e da pista local em `Producao/Betim/baixo.flac`.

Recusou todas as datas na mesa de sinuca? Em Contagem, escolha **Ensaiar a fita**. Toque **Asfalto** em cerca de 37 segundos sem solo ou em 1 minuto e 13 segundos com solo. No resultado, **Quadrado** ou **R** repete, **X** ou **Enter** troca a versão e **Círculo** ou **Esc** sai. É um ensaio local. A banda não recebe cachê nem envia a fita para Sabará.

O instrumental original [Deixa o três vazio](tools/charts/BETIM.md) tem cinco mapas de ensaio. Selecione a faixa em **Jogar** e use **Options** no DualSense ou **Espaço** no teclado para enfrentar Jô em duas rodadas. X ou Enter toca a faixa normalmente. Quando Jô atacar, dá para cortar a inversão. Com carga disponível, aperte **Triângulo** ou **P** perto dos 25 s, depois toque **L2** aos 26 s e **L1** aos 26,5 s. Acertar as duas preserva a carga. Uma falha gasta uma carga e ainda permite bloquear. Mesmo sem reservar, toque a dupla de 26 e 26,5 s. Use **A** e **S** no teclado.

As notas com **escudo** começam aos 27,5 s no Fácil e aos 28 s nos outros níveis. Acertar duas das três bloqueia o ataque. O aro duplo na última indica que ainda dá para devolver. Acerte as três, com um Perfeito na última e uma carga disponível. Se aparecer **Sem bloqueio**, as notas ainda valem pontos.

Nos mapas originais, parta de Tremor e aperte uma vez para a direita para escolher **Desafio de riff**. A chamada mostra quem responde e os quatro comandos. Se for a sua vez, acerte pelo menos três entre 70 e 74 s para recuperar até 4 de desempenho.

Para recuperar desempenho com **Improviso**, parta de Tremor e aperte quatro vezes para a direita. Triângulo ou P entre 56 e 58 segundos gasta uma carga no lugar do ataque. Se Jô não cortar sua frase, toque as quatro notas de 70 a 74 segundos. Três acertos recuperam 6 de desempenho e quatro recuperam 10. O bônus entra ao fim da frase e respeita o limite de 100.

Para selecionar **Roubo de carga**, parta de Tremor e aperte duas vezes para a direita. Confira os dois saldos e confirme com Triângulo ou P entre 56 e 58 segundos. Se Jô devolver a **Palhetada extra**, toque uma vez a nota marcada com **+** no botão indicado. Com **Corda rompida**, acerte as duas primeiras palhetadas do riff para recuperar o timbre da guitarra. Essa opção requer a pista de guitarra separada. A prévia do duelo preserva o caixa da carreira e os recordes.

A [garagem 3D no Unity](tools/unity/README.md) é um cliente experimental com Asfalto, teclado e o mesmo núcleo C++ de ritmo. O aplicativo principal em SDL2 continua responsável pelo DualSense, carreira e biblioteca. O [cofre de produção](studio/obsidian/RiffStorm/Projeto.md) organiza [roteiro, frentes de trabalho](studio/obsidian/RiffStorm/Roadmap.md) e [decisões](studio/obsidian/RiffStorm/Decisoes/Registro.md).

![RiffStorm no Windows](studio/obsidian/RiffStorm/Qualidade/Quadros/Pista.png)

## Como compilar

Instale o Visual Studio 2022 com Desenvolvimento para desktop com C++ e CMake 3.22 ou superior. Execute `compilar.cmd` na raiz. Abra `build/bin/Release/RiffStorm.exe` ou `RiffStormEditor.exe`. O procedimento não sobrescreve alterações da demo em builds existentes.

Para rodar os testes com áudio simulado em diretórios isolados, execute `ctest --test-dir build -C Release --output-on-failure`.

## Organização

- [src/game](src/game) coordena a partida. [src/rhythm](src/rhythm) julga as notas, [src/bridge](src/bridge) expõe a DLL para o palco e [src/career](src/career) registra as decisões em SQLite. [src/editor](src/editor) contém o editor e a importação.
- [src/core](src/core), [src/audio](src/audio) e [src/ui](src/ui) dão suporte aos dois executáveis.
- [assets](assets) guarda arte própria e demo. [charts](charts) guarda apenas os mapas das outras gravações. O usuário fornece os áudios.
- [tools](tools) contém utilitários locais. [tests](tests) contém os testes automatizados.
- [third_party](third_party) inclui SDL2 para Windows x64, miniaudio e nlohmann/json com as respectivas licenças.

Veja o [manual](docs/LEIA-ME.txt). O jogo procura a biblioteca em `Musicas` ao lado do executável. Não versione gravações pessoais, capas, perfis, modelos treinados ou pacotes compilados.

## Áudio e controle

- Guitarra isolada, alavanca, falha seletiva e plateia reativa. No editor, use **G** para ouvir a guitarra.
- Ligados opcionais em Thunderstruck a partir do Normal. A seta para cima pede manter a cor anterior e somar a próxima. Na volta, solte o botão mais alto no pulso. **H** no editor marca a nota selecionada. **T** testa a sequência.
- Em **Configurações → DualSense**, ajuste inclinação, iluminação, gatilhos, resposta tátil USB, pulso e modo Showman. Microfone opcional, desligado por padrão. [Detalhes e limites](docs/LEIA-ME.txt).
- [Análise local e arquitetura](docs/arquitetura.md). Para importar com IA, execute `IA/Instalar.cmd` ao lado do jogo com o uv instalado. A primeira instalação baixa as dependências e os pesos. Com a IA instalada, arraste uma música até o editor.

## Pacote para outra máquina

Em uma pasta de destino nova, execute `cmake --install build --config Release --prefix dist/RiffStorm`. O pacote contém os dois aplicativos, a demo, a arte, licenças e os scripts de análise. A instalação não usa o perfil nem as gravações da pasta de desenvolvimento.
