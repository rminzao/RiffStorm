# Integração e reprodução

[[Projeto]] · [[Decisoes/Registro]] · [[Qualidade/Evidencias]]

## Repositório e pastas locais

O repositório contém src para C++, clients/unity para a cena, tests para regressão, charts para mapas sem gravações, assets para os recursos da demo e tools para utilitários. A documentação de produção vive em studio/obsidian/RiffStorm. O diretório pai recebe as pastas build, cache, local, play, tools e work. Nunca misture o instalador com a pasta de jogo de uma pessoa.

O aplicativo principal é RiffStorm.exe. RiffStormEditor.exe roda separadamente. O ensaio em Unity é RiffStormStage.exe com o argumento --demo. O atalho Tocar-Asfalto.cmd faz essa chamada dentro de Palco-Unity. A execução sem argumento abre só a apresentação de palco.

## Tempo, entrada e áudio

O relógio do jogo usa a posição de leitura da faixa em amostras, convertida a milissegundos. A fila de entrada calcula a idade do evento SDL, preserva pressionamentos e solturas na ordem e combina teclado e controle por cor. O quadro termina com uma fotografia das teclas físicas. A posição da pista usa o ajuste de vídeo. O acerto usa o ajuste de áudio. Cada nota contém o instante em ms, a coluna de zero a quatro e a duração em ms. O quarto campo opcional do editor e do jogo SDL é 1 para hammer-on e 2 para pull-off. A ausência de marcação ou 0 indica toque comum. Um acorde compartilha o instante.

O importador local procura IA/.venv/Scripts/python.exe. O modelo htdemucs_6s recebe áudio estéreo, extrai a guitarra e gera cinco mapas. O arquivo faixa.json é publicado ao fim. Confira o procedimento de seleção de âncoras em tools/charts/README.md. A gravação e o mapa precisam ser da mesma edição da música.

## Carreiras independentes

Na primeira vaga, preserve Perfil/carreira.sqlite3. As vagas seguintes guardam o banco em Perfil/Banda2 e Perfil/Banda3. O valor carreiraAtiva de perfil.json escolhe a vaga. As preferências continuam compartilhadas. Em Backups, os marcos registram decisão, garagem, captador e bar. A restauração mantém bancos existentes intactos. Uma cópia local no mesmo disco só cobre alguns tipos de perda.

## Ponte do palco

RiffRhythm é uma DLL x64 com interface C. rs_create copia as triplas e mantém os índices originais. rs_step recebe ms crescentes e uma máscara com cinco bits. rs_state distingue pendente, acertada e perdida. rs_score e rs_combo consultam a sessão. Liberar uma vez com rs_destroy. O palco usa modo de ensaio sem eliminação e o relógio do AudioSource. O jogo completo continua no SDL.

Abra clients/unity no Unity Hub com o editor 6000.3.29f1. A opção RiffStorm → Preparar garagem cria a cena na primeira importação. O procedimento em tools/unity/README.md inclui build, PCM e captura. O lote deve usar um único perfil temporário consistente, com LOCALAPPDATA sob USERPROFILE/AppData/Local. Um perfil isolado precisa de licença válida reconhecida pelo editor. A configuração, a identidade do usuário e os arquivos de licença ficam fora do Git.

## Verificação da entrega

Execute na raiz do repositório, com Visual Studio 2022, CMake e Python 3.10 ou mais recente. O diretório de build abaixo é irmão do repositório.

```powershell
cmake -S . -B ../build/win -G "Visual Studio 17 2022" -A x64
cmake --build ../build/win --config Release -- /m:2 /nr:false
ctest --test-dir ../build/win -C Release --output-on-failure
../build/win/bin/Release/library_test.exe ../play/RiffStorm-2.0
python -B tools/studio/vault.py
```

Com RIFF_KEEP_SMOKE=ON na configuração do CMake, uma execução mantém as capturas para revisão. O padrão exclui a cópia de teste em caso de sucesso. O teste de biblioteca pessoal é local e distinto da demo em CI. Use CMake install somente com destino vazio. Em uma instalação usada, atualize só os binários e os mapas cuja origem ainda coincida com a versão anterior.

