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

## D016 · Julgar uma frase pelo ataque completo
2026-12-20 · B01, núcleo do duelo

O músico ganha carga pelo grupo completo de botões. Pontos por partes de um acorde não criam cargas adicionais. A primeira leitura descartava uma defesa correta se o relógio da música já tivesse avançado além da nota. Agora o núcleo registra o ataque pelo tempo do mapa e aceita a conclusão enquanto a fase estiver aberta. Repetir o mesmo grupo não soma outra defesa. Depois do fechamento, a resposta não altera a decisão. Os testes cruzam os mapas produzidos em Python com o carregador C++ e simulam as duas rodadas com e sem bloqueio.

O tremor previsto no Fácil durava até 35000 ms. O segundo ataque chegava aos 35500 ms. Para manter os intervalos da música, o acerto completo aos 34000 ms já interrompe o tremor no Fácil. Nos demais níveis, o segundo ataque aos 34500 ms ainda é necessário. O jogador pode escolher bordas estáticas. A interface do duelo e a aplicação dos poderes durante a partida ainda estão pendentes.

## D017 · Ensaiar a viagem sem mudar o banco do jogador
2026-12-20 · C07, continuidade

O encontro com Jô depende de quem ficou com o amplificador. A projeção em memória refaz os eventos antigos e compara as duas escolhas de transporte. A perua custa R$ 60 e abre a primeira passagem de som. Guardar o equipamento com Beto preserva o caixa e permite encontrar Jô ao meio-dia. Uma oferta de amplificador ainda não é uma dívida. A projeção preservou a economia de 33229 resultados válidos do capítulo inicial e protegeu a escolha repetida. O contrato de [[Tecnica/Migracao]] exige ensaio em arquivos separados antes de qualquer mudança do banco em uso.

## D018 · Separar a gravação de ensaio da execução do duelo
2026-12-20 · B01, música e adversária

A gravação segue a união dos 172 ataques dos cinco níveis. Há sete tempos que não aparecem no Insano. Gerar tudo a partir de uma única dificuldade deixaria notas sem palhetada nas demais. O arranjo original alterna os lados da chamada e da resposta. O sinal das pistas foi quantizado antes da soma para que a retirada da guitarra preserve o restante da banda. O gerador funciona localmente, sem modelo externo. O material de trabalho fica no E e o Git leva a receita e os testes. Conferir os comandos em tools/charts/BETIM.md.

A fita de entradas de Jô usa uma semente e o nível para gerar pressionamentos e solturas. O julgamento usa o relógio das entradas. Isso permite reproduzir a partida em testes com quadros de durações diferentes. O acerto dela ainda não reage à inversão e as taxas de erro são provisórias. A música pode ser tocada na lista comum enquanto o encontro narrativo permanece em desenvolvimento.

## D019 · Confirmar o mesmo marco mostrado ao jogador
2026-12-20 · C03, revisão de restauração

Entre a prévia e a confirmação, uma cópia pode ser alterada ou ficar inválida. A busca poderia então selecionar um marco anterior sem que o jogador soubesse. Agora a confirmação compara o estado exibido com a origem e a cópia temporária, antes de criar o arquivo principal. Se a seleção mudar, a tela pede uma nova confirmação. Uma vaga com todas as cópias danificadas fica preservada. Os testes de backup e de vagas simulam a troca, o recuo e a ausência de uma cópia válida.

## D020 · Abrir o duelo pela própria faixa
2026-12-20 · B04, integração da partida

O mesmo instrumental serve à prática e ao desafio. A seleção em Jogar mantém X e Enter para tocar a música normalmente e oferece Options ou Espaço para enfrentar Jô. O ensaio roda por dois ciclos de 32 segundos após uma passagem de som de 16 segundos. Os dois segundos finais deixam o acorde terminar. O resultado mostra desempenho e desempata por ataques completos e depois perfeitos. Empate absoluto permite revanche. Nenhum desses resultados paga um cachê ou escreve o recorde da faixa. A coda de desempate do encontro longo continua em estudo.

A semente 2006 deixava Jô sem ataque no Fácil, justamente onde o jogador mais precisa aprender a defesa. A semente 2019 deu a ela carga para a primeira inversão nos cinco mapas originais. Uma mudança de arranjo pode alterar o resultado da fita de comandos. Os poderes deste ensaio são inversão, tremor, desafio de riff e escudo com devolução opcional. Jô usa entradas determinísticas. A inversão afeta a leitura das teclas dos dois lados. O tremor é um efeito de apresentação sem desconto artificial na precisão da adversária.

## D021 · Preservar os ataques que atravessam um quadro
2026-12-20 · Ritmo, assistência e pausa

Um quadro pode conter vários acertos, um acorde parcial e um erro. O último aviso da interface não bastava para calcular a carga. O registro opcional da sessão publica cada dedo e cada penalidade com o tempo do mapa e o momento de resolução. Groups espera a cauda e junta os dedos. Match processa os dois músicos antes de fechar uma fase. A defesa aos 29560 ms continua valendo ao cruzar os 30000 ms. A confirmação no instante 57999 ms sobrevive à pausa. Em 58000 ms a vez já encerrou.

Uma captura aos 33970 ms mostrava R2 na primeira nota vermelha invertida, mas L1 no alvo. O alvo agora acompanha a janela de julgamento, com prioridade para o botão de uma cauda já iniciada. O comando e a penalidade pertencem à nota. Perder foco ou desconectar o controle ativo pausa a disputa e descarta as ações de menu da mesma fila. Reavaliar no DualSense físico com cabo e Bluetooth.

## D022 · Proteger a edição livre da guitarra
2026-12-20 · Mapas de ensaio

O duelo depende de horários exatos para dar carga, avisar e responder. No modo de tocar normalmente, o leitor preserva as adaptações antigas de mapas e o Insano derivado. O ensaio exige um arquivo do nível e confere a estrutura das notas e os ataques reservados. O validador aceita mudanças de cor e durações compatíveis. Uma cauda que atravesse o início da inversão ou um ligado que exija uma troca impossível bloqueia apenas o ensaio. A mensagem indica o motivo sem regenerar a música do jogador.

## D023 · Reabrir uma importação em outro processo
2026-12-20 · C09, dados

Uma transação que passou em memória ainda pode ter perdido identidades entre processos. No teste de [[Tecnica/Migracao]], a segunda execução grava quatro eventos e um saldo de 62900 centavos. A seguinte recupera os mesmos identificadores. Duas bandas de estado igual em vagas distintas receberam seis identificadores próprios. O cenário evita gravar na v1. A ativação em jogo depende de testes adicionais de publicação e retorno.

