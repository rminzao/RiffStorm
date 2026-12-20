# C07 · Migração da carreira v1 para v2

[[Projeto]] · [[Roadmap]] · [[Design/Garagem]] · [[Design/Duelo]] · [[Decisoes/Registro]] · [[Qualidade/Evidencias]]

**Contrato proposto.** A carreira jogável continua na versão 1. O ensaio em C++ calcula as consequências dos registros da garagem e do bar e permite comparar as duas opções de transporte. A projeção em itinerary.h trabalha em memória. A função de legacy.h abre a origem v1 só para leitura e coleta todos os eventos em uma única transação. O teste introduz uma gravação concorrente no WAL e verifica os bytes do banco e do diário antes e depois da leitura. Migrar os bancos e liberar o capítulo 2 são entregas posteriores.

## O que precisa sobreviver

A Fita Isolante sai de Contagem com o dinheiro ganho nos shows, a guitarra escolhida e a memória de como chamou a vizinhança. Se a banda acabar, o guitarrista ainda pode receber uma ligação de Jô. Por isso o músico, a banda e a carreira precisam de identidades independentes.

A origem de cada vaga é o arquivo `carreira.sqlite3` na pasta daquela banda. Na primeira, a pasta é `Perfil`. Nas outras duas, é `Perfil/Banda2` ou `Perfil/Banda3`. A migração confere o `application_id` igual a `0x52494646`, o `user_version` igual a 1, a integridade das páginas e a tabela `career_event`. O saldo da banda não vem de `perfil.json`. Preferências, calibração e recordes ficam intactos.

| Registro v1 | Significado preservado | Destino na v2 |
| --- | --- | --- |
| 1 | 1 para ensaiar, 2 para divulgar | Decisão de Contagem que Nina recorda no camarim |
| 2 | Percentual inteiro de 0 a 100 na garagem | Apresentação concluída e o cachê calculado pelas regras v1 |
| 3 | Compra opcional de R$ 150 antes do bar | Uma saída de caixa e a instalação do captador duplo |
| 4 | Percentual inteiro de 0 a 100 no bar | Apresentação concluída e o cachê do bar. A oferta de transporte ainda está aberta |

Ler os registros por ordem de `kind` e validar cada operação com `career::v1::apply`. Um banco v1 válido pode estar no início, na garagem, aguardando o bar com ou sem o captador, ou no fim do capítulo. Um arquivo de zero bytes não é uma vaga inicializada. Uma vaga sem arquivo fica vazia até o jogador escolher criá-la ou restaurá-la. Não preencher um evento ausente nem converter uma nota de 0% em derrota. A v1 só registra as apresentações concluídas.

## Identidade e escrita

| Dado | Contrato | Motivo |
| --- | --- | --- |
| Carreira | Gerar uma vez um UUID para `career_id` e persistir o vínculo com o lote de importação | Restaurar a mesma carreira conserva a identidade mesmo se mudar de pasta |
| Banda e protagonista | Gerar UUIDs distintos para `band_id` e `musician_id`. Registrar a formação e guardar quem assumiu cada acordo | Uma troca de formação não apaga a promessa feita pelo guitarrista |
| Personagens | Reservar chaves estáveis de roteiro para Nina, Jô Viana, Lia e Beto. O texto que aparece na tela pode mudar | Renomear personagens ou traduzir falas não desconecta seus vínculos |
| Evento | Usar uma chave única por carreira, cena e ação, com identificador de apresentação ou disputa quando aplicável. Salvar a ordem e a versão das regras | Uma confirmação repetida recupera o resultado já gravado. Outra escolha para a mesma chave exige recarregar |
| Caixa | Guardar centavos inteiros e uma movimentação por evento econômico. Converter reais da v1 multiplicando por 100 | O jogador não ganha duas vezes ao reabrir a carreira |
| Calendário | Guardar a cena, o local, o ano conhecido, a referência narrativa e a ordem das apresentações. Campos de data desconhecida ficam vazios | A data do computador não muda a ordem da turnê |

A v1 não distingue duas bandas que tomaram decisões idênticas. Importações independentes em vagas diferentes recebem identidades diferentes. A primeira importação grava a vaga de origem, os registros v1 em ordem, a versão das regras e os três identificadores no mesmo banco de destino. Na repetição, conferir essa proveniência antes de criar qualquer identidade. Se a origem mudou ou já há outra carreira v2 no destino, interromper e preservar os dois históricos.

