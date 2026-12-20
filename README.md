# RiffStorm

Jogo de ritmo local em C++20 e editor de notas separado para Windows x64. A demo autoral **Asfalto** inclui áudio, guitarra isolada e cinco níveis. O controle DualSense é opcional.

## Como compilar

Instale o Visual Studio 2022 com Desenvolvimento para desktop com C++ e CMake 3.22 ou superior. Execute `compilar.cmd` na raiz. Abra `build/bin/Release/RiffStorm.exe` ou `RiffStormEditor.exe`. O procedimento não sobrescreve alterações da demo em builds existentes.

Para rodar os testes com áudio simulado em diretórios isolados, execute `ctest --test-dir build -C Release --output-on-failure`.

## Organização

- [src/game](src/game) reúne o menu, a pista e as regras de partida. [src/editor](src/editor) contém o editor e a importação.
- [src/core](src/core), [src/audio](src/audio) e [src/ui](src/ui) dão suporte aos dois executáveis.
- [assets](assets) guarda arte própria e demo. [charts](charts) guarda apenas os mapas das outras gravações. O usuário fornece os áudios.
- [tools](tools) contém utilitários locais. [tests](tests) contém os testes automatizados.
- [third_party](third_party) inclui SDL2 para Windows x64, miniaudio e nlohmann/json com as respectivas licenças.

Veja o [manual](docs/LEIA-ME.txt). O jogo procura a biblioteca em `Musicas` ao lado do executável. Não versione gravações pessoais, capas, perfis, modelos treinados ou pacotes compilados.