## D024 · Comparar cachê e bilheteria antes de fechar a rota
2026-12-20 · C04 e C10, proposta de roteiro e economia

O primeiro contrato reaproveita a indicação, o equipamento e os compromissos de Betim. A proposta de Sete Lagoas só empata com o resultado de Divinópolis em 140 pagantes. Belo Horizonte cobre a viagem, mas retém R$ 28 para o empresário. Separar a escolha, a partida e o acerto permite verificar o risco de ficar sem caixa e impede uma segunda cobrança na retomada. Os testes de economia trabalham em centavos. Estas rotas e os oito planos de câmera em [[Equipe/Arte]] ainda não abrem na carreira.

## D025 · Ensaiar a duração antes da gravação
2026-12-20 · B05, composição e relógio

O duelo curto continua na setlist, inclusive no jogo livre. A grade longa mantém cada nota dos primeiros 80 segundos, troca o encerramento por mais duas rodadas e termina com quatro compassos de saída. Oito compassos não cabem na proposta de 152 segundos. No Insano, o retorno ao botão central aos 97,750 s e 129,750 s prepara a mudança de mão. Sem esse ajuste havia saltos de três casas em 250 ms, dependendo da inversão.

As janelas de poder, confirmação e resposta derivam do início de cada rodada. Um segundo ataque de Jô testa o desafio de riff aos 88 segundos. O receptor da quarta rodada pode inverter aos 130 segundos. As partidas de duas rodadas conservam os critérios de desempate da prévia. As de quatro guardam uma igualdade de desempenho aos 144 segundos para um juiz separado.

## D026 · Separar o desempate do primeiro placar
2026-12-20 · B05, precisão

Uma nota aos 144 segundos pode ser tocada antes da linha. Deixá-la no mapa das rodadas poderia alterar a igualdade que decide se haverá coda. O protótipo recorta o mapa antes de criar os dois juízes. Com desempenho igual, cada músico recomeça com 30 pontos. Cada ataque completo recupera dois pontos. Um acorde parcial ou uma cauda solta cedo perde uma vez a penalidade do nível. Ao fechar os compassos, descontamos 1, 2, 3 e 4 pontos. Na igualdade, comparamos ataques completos e depois o desvio médio dos dedos válidos sem arredondamento. A igualdade exata continua explícita.

O comparador exige a confirmação dos dois segundos finais do último compasso. A entrada sem nota associada não traz a identidade do botão. Erros avulsos com o mesmo milissegundo contam uma única vez neste protótipo. A integração ainda precisa preservar as transições na fronteira e confirmar a audição do arranjo. A grade longa existe apenas para ensaios automatizados.

## D027 · Dar o horário na disputa e pagar só a abertura
2026-12-20 · P04, economia e direção

O jogador pode ouvir Jô, decidir o sábado e pular uma fala. Nenhuma dessas ações paga o show. A visita calcula o transporte e a guitarra a partir da história da garagem. A entrada da disputa, a promessa, a resposta à vitória e a saída são escolhas separadas. A tela só aplica a ida à rádio ou a ajuda com a caixa quando recebe a confirmação da abertura. Em caso de empate, a banda conserva a palavra dada antes da revanche.

O teste de integração lê os cinco mapas de ensaio e alimenta os dois juízes. Em cada nível aplica a vitória e a eliminação nas duas chegadas. A próxima apresentação é confirmada por uma chamada de teste. O pagamento posterior de 133 ingressos a R$ 2,50 totaliza R$ 332,50 sem perda de centavos. Os planos de câmera e as falas ainda precisam aparecer na tela.

## D028 · Reconhecer a reserva após encerrar o supervisor
2026-12-20 · C11, retomada de dados

Um arquivo vazio pode ser uma cópia truncada. Ele não autoriza recomeçar uma importação. O ensaio grava uma reserva identificada por R07T e troca a identificação para RIFF na transação que importa os eventos. Um processo sucessor recebe o comprovante e confere a pasta, a cópia v1, a vaga e a identidade do destino. Uma cópia com o mesmo conteúdo e identidade física diferente exige nova análise. Essa regra vale para a reserva de teste, sem limitar a restauração regular de uma banda. As vagas da carreira jogável continuam na versão 1.

## D029 · Deixar a banda seguir depois do bar
2026-12-20 · P05 e C12, ensaio do capítulo 2

Quem terminou o Bar do Viaduto pode escolher **Ensaiar Betim** quando Asfalto e Deixa o três vazio estiverem disponíveis. A partida usa a banda selecionada. A aplicação relê a história da v1 e confere os dados exibidos antes de projetar a viagem. Reutilizar os elementos da tela de carreira facilita localizar o caixa, o nível da guitarra, a escolha e o botão de voltar. O texto avisa que o ensaio termina ao sair. O estado da visita vive em memória enquanto o novo formato de gravação é validado.

A perua custa R$ 60 e garante a primeira passagem de som. Beto guarda a caixa sem cobrar e permite encontrar Jô antes. A escolha do amplificador determina o favor que ficará pendente se a banda preferir a rádio. A promessa reaparece antes da decisão de sábado. Domingo rende R$ 220 e sábado R$ 360. As propostas apresentam os valores na ordem dos botões. O resultado do duelo decide o horário e a apresentação posterior confirma o cachê.

Escolhemos Asfalto para a abertura por já ter cinco mapas locais e permitir avaliar o efeito de uma segunda apresentação em seguida. A escolha é provisória. Perder ou abandonar Asfalto preserva o dinheiro da v1. A tela de acerto mostra exclusivamente o resultado do ensaio.

## D030 · Deixar a pergunta aparecer antes de confirmar
2026-12-20 · P05 e entrada

Duas confirmações na mesma leva de eventos podiam pular a fala e prometer o sábado a Jô antes de mostrar as respostas. Quando uma ação abre uma nova tela da visita, o jogo descarta as confirmações restantes daquela leva. A passagem para a pista aceita as notas imediatamente. A pausa agora processa os toques já recebidos na abertura. A interrupção do áudio do duelo antes do fim da gravação e sem eliminação exige uma retomada explícita. O carregamento verifica a duração do áudio novo antes de substituir a reprodução atual.