Cada confirmação lê a versão atual da carreira dentro da transação de escrita. Conferir as identidades, a revisão anterior e o conteúdo da operação. Uma repetição idêntica não avança o relógio, não concede equipamento e não muda as relações. Efetivar juntos o evento e suas consequências. Recalcular o saldo pela soma dos lançamentos. Não criar um depósito adicional com o saldo final importado.

## Relógio da história

- A garagem e o Bar do Viaduto ficam em Contagem, MG, em 2006. O roteiro não fixa dia ou mês.
- Na calçada, às 00h40 após o bis, Beto oferece transporte. Quem deixa a caixa no bar recebe a promessa de abertura ao meio-dia de amanhã. Preservar a referência de tempo da fala.
- O encontro no galpão em Betim ocorre duas semanas depois do bis. Há uma abertura no sábado às dez e outra no domingo às 16h. O roteiro ainda precisa confirmar o período do sábado antes de converter essa fala para a escala de 24 horas.
- Só oferecer a revanche depois da derrota inicial, com os dois requisitos cumpridos. Devem ter passado três meses de calendário e ao menos quatro apresentações posteriores. Aguardar a definição das datas de referência para avaliar os meses. Contar shows distintos concluídos, excluindo treino e duelos.

## Escolhas do capítulo 2

| Momento | Dado a registrar | Efeito único |
| --- | --- | --- |
| Transporte | Perua ou guarda com Beto | A perua custa R$ 60 se houver saldo. Nina chega com o amplificador, a banda passa o som primeiro e pode ensaiar com a própria guitarra. O encontro com Jô fica para o camarim |
| Retirada da caixa | Encontro com Jô e resposta à oferta | Guardar com Beto preserva o caixa. Aceitar o amplificador de Jô cria o compromisso de carregar o equipamento. Uma oferta sem resposta não gera dívida |
| Camarim | Promessa ou pedido para tocar com Lia | Nina testemunha a promessa de deixar o sábado para Jô. O ensaio com Lia mantém os dois horários em aberto |
| Duelo | Resultado, escolha de horário e projeto de pedal | Confirmar na mesma transação. A primeira vitória, inclusive na revanche, libera o projeto uma vez. A disputa não paga cachê |
| Vitória e sábado de Jô | Indicação para Divinópolis e destino da promessa | Lia estreia. A banda toca domingo. Cumprir a promessa acrescenta 5 de confiança de Nina |
| Vitória e sábado da banda | Presença de substituto, indicação e acordo | Sem promessa, Beto oferece Sete Lagoas. Se a promessa foi quebrada, Nina perde 10 de confiança, Jô retira a indicação e Lia pede o próximo acordo por escrito |
| Derrota | Jô escolhe sábado e a banda toca domingo | Encerrar a promessa sem dívida e apresentar a opção de revanche |
| Abertura concluída | Um identificador de show por contrato | Na proposta, sábado paga R$ 360 e 8 de reputação. Domingo paga R$ 220 e 3. Só pagar após tocar |
| Saída | Ajuda, entrevista ou favor pendente | Ajudar com o empréstimo libera a bancada e consome o horário da rádio. Ir à entrevista dá 3 de reputação e adia a ajuda. Sem empréstimo, rádio e bancada ficam disponíveis |
| Reencontro | Montagem do palco, revanche ou conversa com Lia | Cumprir a ajuda libera a bancada. Vitória na revanche libera um convite com Lia. Nova derrota libera o ensaio gravado. Conservar o horário, o resultado inicial e a reação de Nina |

Guardar cada variação da confiança de Nina separada do entrosamento da banda. Guardar a relação com Jô por fatos como encontro, oferta, empréstimo, favor cumprido e indicação. A v1 não informa uma nota inicial de confiança, uma amizade com Jô ou a existência de dívida. Não inventar esses valores.

## Publicação reversível

1. Fixar a vaga e impedir novas gravações da aplicação durante a troca. Validar caminhos, inclusive ancestrais e arquivos de transação. Recusar links, junções e arquivos auxiliares órfãos.
2. Abrir a v1 existente para leitura. Usar o backup online do SQLite para criar uma fotografia consistente em pasta exclusiva no mesmo volume. Incluir transações já confirmadas no WAL e excluir alterações pendentes. Conservar o primário e todos os marcos v1.
3. Construir um banco independente de versão 2 em área temporária. Validar sequência, chaves estrangeiras, unicidade dos lançamentos e integridade. Fechar, reabrir e comparar escolha, etapa, caixa, reputação, entrosamento, guitarra, último cachê e último percentual com a v1.
4. Publicar como `carreira-v2.sqlite3` na mesma vaga com renomeação sem substituição. Separar futuras cópias v2 das cópias v1. Só ativar o novo leitor após a verificação de reabertura. Se a publicação for interrompida, reconhecer o destino já concluído pela proveniência ou manter a v1 ativa.
5. Para voltar, selecionar explicitamente a v1 preservada. A v2 permanece arquivada com as decisões novas. Não tentar compactar o capítulo 2 nos quatro eventos do capítulo 1. Se as duas linhas avançarem separadamente, conservar ambas e impedir fusão silenciosa.

