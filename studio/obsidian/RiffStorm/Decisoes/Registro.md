# Registro de decisões

[[Projeto]] · [[Roadmap]] · [[Qualidade/Evidencias]]

Uma decisão nova recebe número, data, motivo, consequência e evidência. Quando o rumo mudar, acrescentar outra entrada que cite a anterior. O índice é produzido por tools/studio/vault.py. As notas de um produto nunca apontam para o cofre de outro.

## D001 · Núcleo de ritmo em C++20
2026-12-20 · Mantida

O jogo e o editor já funcionavam em C++ e SDL2. A simulação precisa receber eventos em tempo musical independentemente dos quadros da cena. Extraímos a sessão para src/rhythm. O palco usa uma interface C em uma DLL x64. Não há duas regras de acerto para manter. Reavaliar o cliente quando a mesma partida puder ser medida com latência real em ambas as telas.

## D002 · Duas faixas de pontuação
2026-12-20 · Mantida

Um toque musicalmente aceitável podia se perder e uma combinação incompleta punia cada cor. A ajuda amplia a janela em 45 ms de cada lado com 40 pontos e preserva o combo. Os recordes ficam separados para que o histórico da versão anterior continue comparável. Os dedos podem chegar com até 70 ms de diferença sem encurtar a janela comum. O erro de um grupo desconta uma vez. Ver rhythm.judgement e controller.timestamps.

## D003 · Um alvo compartilhado
2026-12-20 · Mantida

A linha estava em y 754 e o centro dos botões em 811. O desvio era visível mesmo com a calibração correta. Calibração, chama e botão agora usam hitY. A relação de velocidades entre a chegada e o horizonte caiu de 3,08 para cerca de 1,74. A música mantém a velocidade original. O teste verifica posições monotônicas em 51 velocidades.

## D004 · Repetição é informação musical
2026-12-20 · Substitui a alternância automática de cores

A mesma palhetada ganhava botões diferentes. O gerador passa a aproveitar repetições e a procurar um segundo pico antes de sugerir acorde. O riff de Sunshine usa âncoras e o piano inicial de November Rain ficou livre. Like a Stone preserva as durações manuais. A separação identifica um sinal provável de guitarra e exige revisão de ouvido para confirmar cada ataque.

## D005 · Economia local em SQLite
2026-12-20 · Mantida

Uma gravação interrompida ou confirmação dupla não pode multiplicar cachê. Os quatro tipos de evento do capítulo são únicos e validados dentro de transações. O banco recebe identificação e versão. Preferências e recordes mantêm o JSON para que a nova carreira seja isolada. O formato não pretende atender uma turnê inteira. A próxima extensão exige chaves por show, migração e restauração testada.

## D006 · Mixagem por instrumento
2026-12-20 · Mantida

Elevar a gravação inteira também aumenta a bateria. Com a pista isolada disponível, a mixagem remove a guitarra original e recoloca o sinal com ganho progressivo de 1,00, 1,12, 1,27 e 1,45. O poder eleva o alvo a 1,95. O primeiro acerto cancela o efeito de erro e restaura o instrumento com uma rampa. Sem pista isolada a música continua íntegra.

## D007 · Produção e acervo separados
2026-12-20 · Mantida

Ferramentas em tools, código em src e clients, gestão em studio. A raiz do cofre é studio/obsidian/RiffStorm. A instalação jogável, os caches e o material do jogador ficam fora do repositório. O pacote padrão contém a demo autoral. O repositório recebe mapas sem faixas pessoais. Só os arquivos da mudança em revisão entram em cada commit.

## D008 · Verificar o conteúdo da captura
2026-12-20 · Revisão da primeira captura do palco

O primeiro player retornou sucesso e gravou um PNG inteiramente preto. O log indicou que ReadPixels tentou usar o framebuffer de uma janela oculta. O segundo exportador usa uma textura de renderização dedicada, aguarda a câmera e verifica os pixels. Nenhum código de saída substitui a inspeção do quadro. A execução automática silencia a fonte de áudio para rodar à noite sem alterar o volume do Windows.

## D009 · Separar a sessão de build das credenciais pessoais
2026-12-20 · Corrige a configuração do primeiro lote de Unity

A instalação no D abriu o editor, mas uma segunda execução de build retornou 198. O editor e o cliente de licença usavam raízes diferentes no perfil temporário. O lote passou a tratar AppData/Local e AppData/Roaming como filhos do mesmo perfil isolado. A compilação seguinte terminou com código zero. Não alterar a instalação do Hub nem guardar arquivos de licença no projeto. Ao reproduzir o lote, confirmar primeiro o perfil e a ativação oficial.

## D010 · Repor as tarefas por entrega
2026-12-20 · Substitui a espera entre lotes