O painel de Nina sinaliza os quatro tempos durante os primeiros dois segundos do duelo de carreira. O terceiro fica vazio. A reação de Lia aparece por escrito na saída do último acorde, somente quando a disputa termina normalmente. O teste do cliente verificou os cortes e a leitura. A atuação física em 3D ainda precisa ser produzida.

## D031 · Conservar cada centavo e a origem das decisões
2026-12-20 · C13, gravação experimental

O capítulo 2 precisa distinguir receber um cachê fixo de vender zero ingressos. Cada evento usa um identificador de ação, ordem, versão, argumentos opcionais, variação de caixa e saldo em centavos de 64 bits. Uma segunda entrega do mesmo trecho é aceita quando coincide com o histórico. Um lote com revisão desatualizada não pode misturar decisões novas com uma tentativa antiga. O acerto da abertura e a escolha de saída formam um conjunto consistente com o caminho, o equipamento, o acordo e o resultado.

As verificações em memória preservam os marcos originais mesmo quando duas histórias têm o mesmo saldo. Bandas distintas com os mesmos eventos precisam dos identificadores do banco. A validação de SQLite ainda está restrita à reserva descartável com origem conhecida. A trajetória do jogo não cria esses bancos durante uma partida.

## D032 · Contar os meses pelo calendário da turnê
2026-12-20 · C14, revanche

A revanche de carreira requer três meses completos e quatro shows distintos posteriores ao duelo. O calendário usa a data da história, com ordem explícita quando dois eventos ocorrem no mesmo dia. Uma disputa em 31 de janeiro completa três meses em 30 de abril. Um mês curto não desloca os aniversários seguintes. Não contam ensaios, viagens, abandono ou o próprio duelo. Sem data confirmada, o jogo não deve concluir que já se passou tempo suficiente. A revanche livre continua disponível imediatamente.

## D033 · Reservar a primeira palhetada da coda
2026-12-20 · B06, protótipo

A antecipação permitida pode fazer a entrada de 144 s chegar ainda na quarta rodada. O teste separa o botão reservado ao desempate e deixa o juiz da rodada anterior reivindicar uma nota ainda válida em mapa editado. Uma tecla já mantida não conta como outro toque. A fita de Jô continua a partir dos sorteios do início da música. Uma nova sequência aleatória na coda mudaria o desempenho da adversária sem relação com a partida.

## D034 · Aumentar a exigência sem inventar um som
2026-12-20 · B07, protótipo do terceiro poder

A chamada de Betim tem cinco palhetadas audíveis. Cada mapa usa quatro. No Fácil, a variação acrescenta a palhetada aos 500 ms da frase. Nos outros níveis, usa a repetição aos 1.500 ms. O terceiro tempo continua em silêncio. O segundo compasso já usa todas as palhetadas. Uma sustentação de 640 ms cabe na gravação curta, desde que anunciada antes da frase. Os três primeiros acertos podem removê-la. Não exigir uma cauda que só apareça de surpresa no último instante.

O ensaio de entrada separa o ataque adicional do julgamento normal e conserva os índices das notas. A fita atual de Jô não tem as entradas extras. Dar o poder ao jogador agora cobraria erros inevitáveis da adversária. A versão instalada continua oferecendo inversão, tremor e desafio de riff, com defesa e devolução.

## D035 · Uma palhetada a mais na mesma frase
2026-12-20 · B08, revisão da D034

O ensaio curto agora oferece **Palhetada extra**. O nome descreve a ação que se vê na pista. A intervenção aproveita uma palhetada que já existe na gravação. A duração de 640 ms continua só no estudo, pois exigiria uma segunda decisão de leitura durante a frase. Não aumentamos a quantidade de teclas nem estreitamos a janela. O terceiro tempo fica livre.

Jô recebe uma tentativa própria com o mesmo perfil de execução e uma sequência aleatória separada. Assim, mexer na variação preserva a fita original da adversária. Antes de exibir o poder, a partida procura espaço para os dois possíveis alvos. Uma edição incompatível tira o poder da seleção. Após a defesa, a pista e o juiz consultam a mesma nota. Uma falha tira desempenho e quebra o combo uma vez. O acerto vale um ataque da disputa e avança o combo. A nota adicional não infla as estatísticas de acerto da música.

## D036 · Separar escolha, despesa e acerto
2026-12-20 · C15 e C16, bancada, mesa de sinuca e viagem

O recibo de Asfalto documenta o que a banda ganhou. Mesmo depois de comprar uma peça, o recibo precisa continuar certo. A bancada calcula o saldo atual a partir do histórico e mostra quanto restará antes de aceitar. Voltar ou selecionar uma peça já instalada não debita de novo. O caminho de recusa fica na mesa. Dispensar Dário sozinho mantém uma indicação válida. Recusar todas as datas leva à garagem.

Assinar reserva a data. O botão inicial da confirmação de viagem é **Voltar** para evitar que uma segunda pressão gaste R$ 80. Até a viagem gratuita de BH registra uma partida. Na chegada, ninguém recebeu pelo novo show. Sete Lagoas mostra a faixa de risco e o ponto de equilíbrio. Exibir pré-vendas depende de uma fonte de dados sobre ingressos. Não inferimos público da dificuldade escolhida.

O primeiro teste da rota de domingo confirmou duas vezes a tela de resultado e passou direto pelo recibo. Corrigimos o roteiro do teste. A fala sobre carregar o amplificador só existe quando a banda tomou a caixa emprestada. A diferença entre os dois caminhos permanece no jogo.

## D037 · Reabrir a partir de decisões confirmadas
2026-12-20 · C07, experiência em pasta descartável

Uma retomada reconstrói o recibo ou a decisão final. Uma compra não confirmada e a posição do cursor não são fatos da carreira. Conferir o saldo é insuficiente, já que marcos diferentes podem acabar no mesmo valor. A reconstituição compara os marcos da garagem e todos os eventos econômicos. No ensaio de banco, o livro confere também os identificadores da vaga, músico, banda e carreira. A história em memória, sozinha, não distingue duas bandas com marcos idênticos.

O capítulo 2 continua sem gravação no perfil. A montagem com Jô em Divinópolis já cabe no evento de reencontro. A passagem extra com Lia precisa de informação adicional antes de qualquer migração. Manter a chegada como limite da prévia evita que uma escolha inventada substitua a decisão do jogador. Ver [[Tecnica/Migracao]].

## D038 · Testar a corda rompida como observadora do ritmo
2026-12-20 · B09, modelo em teste