## Ensaio de aceite

Usar apenas arquivos descartáveis em diretório exclusivo do teste no disco E. Comparar os originais antes e depois de cada tentativa. Excluir somente o que o teste criou, após fechar as conexões.

- [ ] Importar cada etapa válida, ambas as decisões, o captador opcional e duas vagas com os mesmos registros. Verificar identidades independentes e a mesma identidade após repetição.
- [ ] Ensaiar com WAL ativo e uma transação pendente. Reabrir a fotografia, conferir os registros confirmados e comparar a origem preservada.
- [ ] Interromper antes da confirmação, após a confirmação e antes da ativação. Repetir a operação e voltar à v1. Nenhuma etapa deve pagar, comprar ou avançar duas vezes.
- [ ] Recusar origem ausente, arquivo vazio ou truncado, versão futura, marca de outro aplicativo, pasta bloqueada, destino ocupado e vínculos para outra banda. Conservar os arquivos existentes.
- [ ] Reabrir antes e depois da escolha de transporte, do acordo, do duelo, do pagamento da abertura e da revanche. Conferir calendário, caixa, equipamento e a memória das personagens.

**Exemplo de conferência.** Ensaiar, tocar 80% na garagem, comprar o captador e tocar 90% no bar produz R$ 180, menos R$ 150, mais R$ 599. A banda fecha com R$ 629, reputação 32 e entrosamento 75. Na prévia a perua deixa R$ 569 e guardar com Beto mantém R$ 629. Os R$ 789 do caminho de domingo só existem depois da apresentação de R$ 220.

## Retomada em pasta de ensaio

O teste career.migration grava bancos descartáveis de extensão .trial por meio de src/career/migration.h. Um processo reserva a pasta e entrega sua identidade a três execuções auxiliares. A primeira interrompe antes de confirmar a transação. A segunda confirma e sai antes de devolver o relatório. A terceira repete a importação e compara as identidades, os eventos, o saldo e os bytes dos arquivos de origem e destino. Só o processo que criou a pasta limpa seus arquivos verificados. Versões trocadas e marcadores inconsistentes são recusados.

Os processos terminam de forma controlada. Ainda faltam testar as interrupções do sistema, a publicação fora do ambiente descartável e a reversão da ativação. A build jogável usa o formato v1. Não existe atualização automática do perfil do jogador nesta etapa.

## Limite do ensaio em C++

`src/career/itinerary.h` projeta os quatro marcos antigos, a oferta de transporte e as condições da passagem de som. `tests/career_itinerary.cpp` cobre essa projeção em memória. A validação do histórico importado aceita apenas os quatro eventos v1 e quantias em reais inteiros. Para registrar bilheteria, o livro da etapa seguinte precisa suportar centavos. Exemplo de teste obrigatório, 133 ingressos a R$ 2,50 dão R$ 332,50. O teste de encerramento do supervisor já distingue uma reserva R07T de uma conversão RIFF confirmada. Para adotar uma reserva, o processo sucessor precisa do comprovante, da cópia consolidada input-v1.trial e dos caminhos originais. A preparação transfere a responsabilidade de limpeza ao teste. A retomada recusa um arquivo auxiliar inesperado e não tenta consertá-lo.

O cenário usa encerramento controlado de processos. Uma queda do sistema operacional com o diário aberto, uma falha de disco e a publicação do novo formato fora da pasta de ensaio continuam sem validação. Ver [[Decisoes/Registro]].

Ajustes pendentes de balanceamento incluem os limites da confiança, os efeitos de amizade, os cachês e pontos de reputação das aberturas, os preços propostos de R$ 90 pelo pedal e R$ 25 pelo conector e o impacto musical dos itens. O custo de R$ 60 da perua é a referência do roteiro para este ensaio. Nenhum desses ajustes recalcula a economia v1.

## Histórico do ensaio de Betim