## Atualização do cofre

Acrescente uma seção no Registro com o próximo código D seguido de três algarismos, data, motivo, alternativa, consequência e como validar. Registre mudanças de rumo sem apagar a decisão anterior. Uma tarefa no Roadmap começa com a caixa de seleção, uma letra, dois algarismos, um ponto central, o responsável, ponto e o objetivo. Mantenha um link para cada nova nota a partir de Projeto ou de uma nota já conectada.

O comando `python -B tools/studio/vault.py --write` reconstrói somente o Painel e confere links, títulos e arquivos órfãos. O hook opcional em tools/git-hooks/pre-commit faz isso nos commits do cofre. Ative no clone desejado com `git config --local core.hooksPath tools/git-hooks` se ele não tiver outros hooks. Defina riffstorm.python localmente se Python não estiver no PATH. O hook nunca adiciona textos manuais ao índice. A justificativa de cada mudança é escrita pelo responsável, com revisão de integração.

## Betim e o primeiro contrato

- **Dois arranjos.** O ensaio de 82 segundos é o único que aparece em Jogar e em Carreira. A grade de 152 segundos passa por checkRehearsalChart com Arrangement::Stage. A função roundChart entrega apenas os quatro ciclos aos juízes de Match. As notas a partir de 144.000 ms pertencem ao desempate, analisado por compareCoda ao completar 152.000 ms. Ver [[Design/Duelo]].
- **Uma história.** itinerary::Plan reconstitui a viagem. A projeção career::betim::Visit conserva o saldo em centavos e fornece à classe booking::Date as ofertas para a próxima cidade. O adaptador VisitSequence controla apenas a cena curta. Ele recebe o horário do áudio e o resultado de Match. O cliente SDL abre a visita em memória a partir do último marco do bar. A mesa de [[Design/PrimeiroContrato]] abre após o acerto. Após a chegada, Divinópolis abre a escolha da passagem de som. BH e Divinópolis abrem o repertório do contrato e seguem para Sabará depois de tocar e conferir o acerto.
- **Abertura.** Os controles de cena podem pular falas e devem parar nas escolhas. A decisão de saída aguarda o resultado de uma abertura separada. A chamada finishOpening exige que essa apresentação tenha sido concluída. Em src/game/betim_preview.h a sequência conserva o pedido de saída enquanto o jogador toca Asfalto. O fim da faixa sem eliminação confirma o pagamento. A volta ao capítulo 1 descarta a visita.

- **Após o show.** tour::table::Controller usa recap::evidence para verificar a visita. workshop::preview fornece saldo e disponibilidade sem despesa. As compras, recusas e assinaturas seguem por workshop::confirm. tour::departure::Controller recebe o histórico final e registra apenas a partida. O cliente não chama settle na chegada.
- **Palhetada extra.** Em src/battle, variation_replay.h prepara pressões de Jô em lacunas e variation_input.h filtra os botões físicos antes de acionar a sessão do mapa. Match expõe extraNote, lastExtra e extraAvailable. A pista usa a mesma posição calibrada das outras notas. A pausa processa eventos anteriores inclusive no quadro da palhetada.
- **Corda rompida.** StringEffect recebe os resultados de Groups depois de cada avanço, com o alvo já defendido no corte de prévia. O cliente habilita o efeito só com a guitarra isolada. Sound::stringEffect publica o intervalo do jogador sob a trava de áudio. GuitarBus::tone acompanha uma posição por quadro estéreo. O aviso é consultado por lado, mesmo depois que o poder deixa de aparecer no cabeçalho principal.

- **Bilheteria.** tour::sete::Preview é descartada ao sair da consulta. O recebimento em Sete exige uma cópia dos canhotos de career::sete::Gate e o comprovante de conclusão. A portaria ainda depende de uma fonte de público no jogo.
- **Festival.** A sessão de Divinópolis em src/career/festival_session.h associa a origem a uma escolha. tour::festival::Menu cuida da revisão. O caminho de saída descarta o ensaio. O camarim em Sabará usa a lembrança para reconhecer a passagem com Lia.