Dois ataques já julgados no primeiro compasso podem reparar a corda. Observar o resultado musical consolidado evita contar dedos de um acorde como ataques e impede uma segunda cobrança. Se o alvo não completa o reparo, o efeito termina no compasso 12. O poder segue fora da seleção até que o aviso, a marcação e o timbre da guitarra passem juntos pelo cliente. O teste do modelo não demonstra que o efeito soa bem.

## D039 · Guardar a tarde de Divinópolis
2026-12-20 · C17, revisão da D037

Quem ficou devendo a caixa precisa escolher entre a montagem com Jô e o ensaio com Lia. Ambas as escolhas ocupam a mesma tarde. Uma comparação entre os dois menus revelou que, depois de ensaiar com Lia, o controlador antigo permitia ajudar Jô também. O histórico do dinheiro e dos compromissos fica idêntico antes e depois de tocar com Lia. A ausência de um favor pago nada diz sobre a passagem de som.

A nova sessão carrega a decisão junto com a origem da viagem. O menu só confirma a segunda linha da revisão. Quem já ajudou em Betim ou usou o próprio amplificador pode ensaiar com Lia sem dívida. Ao recuperar uma decisão, conferimos os marcos da garagem e a sequência de eventos. Ajudar Jô depois do cachê em Sabará preserva a passagem com Lia. O controlador anterior saiu após os testes de equivalência e das duas trajetórias conflitantes. A recuperação ainda é um ensaio em memória. O perfil continua na v1.

## D040 · Deixar o jogador fazer a conta da porta
2026-12-20 · C18, proposta de Beto

A receita de Sete Lagoas depende do público. Usar o nível, o placar ou um valor pré-fixado como previsão esconderia o risco. A consulta começa em zero e mostra a parte da banda, viagem, resultado e caixa projetado. As setas permitem avançar de um em um ou saltar até o equilíbrio, a comparação com BH e a lotação. Recusar Dário conserva BH apenas como comparação. Reabrir descarta o cenário anterior para incluir compras feitas na bancada.

Uma venda futura exigirá canhotos identificados. Cortesias ocupam a casa, sem gerar receita. Uma confirmação não paga a viagem novamente. Fora dos testes ainda não existe fonte de vendas para o novo show. A simulação não pode alimentar o acerto.

## D041 · Abafar a guitarra somente quando existe a pista isolada
2026-12-20 · B10, revisão da D038

A gravação curta tem uma pista de guitarra. A cor da corda ajuda a ler o efeito. O filtro atua sobre o instrumento inteiro depois da alavanca e do ganho. Somar apenas a diferença da guitarra mantém o acompanhamento. Sem o arquivo da guitarra a seleção omite a corda rompida. Se Jô for o alvo, ela repara os dois ataques no próprio ritmo e a guitarra de quem joga continua limpa. Ainda não há uma segunda guitarra isolada para ela.

Na devolução, o aviso lateral segue o alvo confirmado e a resposta fica visível por 1,6 segundo depois do reparo. A mesma frase corre no mesmo tempo e não rende pontos extras. Os dois primeiros ataques restauram o timbre. A recuperação automática termina no início do compasso 12. O filtro usa o relógio do áudio e suaviza a volta em 10 ms para evitar um salto entre amostras. Falta ouvir a gravação no equipamento físico.

## D042 · Manter fora da seleção os efeitos sem suporte musical
2026-12-20 · B11, poderes em avaliação

Nas 30 chamadas dos dois arranjos, as 120 palhetadas dos compassos 10 e 11 são simples e não têm cauda. Cobrar notas duplas inventaria um segundo ataque simultâneo. Travar uma alavanca que o jogador só pode usar em sustentações gastaria carga sem mudar a frase. Mantemos as medições de pares e o observador do gesto como testes para uma faixa compatível.

Para o protótipo de roubo, uma devolução perfeita pode encontrar o atacante sem carga depois do custo de armar. Cobrar pela defesa que não transferiu nada puniria o jogador por acertar. Nesse cancelamento devolvemos cada custo a quem o pagou até o teto de duas cargas. Um bloqueio normal continua consumindo o ataque. O efeito só deve chegar ao jogo quando o aviso de risco e os saldos de ambos concordarem com o relógio do duelo.

## D043 · Arriscar a última carga em Betim
2026-12-20 · B12, continuação da D042

O aviso mostra quanto sobra depois de armar e quanto a rival tem em risco. Ele só aparece enquanto o jogador pode escolher. A resposta de Jô continua em segredo até o fim da defesa. O placar de cargas pertence ao duelo. O poder normal da guitarra continua no Quadrado.

O protótipo previa as duas defesas com cópias do saldo. Em 60 casos, trocar a preferência de devolução depois da consulta mudou o desfecho. A partida usa a preferência vigente no fechamento da defesa. Uma única regra calcula tanto essa projeção quanto a transferência. Só o relógio do duelo pode baixar as cargas. Desenhar a tela, pausar e receber um quadro atrasado não repetem a cobrança.

O novo item fica entre o desafio de riff e a palhetada. Para quem parte do tremor, duas direitas agora escolhem o roubo e três escolhem a palhetada. Duas esquerdas conservam a corda rompida nas faixas com guitarra isolada. No ensaio curto o roubo acontece aos 66 s, tarde demais para financiar um terceiro ataque. O efeito é visível nos saldos, sem alterar pontos ou desempenho. Para testar a vantagem em outra rodada é preciso o duelo longo.

## D044 · Cumprir a duração contratada sem trocar as gravações
2026-12-20 · C19, repertório em teste

As duas músicas curtas de BH usam o primeiro refrão de Asfalto e o trecho de Deixa o três vazio anterior ao primeiro solo. Em Divinópolis, a banda ataca o refrão de Asfalto depois de dois segundos de preparação. Os cortes acompanham as amostras de ambos os canais e da guitarra. A gravação original e os mapas do jogador permanecem intactos. Sete Lagoas pode receber Asfalto inteiro, mas ainda falta uma fonte de canhotos. Zero pagantes conferidos e ausência de conferência têm consequências diferentes.

Descobrimos que terminar junto com o último trecho audível em BH podia antecipar o resultado. Com atraso de +300 ms, o relógio de Betim ainda marcava 33.700 ms quando a última nota do Insano pedia 33.750 ms. Acrescentamos 200 ms de silêncio ao fim dos dois cortes de BH. O volume continua descendo nos últimos 50 ms de música. Essa folga deixa o jogador tocar dentro da janela e permite ao juiz registrar um erro. A leitura simultânea de atividade e posição do áudio ainda precisa de verificação no cliente.