A prévia da carreira no executável lê a lógica v1 e conserva a visita em memória. O teste de banco é separado. Em src/career, betim_events.h reproduz os comandos e compara os saldos. betim_recap.h reconstitui os seis eventos de uma visita concluída. betim_trial.h usa somente a reserva de teste da origem consolidada e o relatório da importação. O vínculo inclui carreira, banda, músico, vaga e histórico. A leitura e a escrita comparam a revisão e usam uma transação por conexão. Não reaplicar o saldo do bar como novo depósito.

O calendário em betim_calendar.h recebe datas da campanha. Os dados da história incluem apresentações concluídas e outros eventos identificados, na ordem em que ocorreram. A produção da agenda e a integração com as viagens futuras ainda estão em aberto. A ativação de uma versão nova no perfil exige conservar e validar os mecanismos de recuperação da v1.

## Reabertura da bancada e da viagem

O teste career.betim_table_trial usa somente arquivos .trial. A partir do sexto evento confirmado, Controller::resume confere a origem da abertura, os comandos seguintes e o estágio do contrato. A reabertura não repete compras. O controlador de viagem aceita o contrato ou uma partida já feita. Depois do recebimento ele recusa a história, pois a data já passou.

Em career.betim_departure_trial, a gravação de 133 pagantes sobrevive à reabertura. A tentativa concorrente com 132 é recusada. Repetir a despesa original depois do acerto devolve o estado atual sem regravar o livro. Esse teste encerra o show com dados fornecidos pela própria prova. O jogo só chega ao local. O esquema de eventos e os bancos da versão 1 permanecem intactos.

## O que o livro atual não permite deduzir

A sessão de festival compara a viagem e a ordem dos eventos. O evento de reencontro antes de receber pelo festival identifica a montagem da tarde com Jô. Depois de receber, pode indicar que a banda quitou o favor em Sabará. A passagem extra precisa do Record de festival. Nunca usar a ausência de reencontro como prova de um ensaio com Lia.

O ensaio de acerto compartilha um comprovante de conclusão entre as instâncias que disputam o pagamento. Em memória, ele diferencia até duas listas distintas de 133 ingressos. Um registro de 133 pagantes no livro atual não identifica os canhotos nem as cortesias. Ligar o pagamento ao cliente exige vincular a sessão à apresentação concluída e guardar os dados necessários para uma nova abertura.

### Provas de identidade e reabertura

contract_memory.h compara a vaga, a identidade da banda e da viagem e os eventos da origem até a partida. contract_archive.h testa uma representação em memória das lembranças. A versão desse texto é independente da versão do banco de carreira. Na carga, o relatório e a história vêm de fontes verificadas pelo chamador. Para julgar reenvios de mesma receita, compare também com a evidência de portaria já confirmada.

O ensaio ainda começa em um Plan da v1. Não aplique a migração ao perfil. Ainda faltam transação comum entre história e evidência e cópia restaurável. A trava do comprovante em memória cobre concorrência dentro de um mesmo processo.

### Interrupção e cronologia em cópias de teste

Em contract_trial_interruption, um processo auxiliar abre uma transação em slot-1.trial de uma pasta de teste isolada e termina antes da confirmação. A prova exige que a cópia e o diário conservem seus bytes e que o outro slot continue íntegro. É proibido apagar o diário para forçar a reabertura.

contract_timeline projeta o plano da primeira etapa ou o histórico de Betim com um registro opcional do festival. O local de uma ajuda só aparece se estiver documentado. Depois de reabrir a cópia, uma passagem independente precisa ser fornecida de novo. Mesmas escolhas e mesmo caixa não identificam uma banda. Compare os identificadores da banda, da pessoa e da viagem no arquivo antes de usar a evidência.

### Recuperação da evidência do festival

A prova contract_archive_identity exige três identidades e duas vagas. Mesmo que a posição de dez decisões, o recibo e o caixa sejam idênticos, a lembrança só pode ser lida com o relatório reaberto da mesma origem e a primeira confirmação. Em contract_atomic_trial, interromper a segunda gravação deixa uma lacuna. A prova conjunta usa o SQLite de uma cópia descartável e não é um migrador.

Um teste local fora da distribuição verificou que as fotografias do banco preservam as linhas e as escolhas. Ao trocar a identidade física, a conferência da reserva recusa a retomada. O procedimento de restauração precisa verificar novamente a origem, a revisão e a lembrança numa nova reserva. Não retirar a verificação de identidade para aceitar o arquivo.