### Encerramento do ataque e dos cortes musicais

Duel::advance confere uma vez a passagem pelo instante do roubo. A mesma função de cálculo em src/battle/charge_rules.h atende à projeção de custo e à resolução. O painel mostra só valores públicos. Testes separados verificam o posicionamento em duas e quatro rodadas, com o roubo habilitado explicitamente no cliente curto.

A verificação de contrato usa os dois instrumentais do jogo. tools/charts/betim.py concentra os metadados da faixa para que o teste de mapas rode sem o sintetizador. O teste isolado de C19 recebe somente os mapas. Ele não consulta a pasta do jogador nem exporta gravações. Para comparar os cortes à instalação local, os executáveis contract_arrangement_maps_test e contract_playthrough_timing_test também aceitam o caminho de Musicas.

### Do repertório à ajuda em Sabará

O controlador tour::contract::Visit recebe o histórico depois de viajar. Em Divinópolis leva ainda o Record da decisão. Prepare o áudio de cada faixa com arrangement::prepare e conserve o identificador da tentativa até o resultado. Reiniciar invalida o identificador antigo. O seletor confere os IDs de ambas as músicas em BH antes da primeira nota.

O acerto em tour::settlement::Controller separa revisão de confirmação. O roteiro de Sabará usa Visit::history depois de receber. A tela seguinte usa sabara::Menu::history depois de ajudar Jô. A missão da fita começa na volta a Contagem e não usa esse acerto. Os cortes usam em memória as versões originais de Asfalto e Deixa o três vazio. Arquivos incompatíveis continuam disponíveis para revisão no editor.

### Tomadas de Asfalto

Em betim_preview.h, o caminho Declined abre Tape e depois Take. Cada tentativa refaz o catálogo e usa play com o corte escolhido. Só após bind a ficha chega ao HUD. Ao trocar, cancelar ou falhar na leitura, tapeCard restaura a seleção e reconstrói o catálogo. Se a faixa estiver ausente, a única linha sai da visita.

Em jogo.cpp, processe treino antes da entrega da tomada. O término da fita passa por garage::Controller::report antes de qualquer gravação de recorde ou acerto. Para repetir, use uma ficha nova e uma nova geração da Session. A geração não muda ao tocar, pausar ou retomar. As provas ficam em garage_take_edges, garage_take_maps e career.visit_smoke.

### Interrupção do ataque de Jô

A prévia ativa o último parâmetro de battle::Match. Em cada ataque de Jô o planejador procura as duas palhetadas e confere a distância até a defesa. Match::nextStep inclui o limite de reserva, as notas e os primeiros instantes de erro. Depois de Groups::advance, a tentativa lê o lote dos dois lados. Duel::settleCut aplica o resultado uma única vez. O HUD consulta o resultado e não altera cargas.

Para reproduzir a falha de foco, dispare a pausa com idade de 1.250 ms quando o áudio estiver em 26.250 ms, com o último julgamento em 25.000 ms e ajuste de tempo zero. input::duelPause deve parar em 25.000 ms. Ao voltar, Match::resume recebe o estado atual de LaneEvents. Esse tratamento é específico do duelo na velocidade normal.

## Projeção e recuperação

- Em workshop_budget.h, budget recebe o Board atual e uma ação de peça. A ausência de uma cidade difere de um transporte gratuito. O painel consulta o modelo sem emitir comandos.
- Em battle/match.h, a opção de Improviso exige planos válidos de recuperação e corte. O plano usa os grupos existentes na música. A ordem do seletor preserva os atalhos de Roubo, Palhetada extra e Corda rompida.
- A IA usa improv_choice.h na confirmação. A intenção de corte de Jô permanece privada até os dois julgamentos. O cartão de corte consulta a presença da tentativa mesmo se a interrupção já limpou o poder ativo.
- A partida aplica o ganho em 74.000 ms. A interface lê o resultado e sai 1,6 s depois. Os testes também carregam a formação longa de laboratório. A lista pública continua usando a gravação curta.