A apresentação exige uma tentativa própria por faixa. Uma resposta atrasada da primeira execução não vale na segunda. Em BH, perder a saideira permite retomá-la mantendo a primeira concluída. A última faixa válida libera a revisão do pagamento. A confirmação do jogador é que registra a entrada no caixa de ensaio. A ligação das novas apresentações ao cliente segue pendente.

## D045 · Julgar e encerrar com a mesma leitura do áudio
2026-12-20 · Continuação da D044

A folga do último ataque protege um atraso conhecido. Havia outra corrida possível. O dispositivo podia consumir o fim da faixa depois que o jogo tinha lido a posição e antes que perguntasse se ainda havia áudio. Nesse caso a música acabava um quadro antes de o juiz concluir o trabalho.

Sound::snapshot lê posição, duração e atividade sob a mesma trava. O juiz recebe os eventos até aquele instante. Se o dispositivo chegou ao fim durante o processamento, o próximo quadro cuida do resultado. Uma interrupção real continua sem dar o cachê. Na tela, uma interrupção sem perda de desempenho agora é identificada como falha de áudio.

Medimos as 50 cartas instaladas. A menor folga com ajuda, atraso de +300 ms e a cauda física completa é 707 ms em Na Sua Estante. Nenhum original recebeu silêncio extra. Os dois cortes de BH conservam os 200 ms previstos na D044. O cálculo do silêncio necessário para outros mapas continua separado do editor.

## D046 · Tocar o contrato antes de cobrar
2026-12-20 · C19, C20 e C21

O cliente abre o repertório de BH e de Divinópolis em memória. A banda pode repetir a segunda faixa de BH sem tocar a primeira de novo. Uma tentativa interrompida não pode receber em nome da seguinte. O último resultado válido leva à conferência do acerto. Uma segunda confirmação não gera outra entrada de caixa. Sete Lagoas continua na portaria porque a consulta de risco não comprova presença de público.

O camarim de Sabará usa a história depois do acerto. O resumo oferece conversar com Jô apenas quando há dívida. Na revisão descobrimos que o botão de voltar na primeira fala também abria a conversa. Restringimos a entrada à escolha expressa no resumo. Confirmar a ajuda preserva a passagem de Lia e a confiança de Nina. A liberação da bancada nessa cena vale para a visita em memória. Ainda não há outra sessão de compras em Sabará.

Para comparar a trajetória em testes, o cliente só permite bifurcar cenários antes do repertório. O código de ensaio toca as teclas de acordes, ligados e sustentações pelo juiz de ritmo. Uma derrota e uma interrupção passam pela tela de resultado antes da repetição.

## D047 · Distinguir o público da previsão de renda
2026-12-20 · C07 e C19

O mesmo total pode corresponder a duas listas de canhotos. Guardar apenas a renda apagaria essa diferença. A lembrança de ensaio distingue ausência de conferência, conferência vazia, cortesias e ingressos pagos. Guarda também o registro opcional do festival e compara a origem da carreira. O teste a reconstrói de um texto JSON versionado em memória.

O texto isolado não prova que os ingressos foram usados. A comparação de duas listas com o mesmo total depende de uma referência confirmada fora da cópia recebida. Por isso a versão de ensaio não grava esse formato em nenhum perfil e não transforma uma estimativa em confirmação. A migração ainda exige uma transação comum, retorno seguro depois de interrupção e verificação da identidade da banda.

## D048 · Dar um destino à recusa dos contratos
2026-12-20 · C22

Antes, devolver o talão levava direto à saída. Agora a banda pode testar uma ideia de Nina na garagem de Contagem. A primeira gravação curta mostra o que BH cortaria. A integral deixa o solo inteiro. A seleção de Sabará continua pendente. Para manter a escolha honesta, o ensaio não gera cachê, aprovação, passagem, bis ou show para a revanche.

O áudio e os mapas são os mesmos das versões de palco. Só mudam os limites em memória. A saída da portaria de Sete Lagoas ficou como estava. Para não confundir as decisões narrativas com as da apresentação, a cena usa explicitamente Result e Reply de career::betim. A ambiguidade só apareceu ao compilar o cliente inteiro.

## D049 · Vincular o resultado à partida
2026-12-20 · C22

Uma ficha nova sozinha não bastava. O mesmo objeto podia conservar as notas de uma tomada anterior. A falha apareceu nos quatro pares de versões. Cada reset da sessão recebe uma geração. O jogo vincula a ficha à partida depois de preparar o áudio e antes de aceitar as teclas. Recomeçar substitui a ficha. O treino pode repetir trechos, mas não entregar um resultado.

A posição e o fim vêm da mesma leitura do dispositivo. Se a reprodução parar um milissegundo antes do fim, a banda volta às versões. Se o desempenho cair a zero, o resultado mostra a falha e oferece nova tentativa. Somente uma tomada com todas as notas resolvidas e o áudio encerrado pode aparecer como concluída.

## D050 · Recusar um diário pendente antes da abertura
2026-12-20 · C07

Uma cópia com transação interrompida podia ser alterada pela própria verificação. Ao abrir a base em leitura e escrita, o SQLite podia fazer a recuperação antes de a aplicação detectar o diário. Por isso a verificação comum a run e reopen procura journal, WAL e memória compartilhada antes de abrir a cópia existente. Uma cópia com arquivos auxiliares permanece intocada para diagnóstico. A prova usa um processo que termina de propósito durante a transação. Não representa queda de energia.

## D051 · Separar o calendário do número de eventos
2026-12-20 · C07 e C05

A cronologia combina as decisões confirmadas com o registro da passagem de som. Lia só entra quando há prova da passagem. Uma cena extra não desloca a revisão do banco nem conta como show. A montagem em Sabará preserva a passagem anterior. Sem data conhecida, o calendário continua sem data. Uma projeção de portaria tampouco cria pagantes. A partida de Sete Lagoas continua dependente de uma origem confiável para a bilheteria.

## D052 · Testar o corte antes de ativar o poder
2026-12-20 · B01

As duas palhetadas de corte já existem nos mapas. Um quadro atrasado pode saltar as duas e chegar à defesa com o resultado da reserva ainda pendente. Para evitar essa inversão, o teste separa os instantes de ataque e expiração e compara os eventos com a execução em passos de 5 ms. A reserva pertence à tentativa, enquanto o saldo pertence ao duelo. O cartão só pode dizer que a carga foi gasta depois que o núcleo efetuar o débito. A ativação no cliente fica para a integração seguinte.

