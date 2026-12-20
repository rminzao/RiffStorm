# Contratos da equipe

[[Projeto]] · [[Roadmap]] · [[Qualidade/Evidencias]]

Fichas específicas de [[Equipe/Roteiro]], [[Equipe/Arte]] e [[Equipe/Vistoria]].

## Como iniciar uma tarefa

Identifique a tarefa e o commit de partida. Consulte os testes e as decisões vigentes. Declare os caminhos editáveis, os insumos imutáveis, uma entrada que falha, o resultado esperado e o custo de repetir o processo. O responsável compara as evidências anteriores com o código atual. Se só mudou o texto, não há motivo para renderizar uma cena.

| Frente | Arquivos sob responsabilidade | Entrada e resultado verificável |
| --- | --- | --- |
| Ritmo | src/rhythm, tests/rhythm.cpp | Reproduzir toques de 2 e 3 ms a 24, 30, 60, 120, 144 e 240 FPS. Esperar 470 pontos e seis acertos no cenário de referência. |
| Integração e controle | src/input, src/bridge, src/game | Acorde de duas cores na mesma janela, toque completo entre dois quadros e perda de foco. Testar um evento por transição e nenhuma tecla fantasma na retomada. |
| Arranjos | tools/analysis, tools/charts, charts, tests/analysis | Reutilizar os stems do disco local. Medir solo, repetições e saltos por nível. Comparar o riff de Sunshine em 146856–147485 ms. Preservar três, quatro, cinco, cinco e cinco cores. |
| Áudio | src/audio e Sound em src/core/base.h | Seno de 440 Hz com base separada. Comprovar recuperação no acerto, transição de ganho, ausência de NaN e identidade sem guitarra isolada. |
| Palco e câmera | clients/unity, tools/unity | Unity 6000.3.29f1, URP, D3D11, Asfalto Difícil estéreo 44100 Hz e DLL x64. Aprovar quadro de 6200 ms em 1280 × 720. Depois executar a música inteira e comparar 212 acertos, combo 212 e 96200 pontos. |
| Interface | src/ui e telas do jogo | Conferir em 1600 × 900 o centro dos cinco alvos no mesmo y da calibração. Validar teclado, mouse e controle virtual. O texto de acerto fica fora da pista. |
| Roteiro | Design/Garagem e falas da carreira | Escrever português brasileiro para personagens originais. Informar local, horário, ponto de vista, fala, escolha, estado antes e depois e a consequência recuperada no show seguinte. |
| Dados e economia | src/career, tests/career.cpp | Salvar depois de cada decisão. Abrir duas conexões, repetir o resultado, simular falha e reabrir. Nunca duplicar dinheiro, compra ou vitória. |
| Vistoria | tests e Qualidade/Evidencias | Repetir o caso mínimo em Release. Em integração rodar a suíte e o catálogo local. Informar o comando, a saída e se houve teste com equipamento real. |
| Direção e publicação | CMake, studio, empacotamento e Git | Conferir o diff por área, separar commits, impedir entrada de perfil, banco, modelos, chaves e faixas pessoais. Verificar o hash remoto na branch da 2.0. |

## Arte e vídeo

Cada pedido identifica cena, personagem, figurino, geometria, pose, lente, horário da música, duração, resolução e uso final. Manter continuidade de lado da guitarra, posições no palco, direção da luz e roupa. Para a garagem, fixar o amplificador usado, fios no chão, concreto aparente, luz quente de oficina e recorte frio da rua. A guitarra precisa aparecer no enquadramento sem cobrir as cordas da pista. Usar personagens criados para a banda.

Guardar referência do insumo, versão do modelo, parâmetros, semente quando disponível e motivo da alteração. Primeiro validar silhueta, leitura das mãos e enquadramento em um único quadro. Só animar após essa inspeção. Uma reprovação indica o defeito, o instante e a menor mudança para corrigi-lo. Um novo vídeo exige outra tomada ou movimento realmente diferente. Não enviar perfil, música pessoal, chave ou arquivo privado para serviços externos.

## Passagem de trabalho

