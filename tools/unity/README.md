# Ensaio da garagem

O [cliente Unity](../../clients/unity) é uma cena independente para testar a direção de palco, a perspectiva da pista e o núcleo C++ com a faixa autoral **Asfalto**. O executável principal e o editor de mapas continuam separados.

| Modo | O que funciona |
| --- | --- |
| Sem argumentos | Ensaio visual em 3D, sem som, pontuação ou entrada. Funciona mesmo sem os arquivos da demo. |
| `--demo` | Toca Asfalto no difícil. Use **A S D F G**, da esquerda para a direita. Segure a tecla nas notas longas. A música continua após o medidor chegar a zero. |
| `--auto` | Percorre a faixa em silêncio e injeta teclas no núcleo para validar as 212 notas, os acordes e as sustentações. |
| `--capture arquivo.png --time-ms 6200` | Congela a cena no tempo indicado e sai após salvar o quadro. Combine com `--demo` para incluir a pista e o placar da execução automática. A captura não reproduz áudio. |

O ensaio usa cinco teclas amostradas a cada quadro. DualSense, calibração de entrada, carreira, mixagem da guitarra isolada, outras músicas e salvamento ainda ficam fora deste cliente. Os gráficos são originais, com malhas procedurais e poses ligadas à batida. A coreografia não simula a digitação real de cada acorde.

O iniciador Tocar-Asfalto.cmd desta pasta pode ser copiado ao lado do player. Ele define a pasta de execução e inicia --demo. O log fica na pasta Logs do próprio player.

## Compilar

Use o Unity **6000.3.29f1** com Windows Build Support (Mono) e uma licença ativa. O manifesto fixa URP 17.3.0. Configure as pastas de trabalho, de cache e de logs do editor no disco de desenvolvimento antes de rodar o lote.

[StageBuild.Windows](../../clients/unity/Assets/RiffStorm/Editor/StageBuild.cs) prepara os ativos gerados de URP, salva a cena `Assets/Generated/Garagem.unity` e produz `RiffStormStage.exe` para Windows x64, Direct3D 11, em janela de 1280 × 720. O menu **RiffStorm → Preparar garagem** regenera a cena no editor. Altere as classes em `Assets/RiffStorm` para preservar as mudanças na próxima geração. A cena e os caches ficam fora do Git.

Comandos de referência em PowerShell a partir da raiz do repositório, com o ambiente do editor já preparado. `RIFFSTORM_STAGE_OUT` recebe uma pasta. O destino padrão fica em `build/stage` ao lado do repositório.

```powershell
$root = (Get-Location).Path
$base = Split-Path -Parent $root
$editor = 'D:\Unity\Editors\6000.3.29f1\Editor\Unity.exe'
$work = Join-Path $base 'work'
$env:TEMP = Join-Path $work 'tmp'
$env:TMP = $env:TEMP
$env:RIFFSTORM_STAGE_OUT = Join-Path $base 'build\stage'
[IO.Directory]::CreateDirectory($env:TEMP) | Out-Null
& $editor -batchmode -nographics -quit -projectPath "$root\clients\unity" -executeMethod RiffStorm.Editor.StageBuild.Windows -logFile "$work\stage-build.log" | Out-Host
if ($LASTEXITCODE -ne 0) { throw "Consulte $work\stage-build.log" }
```

Para a demo, coloque estes três arquivos junto ao executável após compilar.

- `RiffRhythm.dll` compilada pelo projeto CMake em Release x64. A comunicação usa a [interface C](../../src/bridge/riff.cpp) com a convenção `cdecl`.
- `dificil.json` copiado de [assets/Asfalto](../../assets/Asfalto).
- `Asfalto.wav` convertido do arquivo autoral `musica.flac` para PCM RIFF estéreo de 16 bits, 44.100 Hz. O leitor de teste aceita até três minutos de áudio e carrega a faixa toda em memória.

```powershell
$out = $env:RIFFSTORM_STAGE_OUT
Copy-Item -LiteralPath "$base\build\win\bin\Release\RiffRhythm.dll" -Destination $out
Copy-Item -LiteralPath "$root\assets\Asfalto\dificil.json" -Destination $out
ffmpeg -nostdin -n -i "$root\assets\Asfalto\musica.flac" -ac 2 -ar 44100 -c:a pcm_s16le "$out\Asfalto.wav"
```