## D053 · Usar os ataques reais para interromper a inversão
2026-12-20 · B13

A abertura de Jô oferece uma escolha. Quem guarda a carga segue com a defesa e pode devolver. Quem reserva antes da primeira janela de acerto precisa tocar as duas palhetadas para interromper a inversão. Uma falha consome uma carga e mantém apenas a possibilidade de bloquear. O Triângulo e a tecla P servem tanto para reservar nessa hora quanto para atacar no turno da banda.

A recompensa do corte é conservar a carga e evitar o ataque. Ela não soma outra nota, não dobra a pontuação e não cura. A primeira captura exibiu dois pedidos diferentes ao mesmo tempo, dois de dois para o corte e dois de três para o escudo. O cartão central agora espera o resultado do corte. Se ele falhar, o escudo reaparece com a instrução de bloqueio.

## D054 · Fazer a pausa valer no instante em que foi pedida
2026-12-20 · B01

Com uma perda de foco recebida 1.250 ms depois da ação, o juiz parava aos 25 s e o som aos 26,25 s. Retomar nessa posição cobrava duas notas sem dar chance de tocá-las. Agora a pausa do duelo interrompe o dispositivo e reposiciona a faixa no instante da ação, com o último julgamento como limite. Antes do início da contagem, mantém o preparo da faixa.

Outro erro apareceu quando um botão mudou de estado na pausa. A primeira ação depois da volta podia reproduzir uma soltura e uma nova pressão. Match e Session agora compartilham a mesma leitura do controle ao retomar. Uma tecla já segurada não vale como novo ataque.

## D055 · Deixar a contagem da bateria visível
2026-12-20 · P03

O placar e o aviso de escudo cobriam as baquetas no intervalo vazio. Mover o instrumento exigiria duas trocas de posição em dois segundos. Mantivemos o kit no lugar e adiamos o placar central só durante a contagem animada de abertura da carreira. A pose da bateria segura as duas baquetas no alto entre 1.000 e 1.499 ms. No quarto tempo, o movimento volta. A esteira e os acertos continuam ativos durante toda a entrada. O modo estático mantém a dica de escudo e o texto VAZIO.

Ao alternar o palco com F8, o aviso anterior cobria os cinco botões. Na faixa e na pausa, o aviso curto ocupa a parte inferior do logotipo e desaparece ao mudar de partida ou depois de 2,3 segundos. Os avisos de erro e menus continuam no lugar anterior.

## D056 · Testar caixa e lembrança juntos sem migrar o perfil
2026-12-20 · C07

Com duas confirmações, uma falha após o pagamento de Divinópolis permitiu reabrir a cópia com R$ 1.150 e sem saber se Lia passou o som. A prova de transação única em dados descartáveis volta a R$ 800 se a confirmação ainda não ocorreu. Se apenas a resposta se perdeu, o reenvio preserva os R$ 1.150 e a escolha de Lia. O teste usa uma tabela experimental e uma linha de acerto calculada pelas regras existentes.

O adaptador de gravação conjunta continua em um laboratório local separado. A revisão automática recusou sua inclusão no código de carreira por risco de compatibilidade. A reserva de uma cópia depende da identidade física do arquivo. Mesmo uma fotografia SQLite íntegra no mesmo caminho não basta para retomar a gravação. A versão 1 não recebeu mudanças de esquema. Antes de integrar, é preciso testar a restauração em nova reserva e proteger a gravação por versões antigas.

## D057 · Conferir o caixa antes de comprar a peça
2026-12-20 · C05 e C24

Uma guitarra mais cara precisa competir com o dinheiro da estrada. A revisão da bancada subtrai a peça e, por oferta acessível, o transporte. A viagem gratuita de BH também aparece. Uma data recusada, um conector já instalado ou o favor pendente de Jô conservam seus avisos. A tela lê a mesa atual, sem adiantar cachê ou bilheteria.

Em todas as rotas alcançáveis a compra das duas peças ainda deixa saldo para a viagem. As menores sobras medidas foram R$ 402 em BH, R$ 322 em Divinópolis e R$ 462 em Sete Lagoas. A faixa de preços da prévia permite experimentar os dois itens sem fechar uma praça.

## D058 · Lia já sabe que o pedal está no estojo
2026-12-20 · C04 e C05

Ao revisar a passagem extra com o pedal comprado, Lia pede para abrir o volume no quatro. A fala vale também se a montagem de Jô já foi resolvida. É o arranjo ensaiado para o possível bis em Sabará. Os dois refrões de Asfalto têm ataque de guitarra no três em todos os níveis e o Fácil nem sempre pede o quatro. Alterar o refrão para forçar a fala apagaria uma nota real. A compra não dispara um efeito automático na gravação de Divinópolis.

## D059 · Dar a Jô um motivo para arriscar a carga
2026-12-20 · B01 e B14

Com a semente 2019, Jô acerta as duas palhetadas do corte em todos os mapas da prévia. Tentar sempre que houvesse carga tirava a função de recuperação do Improviso. Ao armar, Jô compara a vantagem atual com os 10 pontos máximos do bônus. Se já tiver mais de 10 de vantagem, guarda a carga. Se ainda puder ser alcançada, arrisca uma carga livre enquanto a reserva estiver aberta. A decisão não consulta as próximas notas dela nem do jogador.

O comando do jogador continua válido até o fim do compasso de escolha. A reserva de Jô termina antes da primeira janela adiantada de palhetada. Uma confirmação na última fração do compasso pode escapar do corte. Manter os mesmos limites de entrada dos outros ataques evita que um toque aceito no seletor seja perdido. Conferir em controle físico se essa vantagem recompensa timing ou torna o duelo previsível.

## D060 · Recuperar sem pontuar a mesma frase duas vezes
2026-12-20 · B14

Improviso custa uma carga e substitui o ataque. Ele não tem alvo para escudo, reversão ou roubo. Só o corte do compasso 6 pode interromper a frase. O julgamento normal de cada grupo continua valendo. No fim do compasso 13 a partida aplica uma única diferença de desempenho ao titular vivo, com teto de 100. Três grupos recuperam até 6 e quatro até 10. A pausa congela o acompanhamento. Não há nota extra, segunda cura de Riff, variação livre ou alteração da música.

## D061 · Levar as peças de Betim até o camarim
2026-12-20 · C04, C05 e C25

