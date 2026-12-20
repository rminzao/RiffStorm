# Como contribuir com o RiffStorm

O desenvolvimento está em pausa e não há prazo para análise de contribuições. Você pode estudar a implementação, testar uma correção em um fork ou descrever um problema reproduzível.

## Escolha a versão

- [main](https://github.com/rminzao/RiffStorm/tree/main) contém o jogo e o editor 1.3.
- [codex/riffstorm-2](https://github.com/rminzao/RiffStorm/tree/codex/riffstorm-2) contém a prévia da carreira, a ajuda de ritmo e os duelos.

Trabalhe a partir da branch em que o problema aparece. Mantenha as bibliotecas e os perfis separados entre versões. Confira o [mapa dos módulos](docs/arquitetura.md) antes de mudar o comportamento compartilhado entre jogo e editor.

## Reproduza em uma cópia limpa

Instale o Visual Studio 2022 com o conjunto de ferramentas C++ para desktop, Windows SDK e CMake 3.22 ou superior. Use um diretório gravável no Windows x64. Os comandos abaixo partem da raiz do repositório no PowerShell.

```powershell
.\compilar.cmd
if ($LASTEXITCODE -ne 0) { throw 'Falha ao compilar.' }
ctest --test-dir build -C Release --output-on-failure
```

O script usa o gerador `Visual Studio 17 2022` com arquitetura `x64`. Se o CMake apontar para outra cópia do código ou outro gerador, configure um diretório de compilação novo e ajuste o caminho nos comandos seguintes. Faça backup da biblioteca e do perfil antes de remover uma pasta de compilação.

A suíte da prévia inclui testes de ritmo, carreira, restauração de saves, duelo e integração. O CMake procura Python 3.10 ou posterior na configuração. Se o interpretador estiver ausente, parte dos testes fica fora do CTest. Para usar um Python específico, configure antes de compilar.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DPython3_EXECUTABLE=$((Get-Command python).Source)"
```

### Se o teste de migração falhar no Windows

O teste `career.migration` cria bancos descartáveis em pastas aninhadas. Em uma compilação com caminho longo, o processo auxiliar falhou com `Test helper failed`. O mesmo executável passou em um caminho mais curto. Para conferir esse caso, escolha um diretório de build curto e novo, como `E:\rs-build`. Ajuste a unidade conforme sua máquina. O teste cria os próprios dados e dispensa qualquer save pessoal.

```powershell
$build = 'E:\rs-build'
cmake -S . -B $build -G "Visual Studio 17 2022" -A x64
cmake --build $build --config Release --target migration_test
ctest --test-dir $build -C Release -R '^career\.migration$' --output-on-failure
```

Para executar a suíte completa nesse diretório, compile novamente sem `--target migration_test` e execute o CTest sem o filtro `-R`.

### Verificações opcionais

- O comando `python -B tools/studio/vault.py` confere os links e o painel do [cofre](studio/obsidian/RiffStorm/Projeto.md). Se alterar os dados usados pelo painel, execute `python -B tools/studio/vault.py --write` e revise o diff gerado.
- A [receita de Betim](tools/charts/BETIM.md) usa o ambiente de áudio para a síntese e a conferência dos arquivos. A execução dos testes Python com o interpretador básico pode pular os casos que dependem dos módulos de áudio.
- O [cliente de ensaio no Unity](tools/unity/README.md) tem instruções próprias de compilação e validação.

Para incluir os dois testes de áudio no CTest, prepare o ambiente da receita de Betim. Na raiz do projeto, configure o build antes de compilar.

```powershell
$pythonAudio = (Resolve-Path -LiteralPath '.\.venv\Scripts\python.exe').Path
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DRIFF_AUDIO_PYTHON=$pythonAudio"
```

### Validação dos mapas

Para verificar uma biblioteca preparada, passe a pasta que contém `Musicas` ao validador. A demo [Asfalto](assets/Asfalto) inclui cinco mapas. Do Fácil ao Insano, eles têm 85, 153, 212, 279 e 353 notas.

```powershell
.\build\bin\Release\library_test.exe .\build\bin\Release
```

O teste percorre os mapas. Para avaliar timbre, sincronia e resposta física do controle, faça uma partida manual. Use sempre a mesma gravação e anote dificuldade, tempo do trecho e dispositivo de saída.

## Monte um pacote para teste local

Use uma pasta nova a cada instalação. A instalação copia a demo de `assets`, os aplicativos, a arte, os scripts de análise, SDL2 e os avisos das bibliotecas. A licença da raiz precisa ser copiada à parte.

```powershell
$destino = Join-Path $PWD 'dist\RiffStorm'
if (Test-Path -LiteralPath $destino) { throw 'Escolha uma pasta nova para o pacote.' }
cmake --install build --config Release --prefix $destino
if ($LASTEXITCODE -ne 0) { throw 'Falha na instalação.' }
Copy-Item -LiteralPath .\LICENSE -Destination $destino
.\build\bin\Release\library_test.exe $destino
```

Abra o jogo a partir do novo destino e teste a demo. Para redistribuir, confira o [escopo da MIT e os direitos sobre o conteúdo](docs/LICENCAS.md).

## Antes de enviar

- Descreva a versão, os passos para reproduzir, o comportamento esperado e o observado. Para falhas de entrada, indique teclado ou controle, conexão e configurações relevantes.
- Isole a correção e adicione um teste de regressão quando possível. Atualize a documentação junto com mudanças em atalhos, formatos e procedimentos.
- Use a demo ou áudio sintético para reproduzir problemas. Evite anexar gravações de terceiros, bibliotecas pessoais, dados de perfil, saves, backups, caches de modelos, chaves, tokens e binários de compilação.
- Revise `git status --short`, `git diff --cached` e `git diff --cached --check` antes do commit. Inclua somente arquivos que você pode compartilhar e informe a origem e a licença de qualquer nova dependência.
- No pedido de revisão, indique a branch de destino, os testes que passaram e o que ainda depende de equipamento físico.