## Validar

Use o [validador do ensaio](Validate-Stage.ps1) no PowerShell 7.2 ou posterior para Windows. Ele requer caminhos absolutos em E: ou D: e recusa redirecionamentos de pasta. A versão do player deve incluir a opção `--auto` silenciosa de [AsfaltoSource](../../clients/unity/Assets/RiffStorm/Bridge/AsfaltoSource.cs). Cada execução abre só o player em janela oculta, sem abrir o editor, e imprime uma pasta de evidências exclusiva em `WorkRoot`.

```powershell
$stage = 'E:\Projetos\Games\RiffStorm\play\Palco-Unity'
$work = 'E:\Projetos\Games\RiffStorm\work'
.\tools\unity\Validate-Stage.ps1 -StageRoot $stage -WorkRoot $work -Mode All
```

| Modo | Verificação |
| --- | --- |
| `Capture` | Executa `--demo --capture` congelado aos 6.200 ms, sem tocar som. Confere `frame.log`, três ou mais quadros da câmera e `palco.png` em 1280 × 720. A luminosidade é recalculada no arquivo e deve corresponder ao contador `lit` do player. |
| `Auto` | Executa `--auto` com a fonte silenciada. Exige posição de áudio positiva, 212 acertos de 212, combo 212 e 96.200 pontos em `auto.log`. |
| `All` | Roda a captura e depois a reprodução automática na mesma pasta de evidências. |
| `VerifyLogs` | Lê os dois logs e o PNG sem executar o jogo. Passe em `-WorkRoot` a pasta de evidências impressa por uma execução `All`. |

O limite padrão é de 150 segundos por processo. Ajuste com `-TimeoutSeconds`. Se o tempo se esgotar, o validador encerra apenas o player que iniciou. Um código de saída diferente de zero, uma exceção no log, eventos ausentes, fora de ordem ou duplicados reprovam a rodada.

A captura registra `STAGE_CAPTURE_OK 6200 ms 1280x720`. Confira se a pista tem cinco alvos alinhados com as letras, se os personagens estão visíveis e se os materiais carregaram. O teste completo deve produzir estas mensagens com a demo vigente.

```text
STAGE_NATIVE_OK notes=212 rate=44100
STAGE_AUDIO_OK position=... rate=44100 frames=... channels=2
STAGE_END hits=212/212 combo=212 score=96200
```

O segundo registro comprova avanço nas amostras de reprodução. Para avaliar o volume e a saída física, execute o modo jogável `--demo`. A opção `--auto` silencia apenas a fonte da demo, sem alterar o volume do sistema. Verifique também o código de saída. O valor 3 indica uma exceção de execução, incluindo arquivo ausente e áudio parado por dez segundos. O valor 7 indica falha do teste automático. A versão atual verifica combo completo e pontuação positiva. Compare o valor exato do log antes de aceitar mudanças de regra.

## Relógio e responsabilidades

[GarageStage.Bind](../../clients/unity/Assets/RiffStorm/Stage/GarageStage.cs) aceita um [IStageSource](../../clients/unity/Assets/RiffStorm/Stage/StageFrame.cs) fornecido pelo jogo antes de `Start`. Cada quadro contém o tempo calibrado em milissegundos, a posição musical em batidas, a intensidade e os sinais de poder e solo. O hospedeiro gerencia o ciclo de vida da fonte. A câmera e os músicos usam esse retrato e a pista é projetada diretamente no espaço da tela. O tempo local de cena só dirige o ensaio visual sem integração.

[AsfaltoSource](../../clients/unity/Assets/RiffStorm/Bridge/AsfaltoSource.cs) deriva o instante de `AudioSource.timeSamples` e usa o andamento fixo da demo de 144 BPM. O teste automático preenche intervalos com passos de até 8 ms para conservar transições de teclas quando a renderização oscila. [NativeSession](../../clients/unity/Assets/RiffStorm/Bridge/NativeSession.cs) encaminha as teclas e lê resultados do C++ para exibição. Todas as decisões de acerto ficam no núcleo nativo.