O recibo de abertura identifica a caixa efetivamente usada. A mesa mostra a dívida ou as peças adquiridas. A ficha de viagem e o programa lembram quem precisa fornecer o amplificador para a próxima data. A casa fornece em BH e a banda leva em Divinópolis e Sete Lagoas. Após o acerto, o equipamento de palco fica em aberto. Manter o campo vazio quando não há uma peça ou um favor evita prometer o mesmo amplificador em Sabará.

O conserto de R$ 25 abre uma conversa. Depois do resumo o guitarrista da outra banda pede o cabo. O jogador pode guardar, emprestar e, em uma ação posterior, procurar a fita vermelha com Nina. A resposta pertence ao ensaio em andamento. A marca precisa ser reconhecida para afirmar que o cabo voltou. Sair não comprova devolução. Nenhum desses gestos altera dinheiro, confiança, histórico ou aprovação.

O primeiro teste do empréstimo confundiu o lote de entradas usado ao pausar a garagem com um novo gesto no camarim. O cliente já descartava os próximos eventos daquele lote. Corrigimos o ensaio para iniciar o próximo lote na hora certa. Agora uma sequência de Enter, X e Enter confirma o empréstimo uma vez. Repetir uma tecla ou clicar na posição da segunda linha que sumiu ainda mantém o cabo com a outra banda.

## D062 · Ouvir a passagem de som que de fato aconteceu
2026-12-20 · P03 e C04

Lia relembra seis segundos da passagem quando há recibo de viagem e registro compatível de que a banda ensaiou com ela em Divinópolis. A dívida e a passagem podem coexistir. A lembrança fica disponível no resumo antes da conversa com Jô ou da escolha sobre o cabo. Uma tarde passada na montagem de Jô não conta como ensaio com Lia. A passagem sozinha não decide se haverá bis.

O recorte de dois segundos cortava cedo demais. O fim de Deixa o três vazio tem cinco entradas de baixo, silêncio no terceiro tempo, o retorno comum aos cinco níveis e uma cauda completa. O baixo toca sozinho de 76 a 79,5 s da fonte. A mixagem original toca daí até 82 s. A guitarra já cresce na gravação. Comprar o pedal muda a fala, sem adicionar uma segunda rampa no ataque.

## D063 · Validar a leitura mesmo quando o decodificador aceita o arquivo
2026-12-20 · P03

Ao esconder em memória os últimos 4.096 bytes da mixagem, o decodificador ainda declarou 3.616.200 quadros e indicou sucesso. Só entregou 102.626 dos 110.250 quadros finais pedidos. O leitor agora exige a extensão exata de cada intervalo e confere as amostras decodificadas. A validação de produção em Python confere as quatro pistas completas, os cinco mapas e o encaixe dos compassos. O Python básico do jogo não tem NumPy. O teste usa o ambiente científico de áudio já instalado.

Uma parada em seco durante o ataque da banda criava um salto de amplitude na simulação. Ao voltar da escuta, a saída decresce por até 256 quadros, cerca de 5,8 ms. Na perda de foco ou desconexão do controle ativo a interrupção é imediata. A pausa de uma partida continua imediata. A próxima faixa descarta o estado da escuta e mantém a preferência de volume.

## D064 · Deixar o último acorde respirar
2026-12-20 · P03 e BET-07

Nos dois segundos entre o último acorde e o placar, a guitarrista repetia uma sequência de palhetadas. Agora encerra o movimento uma vez e repousa a mão na ponte aos 80,25 s. O relógio é o da cena da carreira. Empate, eliminação antes do fim, palco estático e duelo avulso ficam fora dessa atuação. A mensagem de Lia permanece em cena. A atuação específica de Lia ainda depende de arte própria.

## D065 · Separar as duas notas de corte dos três escudos
2026-12-20 · B15

O aviso de defender já aparecia sobre as notas de 26 e 26,5 s. Esses dois ataques valem pontos e só interrompem a inversão se o jogador reservou a carga. Para bloquear, as três marcas ficam nos instantes de defesa do mapa. O primeiro escudo chega em 27,5 s no Fácil e 28 s nos outros níveis. Os dois seguintes chegam aos 28,5 e 29,5 s.

Um aro interno na última marca explica quando o último Perfeito ainda pode devolver o golpe. Esse aro depende dos acertos anteriores, da carga, da preferência de devolução e do resultado do corte. Um grupo com tecla a mais pode perder a defesa mesmo com um dos dedos certo. Por isso a leitura cruza as entradas encerradas e o número de grupos creditados. Não usa a futura execução de Jô.

## D066 · Retirar um pedido impossível sem esconder o placar
2026-12-20 · B15

A primeira versão marcava o último ataque mesmo quando duas notas já haviam passado. Com ajuda no Fácil, a segunda ainda vale aos 28.700 ms. Um milissegundo depois, se faltaram as duas, a defesa já não é possível. O pedido muda para Sem bloqueio e a música continua. Sem escudo também pode significar que o jogador já bloqueou e não pode devolver. A contagem de acertos permanece à vista. A decisão da adversária só é anunciada quando seu prazo se encerra.

## D067 · Anunciar quem responde ao riff
2026-12-20 · B16

O aviso para responder chegava ao mesmo tempo que a primeira nota. Com a ajuda ligada, o julgamento já aceitava entradas antes. A chamada agora apresenta as quatro teclas da resposta entre 66 e 70 s, depois que a defesa confirmou o alvo. A dica de pausa no três depende das notas do mapa. Uma edição que descaracterize a repetição não recebe uma prévia inventada. A pontuação continua com o juiz de ritmo.

## D068 · Esclarecer o que mudou em Sabará
2026-12-20 · C04 e C05

A fala de Jô sobre a bancada podia dar a impressão de que haveria outra loja naquela visita. O texto de apoio agora explica que não há compras em Sabará. A linha de contexto mostra o efeito da escolha de sábado sobre a confiança de Nina em Betim quando a diferença é conhecida e não nula. O ensaio de Lia e a montagem de Jô permanecem na sua própria linha.

## D069 · Conferir a articulação antes de alterar um mapa
2026-12-20 · M04

Num par rápido de Sunshine, as duas entradas com 105 ms de intervalo têm espectros parecidos e o segundo quase não tem transiente agudo. Isso também acontece com uma articulação ligada. Os números sozinhos não identificam o instrumento ou justificam apagar o toque. O treino já permite comparar os dois gestos. Em Like a Stone, uma sustentação mais longa pode representar melhor o fim da subida nos níveis iniciais. Uma das alternativas muda ataques manuais. Os mapas permanecem como estão enquanto a diferença musical estiver em aberto. Ver [[Qualidade/Solos]].