A primeira equipe encerrou as tarefas em horários diferentes. Esperar um disparo periódico para redistribuir trabalho deixou especialistas sem tarefa mesmo com partes independentes prontas para iniciar. Cada frente recebe uma reserva de trabalho delimitada. O especialista entrega o resultado parcial por mensagem e avança para o próximo recorte compatível. O coordenador repõe essa reserva, revisa e integra sem depender do encerramento da equipe inteira. As verificações programadas servem para recuperar interrupções. Acompanhar pelos relatórios e pelos testes publicados. A execução depende da disponibilidade da sessão e da máquina.

## D011 · Conservar o gesto que abre uma frase
2026-12-20 · R03, ritmo e editor

Em um movimento 0 → 2 → 1, soltar o botão 2 não expõe o botão 1 se ele nunca esteve pressionado. Uma primeira validação que comparava só pares de notas aceitava essa volta impossível. O jogo agora acompanha os botões efetivamente mantidos durante a frase. Uma marcação incompatível vira toque comum na leitura. No editor, H rejeita o gesto incompatível. Repetir uma frase a partir da volta também exige incluir o primeiro ataque, por isso o ensaio recua até a origem do ligado. Compare o mesmo trecho por toques e por ligados em tests/phrases.cpp. A ponte para o palco 3D continua com as três colunas originais.

## D012 · Distinguir a guitarra das subdivisões da base
2026-12-20 · M03, arranjos

Cinco gravações receberam novos desenhos de botão sem perder o início nem a maior sustentação de cada grupo. O controle de saltos detecta desconforto provável, mas não avalia sozinho a fidelidade musical. Para Asfalto, a guitarra da composição fornece ataques conhecidos. Mantê-los se mostrou mais importante que conservar as 97 subdivisões adicionais do Insano. No Expert saíram também oito cores extras de acordes do solo. Os três níveis inferiores ficaram estáveis, inclusive o salto de 6458 a 6667 ms do Difícil. Vale reavaliar esse gesto com o controle físico. Comparações e comandos em tools/charts/README.md.

## D013 · Mostrar o baterista acima da pista
2026-12-20 · P01, revisão de composição

A captura anterior já tinha pixels visíveis, mas escondia a bateria e os microfones atravessavam os rostos. Afastamos os microfones e reduzimos a altura projetada da pista mantendo os 1780 ms de aproximação. Voltamos a executar a música toda em silêncio e a conferir o quadro de 6200 ms. A leitura no DualSense e o topo dos refletores ainda precisam de avaliação.

## D014 · Separar as bandas e proteger o cachê
2026-12-20 · C03, persistência

A vaga 1 conserva o caminho anterior para evitar uma mudança de banco desnecessária. Cada banda guarda até quatro cópias de marcos. Se a última estiver inválida, a busca tenta as anteriores. Restaurar exige confirmação e arquivo principal ausente. A prévia mostrava 0 e 50 para uma banda que tinha 12 de reputação e 45 de entrosamento. A tela agora lê os valores reais com a cópia aberta apenas para leitura. A primeira validação de integridade falhou no SQLite do Windows e uma compilação incremental reutilizou código antigo durante uma edição concorrente. Recompilamos a unidade e confirmamos o cenário na interface. A versão integrada verifica o resultado de PRAGMA integrity_check(1) diretamente.

O resultado agora reabre o arquivo sem permissão de criação e confirma o estado esperado dentro da transação. Se o arquivo sumir durante a música, uma cópia do estado correto permite retomar o pagamento após confirmação. Se o banco continuar sem aceitar escrita, o jogador pode tentar de novo ou confirmar duas vezes que quer sair sem aquele resultado. Testar com arquivos descartáveis em career.existing e RiffStorm.smoke. O formato v1 ainda não distingue arquivos substituídos por outros de estado rigorosamente igual. A identificação persistente vai entrar em C07.

## D015 · Reservar quatro segundos para a defesa em Betim
2026-12-20 · B01, composição e duelo

Experimentamos as cinco dificuldades de Asfalto em duas rodadas. Dois compassos a 144 BPM oferecem 3333 ou 3334 ms, abaixo dos 4000 ms necessários para anunciar a mudança de botões. A frase ainda toca no terceiro tempo. A solução para o protótipo é uma grade própria a 120 BPM, com um silêncio no três. O Fácil começa a defesa um tempo antes para caberem três ataques sem exigir mais botões. A grade reduzida tem oito compassos de passagem e duas rodadas de dezesseis. A especificação de quatro rodadas e coda em [[Design/Duelo]] continua sendo a meta do encontro completo. Validar com charts.duel e comparar os horários entre análise musical e núcleo nativo.