## Passagem opcional de Sabará

A tela de resumo recebe a mesma visita e o registro de Divinópolis que já foram aceitos para a conversa. A consulta de sabara_entry.h separa o pedido de acordo, a presença do pedal e a origem da lembrança. Com passagem confirmada, o cliente procura Producao/Betim/baixo.flac e usa a mixagem original da faixa Betim. Arquivos ausentes ou incompatíveis preservam o restante da conversa.

O cliente lê 154.350 quadros de baixo e 110.250 da mixagem por busca em FLAC estéreo PCM24 a 44.100 Hz. Confere o identificador do áudio em STREAMINFO e SHA-256 das duas janelas decodificadas. O comando de produção tools/analysis/lia_entry.py recebe a faixa, cinco mapas, mixagem, guitarra, baixo e bateria. Use o Python de áudio configurado em RIFF_AUDIO_PYTHON. Nenhum desses FLAC é carregado no repositório.

O teste público audio.lia_reprise usa uma música incompatível e arquivos ausentes. Para comparar com a produção, execute lia_reprise_audio_test com os caminhos do baixo, mixagem e Asfalto nessa ordem. No teste de visita isolada, os parâmetros --visit, --song e --bass de tests/analysis/duel_smoke.py aceitam a pasta de Betim e o arquivo de baixo. O diretório descartável recebe as cópias. A saída da escuta devolve o cursor ao segundo botão do resumo. O teste sem baixo continua cobrindo a instalação mínima.

## Planos de leitura no duelo

A partida prepara GuardPlans e RiffPlans com a grade do nível escolhido. A pista recebe guardMarks e o painel recebe guardLost e riffCall. O desenho só consulta as notas planejadas e o estado público do julgamento. A prova comparativa lê um dos dois jogos repetidamente, inclusive em pausa, e deixa o outro avançar com a mesma sequência de comandos. Ambos devem manter o mesmo resultado, os mesmos receptores e as mesmas cargas.

## Entradas e palco na visita

LaneEvents usa o horário bruto do evento antes de qualquer arredondamento de velocidade ou compensação de áudio. O campo press guarda a procedência da última mudança e impede que uma soltura ou uma entrada sintética participe de um acorde por acidente. A última leitura física continua obrigatória. Tanto o jogo quanto a prévia do editor consomem a fila. Ao atualizar esta versão local, confira os dois executáveis.

Na escuta de Lia os dois recortes vêm das células iniciais da primeira fileira de baixo.png. A posição da mão usa 125 ms em cada ataque, em 0, 500, 1.500, 1.750, 2.000 e 3.500 ms do trecho. A implantação mantém o título e o botão se a arte faltar. A prévia reserva os últimos 56 pixels verticais para avisos.

A conversa de Dário só aceita o histórico de BH com acerto. A confirmação do resumo abre o controlador local. Saída, recusa ou conversa concluída chamam a mesma continuação que consulta o favor e o cabo. Não há escrita de contrato nesta etapa.

## Estados de resposta e de acorde

O indicador da resposta lê replySettled do jogador e replyHits do duelo. Uma tecla indevida pode invalidar um grupo ainda que uma das cores tenha recebido pontos. Match::cutPending apenas observa a janela de um corte reservado. A contagem do Tremor usa a mesma fonte dos ataques efetivamente julgados. As consultas não conhecem as próximas entradas da rival.

Session::partialChord recebe tempo do juiz. A pista aplica o adiantamento visual apenas às notas. O aviso aparece durante um acerto comum e some ao completar, expirar ou perder a interpretação inequívoca do grupo. Som, efeitos de erro e Palhetada extra têm precedência sobre a contagem.

Na garagem, garage::label::Menu mantém o controlador de gravação e o corte separado. O pedido de revisão é elegível somente após o fim lógico de uma execução válida. A revisão não recebe uma tentativa fornecida pela interface. O início de outro trecho exige uma nova execução. A troca de painel em ambos os sentidos consome a confirmação duplicada do lote, preservando o caminho até a primeira nota da música.