Entregar arquivos exatos, teste executado, medição antes e depois e pendências observáveis. Reaproveitar evidência somente se entradas, parâmetros, dependências e código do teste não mudaram. Em alterações no motor compartilhado, executar os dois consumidores antes da publicação. Encerrar processos próprios e remover apenas os temporários gerados pela tarefa.

## Como manter a fila andando

Planejar pelo menos dois recortes independentes por agente antes de iniciar o primeiro. Reservar arquivos por pessoa, nomear o responsável pela integração e combinar um caso de teste com valor esperado. Quando uma decisão bloquear um recorte, enviar o motivo e assumir o próximo que estiver livre. Se a reserva acabar, pedir reposição ao coordenador no próprio relatório.

1. Ao concluir um recorte, enviar uma mensagem imediata ao coordenador com a tarefa, o ponto de partida, os caminhos modificados, o resultado do teste, as limitações e o próximo trabalho assumido. Não esperar os outros agentes.
2. Enquanto o especialista executa o segundo recorte, o coordenador recebe a mensagem, revisa o primeiro, combina retornos específicos e repõe a fila com uma tarefa sem conflito. Uma aprovação pede evidência observável.
3. Ao mudar uma interface compartilhada, enviar o contrato assim que definido. Os consumidores podem avançar em paralelo. Só o integrador altera o arquivo de build, instala binários no diretório do jogador e publica commits.
4. Quando sobrar apenas uma tarefa indivisível, destinar os demais à revisão independente, aos casos de regressão ou ao próximo item autorizado. Não gerar uma nova cena ou repetir uma separação de áudio para ocupar uma vaga.
5. A verificação programada detecta uma interrupção. O avanço normal ocorre por mensagem de entrega. Nenhum segundo coordenador deve duplicar reservas ou disputar o repositório.

### Ordem de reposição

| Frente | Primeiro recorte | Próxima entrega independente | Reposição |
| --- | --- | --- | --- |
| Música | Conferir os cinco mapas de Deixa o três vazio e as duas rodadas de ensaio | Relacionar cada um dos ataques a uma palhetada na guitarra isolada | Preparar a terceira e quarta rodadas e uma coda em grade de teste, sem refazer o áudio até aprovar os tempos |
| Núcleo | Reconstituir os quatro eventos antigos em memória | Conferir o saldo e os marcos por leitura de um único snapshot | Ensaiar a importação v2 em diretório temporário, repetir e confirmar que o original ficou intacto |
| Palco e vistoria | Julgar as frases de Betim pelo horário do ataque | Simular Jô com entradas reproduzíveis nas cinco dificuldades | Conferir a inversão e a defesa com o botão anterior ainda pressionado, a câmera estática e a pausa |
| Integração | Unir grade de composição e leitor nativo em battle.maps | Validar o instrumental, os controles e as gravações antes da instalação | Conectar o duelo à pista. Separar placar, pausa, saída e revanche da partida comum |

### Como retomar uma entrega

Consultar o último relatório da frente e os arquivos modificados antes de alocar o trabalho. Uma tarefa encerrada libera o próximo trecho imediatamente. Se o agente já encerrou a execução, reativá-lo com o contrato seguinte. Se o trecho depender da integração de outro, usar o caso de teste ou a revisão independente da coluna seguinte. Só o coordenador decide quando escrever no diretório de jogo e quais arquivos publicar.

- Música entrega o intervalo da frase, a contagem de ataques completos, o desvio até o início do sinal e os limites do que conseguiu medir. A comparação da defesa inclui as duas rodadas nos cinco níveis.
- Núcleo entrega o identificador do teste, o estado inicial e final e uma gravação interrompida ou repetida. O custo da perua só pode sair uma vez.
- Palco informa o instante exato, o nível, a semente e o estado visível esperado. A entrada tardia de 60 ms precisa continuar válida antes do fechamento da defesa.
- Integração confere as dependências no CMake, o teste isolado, a suíte de Release, a pasta local, o cofre e o hash remoto. Se um dado mudar, reabrir só a parte afetada.

A ordem muda com resultados, dependências e bloqueios. Registre entregas em [[Qualidade/Evidencias]] e decisões em [[Decisoes/Registro]]. Para saber se um item já terminou, consulte [[Roadmap]].
