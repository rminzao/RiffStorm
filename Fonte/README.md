# RiffStorm para Windows x64

Extraia o pacote de fontes preservando as pastas irmãs Fonte e RiffStorm.
O jogo já vem compilado. Para reconstruir, feche os dois programas e execute
compilar.cmd com o Visual Studio 2022 e a carga Desenvolvimento para desktop
com C++ instalados. O script usa MSVC x64, C++20 e o runtime estático.
Os recursos, a DLL e a demo ficam na pasta RiffStorm.

## Estrutura

- src/base.h contém o leitor dos mapas e o transporte em quadros estéreo a 44,1 kHz.
- src/audio.cpp decodifica os arquivos para float com miniaudio.
- src/ui.h reúne o renderizador SDL, as fontes do Windows e a leitura de controles.
- src/partida.h concentra a projeção da pista e as regras compartilhadas com o editor.
- src/palco.h desenha a banda por camadas a partir do relógio da faixa e
  dos últimos 100 ms de áudio. Os três atlas de 1774 × 887 têm quatro
  colunas e duas linhas. A sequência de poses dura quatro compassos.
  F8 alterna a animação e a ilustração original durante a sessão.
- src/jogo.cpp controla os menus, as partidas e o perfil.
- src/editor.cpp controla a linha do tempo, a edição e os testes de trecho.
- src/importar.h detecta ataques em cinco bandas e gera os mapas iniciais.
- asfalto.py é o gerador opcional da música. Use Python 3, NumPy e FFmpeg
  em uma pasta vazia para sintetizar uma nova cópia. A execução recria os
  arquivos de áudio e os cinco mapas no diretório atual.
- mapas.py cria os cinco mapas das duas faixas desta edição. Em uma cópia de
  trabalho, execute `python mapas.py Asfalto ../RiffStorm/Musicas/Asfalto`
  ou `python mapas.py Pitty ../RiffStorm/Musicas/Pitty` a partir da pasta Fonte.
  O script substitui os mapas. A análise da Pitty requer NumPy, FFmpeg e a
  gravação em FLAC desta edição.

## Formato local

Cada pasta em Musicas contém faixa.json com titulo, artista, audio e,
opcionalmente, bpm. O áudio é um nome de arquivo dentro da pasta.
O BPM controla as marcas visuais. As músicas importadas usam 120 como
referência visual caso não haja um BPM definido. A sincronização das
notas depende somente do tempo absoluto.

facil.json, medio.json, dificil.json, especialista.json e insano.json contêm listas de
triplas [início em ms, coluna de 0 a 4, duração em ms]. Duração zero
indica toque simples. Acordes usam o mesmo instante em colunas diferentes.
Normal e Expert usam os nomes de arquivo antigos para manter a compatibilidade.
Sem insano.json, o jogo deriva o quinto nível do Expert em memória e o editor
pode salvá-lo. Os arquivos já existentes recebem uma cópia .bak ao salvar.

## Validação

Rode os comandos abaixo em uma cópia descartável e limpa da pasta RiffStorm
com Asfalto e Pitty. Os testes geram capturas BMP, relatórios e uma
segunda pasta de música no teste do editor.

~~~powershell
Start-Process .\RiffStorm.exe -ArgumentList '--teste' -Wait -WindowStyle Hidden
Start-Process .\RiffStormEditor.exe -ArgumentList '--teste' -Wait -WindowStyle Hidden
~~~

O modo padrão de teste usa áudio simulado e renderização por software.
Acrescente --diagnostico depois de --teste para abrir os drivers do Windows
com volume de teste em zero. O teste de controle utiliza um dispositivo
virtual SDL, mesmo com os drivers reais. Veja teste-jogo.txt e teste-editor.txt.

## Dependências incluídas

SDL 2.32.8, miniaudio 0.11.22 e nlohmann/json 3.11.3. As licenças estão
na pasta RiffStorm. A interface usa Impact e Segoe UI do Windows.
