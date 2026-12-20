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