## D070 · Uma posição da mão no mesmo instante de entrada
2026-12-20 · B17

Ao receber R1 e um L2 indevido no mesmo milissegundo, o juiz podia concluir o escudo com R1 antes de conhecer L2. Inverter a ordem fazia valer outro multiplicador. Na dificuldade Difícil, aos 28 s, uma ordem dava 400 pontos e bloqueio ao fim da frase, a outra dava 100 pontos e deixava passar a inversão. Ambas agora valem 400 pelos dedos certos, uma penalidade e nenhum escudo nesse ataque.

O cliente junta só novas pressões consecutivas do mesmo instante SDL, recebidas antes do mesmo avanço. Soltar a cor ainda pode ser um pull-off. Eventos separados por 1 ms ou já entregues ao juiz continuam distintos. A opção de esperar um quadro inteiro atrasaria a decisão e poderia ultrapassar a janela de um poder. O editor usa a mesma fila. O texto ERROU! evita culpar o tempo de quem bateu no instante certo e incluiu outra cor.

## D071 · Fechar o nocaute antes da recompensa da palhetada
2026-12-20 · B17

Era possível perder com dois pontos de desempenho no visor. Um erro eliminava o músico e a recompensa da palhetada elevava a barra já encerrada. O instante e a qualidade do toque são conservados para diagnóstico. Combo, ataque, brilho e ganho de desempenho só entram se o músico ainda puder tocar. O placar dá prioridade à eliminação. Uma recompensa realmente concluída antes do erro posterior permanece no histórico.

## D072 · Abrir a conta do acerto
2026-12-20 · C26

Na volta da bancada o dinheiro diminuía e o cachê permanecia igual. O recibo agora mostra quanto sobrou da ida a Betim e quanto foi gasto em peças. O valor de chegada já inclui o transporte. As peças vêm da diferença entre o acerto original e o saldo da mesa. Cancelar a revisão de uma peça mantém os números. A compra e o contrato continuam com confirmações separadas.

## D073 · Acompanhar o baixo com os olhos
2026-12-20 · P08

A guitarra de fundo sozinha não dizia quando o baixo parava. O detalhe das cordas usa dois quadros do instrumento já disponível. A mão ataca seis vezes conforme a gravação e descansa nos dois terceiros tempos. O título e a mão consultam a mesma leitura do áudio. F8 imobiliza a mão e mantém a indicação escrita. O aviso fica abaixo dos comandos do rodapé. Não há retrato novo de Lia.

## D074 · Dar uma resposta a Dário
2026-12-20 · C27

BH terminou e Nina mostrou o limite da comissão. Dário ainda quer representar a banda. O jogador pode dispensá-lo ou ouvir a ideia de procurar uma casa onde caiba o solo cortado. A confirmação começa em Voltar para que uma segunda pressão não decida por engano. O diálogo depende do recibo e de um gesto no resumo. A proposta não movimenta caixa nem assina data. O pedido de Jô ou da outra banda continua em seguida quando couber.

## D075 · Usar os julgamentos do duelo para orientar a resposta
2026-12-20 · B18

No Insano a resposta podia perder duas notas e continuar pedindo três acertos até o fim. A primeira proposta consultava apenas as cores tocadas. Uma tecla indevida pode encerrar um ataque no duelo mesmo quando o dedo certo ainda não chegou. O painel passou a consultar os ataques já julgados da resposta do jogador. O relógio da música indica o três vazio e o último instante em que ainda vale esperar. A janela adiantada do toque seguinte encerra esse aviso. Os pontos de desempenho continuam sujeitos ao fechamento da frase aos 74 s.

## D076 · Evitar que o próprio aviso induza um segundo toque
2026-12-20 · B19

Ao acertar L1 com antecedência, o visor ainda pedia a segunda nota. Insistir antes da batida podia anular o corte, com perda de carga. Durante a espera a mensagem confirma apenas que o comando chegou. A tela não pode saber de antemão se o ataque sobreviverá a outro botão indevido. Nenhum detalhe da reserva da rival aparece antes da hora.

## D077 · Deixar Nina separar a tomada
2026-12-20 · C28

Na garagem o jogador já podia comparar os dois arranjos, mas não conseguia dizer qual queria guardar. A etiqueta usa a versão da última tentativa concluída naquela sala. Recomeçar a curta, trocar para a integral ou interromper outra tomada preserva a escolha anterior. Só a segunda linha da revisão permite substituí-la. O primeiro teste de integração mostrou que o indicador de gravação ainda recebia o menu. Corrigimos o acesso para que ele use a tentativa do controlador que acompanha a música.

A etiqueta pertence ao ensaio. Nenhum arquivo é gravado ou enviado. A seleção da banda continua em aberto. Ao entrar na revisão ou voltar ao placar, a segunda confirmação do mesmo lote de comandos é descartada. A entrada na música permanece livre para a primeira nota.

## D078 · Nomear os ataques que encerram o Tremor
2026-12-20 · B20

A pista sinaliza o efeito nas bordas. A instrução anterior pedia notas marcadas que não existiam. Depois de conhecer o alvo, a prévia informa quantos ataques iniciais encurtam o efeito. O próprio julgamento decide se a meta ainda pode ser atingida. Se a primeira nota passar, o pedido vira **Siga a música**. O comportamento vale também com a força em zero.

## D079 · Distinguir o primeiro dedo do acorde completo
2026-12-20 · R04

Um Perfeito no primeiro dedo podia dar a impressão de que o acorde inteiro já tinha entrado. A indicação de progresso usa o espaço do último acerto enquanto houver uma única interpretação possível. Optamos por informar a contagem de cores. Duas notas próximas podem disputar o mesmo botão, o que tornaria uma sugestão de cor enganosa. O toque, o som, a pontuação individual e a penalidade por grupo continuam iguais. Ao compilar o teste de escudos, o nome escolhido para a função entrou em conflito com a simulação de palco. A função passou para o espaço de nomes da pista.

## D080 · Deixar claro o que falta na portaria
2026-12-20 · C29

O contrato informa o limite de 200 pessoas. A quantidade real depende dos canhotos. Entregar um lote vazio ao repertório equivaleria a confirmar que ninguém pagou. A prévia termina com Nina explicando a conferência, as cortesias e a versão integral de Asfalto. A viagem já foi paga e a saída encerra a visita. C19 continua aberto até que a origem da bilheteria e o vínculo com a data estejam definidos.
