# Caderno de criação

[[Projeto]] · [[Roadmap]] · [[Decisoes/Registro]]

Arquivo das propostas de design. As decisões vigentes e as entregas verificadas ficam no registro e no roteiro de produção.

## 1. Ritmo, acordes e esteira

O acerto deve ser mais fácil de registrar. Errar continua tendo consequência. As mudanças abaixo estão em discussão.

### Ritmo

- Alinhar o centro dos botões à linha branca usada na calibração.
- Oferecer a Ajuda de Ritmo nos cinco níveis, com opção de desligar. A proposta inicial é deixá-la ligada.
- No Expert, testar estas faixas antes e depois do tempo ideal. Os pontos são por nota, antes do multiplicador.

| Diferença | Resultado | Pontos | Combo |
| --- | --- | ---: | --- |
| Até 35 ms | Perfeito | 100 | Mantém |
| De 36 a 85 ms | Boa | 70 | Mantém |
| De 86 a 130 ms, com ajuda | Quase | 40 | Mantém |
| Fora da faixa ativa | Erro | 0 | Quebra |

Cada toque vale para uma única nota da mesma cor. Se houver duas candidatas, vale a mais próxima.

### Acordes e punições

- Aceitar pequenas diferenças entre os dedos. Testar até 70 ms entre o primeiro e o último botão do acorde, sem restringir acertos que o jogo já aceita.
- Se o jogador acertar só duas de três notas, manter os pontos das duas. Quando a terceira passar, quebrar o combo e descontar desempenho uma vez.
- Se o acorde inteiro passar, aplicar uma única punição.
- Punir o botão errado uma vez. Evitar cobrar de novo quando a nota correspondente passar.

### Teste com o DualSense

Comparar acordes de L1 e R1 com acordes que usam L2 ou R2. Hoje os gatilhos registram o toque acima de cerca de 23% da escala de leitura. Verificar se isso atrapalha antes de mudar a sensibilidade.

## 2. Sequências de botões

**Objetivo combinado** — O jogador deve conseguir aprender um riff e tocá-lo de memória quando ele voltar na música. A sequência de botões precisa acompanhar o que se ouve na guitarra.

### Trechos para comparar

- **Sunshine of Your Love, Expert, 2:26,856 a 2:27,345.** O analisador estima a mesma altura nos quatro ataques. A regra que evita repetições rápidas transforma a sequência em R2 → X → R2 → X. Ouvir a guitarra isolada e comparar com repetir R2.
- **Like a Stone, solo a partir de 3:03,693.** A sequência foi escrita à mão. No Insano, a subida passa por L2 → L1 → R1 → R2 → X. No Expert, a retirada do R2 cria um salto de R1 para X. Revisar como a frase fica em cada nível.

### Critérios para revisar os mapas

- Na mesma dificuldade, repetir a sequência de botões sempre que o riff voltar igual.
- Manter o mesmo botão nas palhetadas que repetem uma nota. Nos solos, acompanhar as subidas e descidas da melodia.
- Dar posições consistentes aos acordes. Testar no DualSense se os dedos conseguem chegar ao acorde e sair dele para a próxima nota com conforto.
- Revisar cada um dos cinco níveis separadamente. Conferir se retirar notas criou saltos estranhos e preservar os tempos dos ataques que já estão certos.

## 3. Esteira e efeitos de palco

**Proposta em discussão.** Refazer a renderização da esteira para dar a sensação de olhar ao longo do braço de uma guitarra, com a pegada dos jogos de ritmo do PS2. Preservar o palco, os músicos e os painéis laterais do RiffStorm.



### 3.1. Perspectiva e profundidade

- Estreitar um pouco a base e alongar a parte visível da pista para o jogador enxergar a sequência com antecedência.
- Usar uma perspectiva 3D em que as notas ganhem tamanho de forma natural à medida que se aproximam.
- Suavizar a entrada das notas no horizonte com uma transição gradual de opacidade.

### 3.2. Velocidade visual

Pela curva atual, a nota se move na tela cerca de três vezes mais rápido ao cruzar a linha de acerto do que ao surgir no horizonte. Testar uma aceleração mais suave para o jogador conseguir prever a chegada da nota. Preservar a profundidade, o andamento da música e os tempos de acerto do mapa.

### 3.3. Formato das notas

- Dar volume às notas com um formato circular que a perspectiva achata.
- Usar base metálica escura, centro colorido com reflexo, contorno branco bem definido e sombra sobre a pista.
- Dar às notas especiais uma marca visual própria, mantendo a cor do botão fácil de reconhecer.

### 3.4. Botões e linha de acerto

- Fazer a linha passar pelo centro dos cinco botões. A nota deve se encaixar no alvo quando cruza a linha, como na calibração.
- Animar o botão afundando ao pressionar e voltando ao soltar, mesmo sem uma nota chegando. Assim dá para ver que o jogo recebeu o comando.
- Fazer a chama e as faíscas saírem do ponto de encaixe da nota.

### 3.5. Textura, cordas e trastes

- Testar madeira escura envelhecida, bordas metálicas, cordas discretas e gravuras de caveiras, raios e outros ornamentos.
- Sincronizar os trastes com as batidas da gravação. Conferir o início da marcação e as variações de andamento ao longo da faixa.
- **Trecho de referência** — No primeiro refrão de *Like a Stone*, alguns ataques do mapa Expert ficam a mais de 150 ms da linha de batida mais próxima. Ouvir o trecho junto com a grade antes de decidir o que ajustar.

### 3.6. Efeitos de acerto, erro e combo

| Ação | Resposta visual proposta |
| --- | --- |
| Acertar uma nota | Pequena explosão de fogo no botão |
| Segurar uma nota | Chama contínua e corda vibrando |
| Deixar uma nota passar | A nota perde o brilho e segue além do botão |
| Chegar a 2× | Pequenas faíscas |
| Chegar a 4× | Bordas incandescentes |
| Ativar o poder | Eletricidade azul percorrendo a pista |

Tirar o aviso **PERFEITO!** do centro da esteira. Manter a região acima dos botões livre para ler a próxima nota, inclusive em solos rápidos.

### 3.7. Notas sustentadas e alavanca de distorção

- Desenhar uma cauda luminosa que acompanhe a perspectiva da pista e afine em direção ao horizonte.
- Animar pequenas ondas na cauda enquanto o jogador segura a nota. Fazer as ondas reagirem ao movimento do analógico que controla a distorção da guitarra.

### Skins desbloqueáveis

Explorar visuais de esteira que o jogador libera conforme joga. Entre as ideias estão madeira clássica, metal enferrujado, caveiras, lava e relâmpagos. Manter a mesma posição de acerto e a mesma legibilidade em todas as skins.

### Antes de programar

Preparar, quando solicitado, três conceitos visuais da esteira dentro da tela atual do RiffStorm. Usar o mesmo trecho da música nos três para comparar profundidade, leitura das próximas notas e encaixe nos botões. Escolher a direção visual em conjunto.

## 4. Imersão na guitarra com hammer-ons e pull-offs

**Objetivo** — Fazer os dedos acompanharem a frase da guitarra. Em trechos marcados do solo, o jogador pode subir pelas notas apertando botões e descer soltando os dedos no ritmo.

### Como tocar no DualSense

| Nota | Movimento | Técnica |
| --- | --- | --- |
| 🔴 Vermelha | Apertar L1 e manter pressionado | Início da frase |
| 🟡 Amarela | Apertar R1 mantendo L1 | Hammer-on |
| 🔵 Azul | Apertar R2 mantendo L1 e R1 | Hammer-on |
| 🟡 Amarela | Soltar R2 no tempo da nota, mantendo R1 e L1 | Pull-off |
| 🔴 Vermelha | Soltar R1 no tempo da nota, mantendo L1 | Pull-off |

Para repetir a subida e a descida, manter L1 pressionado e repetir os últimos quatro movimentos.

### Regras propostas

- Marcar as notas especiais com o miolo branco brilhante. Usar a técnica apenas nas sequências indicadas no mapa.
- Exigir o acerto da primeira nota para iniciar a sequência. Um erro interrompe a sequência especial.
- No pull-off, a soltura precisa acontecer dentro da janela de acerto e o botão da nota de destino precisa estar pressionado. Manter um botão apertado por si só não dá acerto.
- Permitir que o jogador continue tocando cada nota com um novo toque, como já faz hoje.
- Testar a introdução de *Thunderstruck* para avaliar se os movimentos acompanham o riff e ficam confortáveis no DualSense.

## 5. Som da guitarra e reação da banda

**Prioridade para o jogo atual** — Dar destaque claro à guitarra no combo 4× e aumentar bastante seu volume quando o jogador ativar o Poder. A diferença precisa ser perceptível até para quem já estava no 4×.

### 5.1. Como a guitarra acompanha o desempenho

| Situação | Mixagem proposta |
| --- | --- |
| 1× | Mixagem original da gravação |
| 2× | Guitarra ligeiramente mais presente |
| 3× | Mais presença e brilho |
| 4× | Guitarra em primeiro plano, com aumento perceptível de volume |
| Poder ativado | Guitarra bem mais alta e encorpada, com ambiência de arena e a plateia vibrando |

Ao terminar o Poder, voltar suavemente à mixagem do combo atual. Testar as transições em fones e caixas de som para evitar distorção e manter o restante da banda audível.

### 5.2. Sons de erro

| Ação | Resposta sonora proposta |
| --- | --- |
| Apertar o botão errado | Som curto de corda desafinada |
| Deixar uma nota passar | Abafamento da guitarra |
| Soltar uma nota longa antes da hora | Som de corda interrompida |
| Acertar só parte de um acorde | Simular um acorde abafado e incompleto, com um único efeito |
| Errar várias notas seguidas | A guitarra quase desaparece enquanto a banda segue tocando |
| Acertar na faixa de assistência | Guitarra normal, com a pontuação reduzida prevista na seção 1 |

Alternar amostras de cada tipo de erro para evitar um som repetitivo. A pista isolada reúne as cordas da guitarra. Para o acorde parcial, simular o efeito de uma corda ausente.

### 5.3. Volta ao riff

No primeiro acerto depois de um erro, interromper o som de erro e iniciar imediatamente uma transição suave de volta ao volume da guitarra. Manter a música sincronizada e dar um pulso curto no DualSense.

**Trecho para testar** — No solo de *Like a Stone*, errar três notas e acertar a seguinte. Conferir se a bateria e o baixo seguem no ritmo e se a guitarra volta já nesse primeiro acerto, sem esperar a reconstrução do combo.

### 5.4. Notas sustentadas no DualSense

- Fazer a vibração acompanhar a intensidade da guitarra isolada e diminuir à medida que a nota perde força.
- Usar o analógico como alavanca para alterar a afinação, em conjunto com as ondas na cauda da nota descritas na seção 3.7.
- Abafar a guitarra e encerrar a vibração da nota se o jogador soltar o botão cedo demais.

### 5.5. Reação da plateia

- Começo de partida bem tocado — aplausos discretos.
- Sequência de 50 notas — gritos de incentivo.
- Solo perfeito — explosão de aplausos e gritos.
- Quebra de um combo longo — um “ôôô” coletivo de decepção.
- Recuperação de uma partida quase perdida — a plateia volta a incentivar o jogador.

### Ideia futura para o modo carreira

Reservar **Eu Sou o Guitarrista** para uma possível carreira. A ideia é permitir que o jogador escolha quanto destaque a guitarra recebe nos perfis Estúdio, Show ao Vivo e Guitarrista Principal. O destaque automático no 4× e no Poder faz parte da proposta para o jogo atual e independe desse modo.

## 6. Direção de câmera e banda no palco

**Prioridade do jogador — câmera cinematográfica dinâmica.** A câmera acompanha os momentos da música e a atuação da banda. A esteira, os alvos e os painéis permanecem fixos na tela. Nenhum corte ou movimento de câmera deve atrapalhar a leitura das próximas notas.

### 6.1. Enquadramentos

- Plano aberto da banda para situar o jogador no palco.
- Close no guitarrista e nas mãos durante riffs e solos.
- Vista de trás do baterista para destacar uma virada.
- Vista do palco a partir da plateia.
- Vista de trás da banda, com o público de frente para a câmera.

Usar as mudanças de seção da música para orientar os cortes. Voltar ao plano aberto quando a banda inteira retomar o destaque.

### 6.2. Músicos sincronizados com os instrumentos

Explorar as pistas separadas por IA para guiar as animações. O guitarrista acompanha as palhetadas e sustentações, o baixista marca os ataques do baixo e o baterista acompanha caixa, pratos e viradas. O vocalista se aproxima do microfone para cantar e se afasta nos instrumentais. Na entrada de um solo, ele pode apontar para o guitarrista.

### 6.3. Cena de referência para testar

Em *Like a Stone*, por volta de 2:57, baixar as luzes gerais, abrir um holofote sobre o guitarrista e aproximar a câmera. A plateia levanta os braços e o LED do DualSense acompanha as luzes. Nas notas longas, o guitarrista se inclina para trás. Por volta de 3:33, reabrir o plano para a banda. Reservar uma comemoração especial para 100% de acerto no solo.

### 6.4. Reações ao desempenho

| Acontecimento | Reação proposta |
| --- | --- |
| Combo 2× e 4× | O guitarrista se empolga e amplia os movimentos |
| 100 notas seguidas | O guitarrista interage com a plateia |
| Erros consecutivos | O guitarrista demonstra frustração |
| Risco de perder a partida | Os músicos trocam olhares preocupados |
| Poder ativado | O guitarrista assume uma pose especial |
| Música perfeita | A banda comemora em conjunto |

### 6.5. Abertura e encerramento

Na abertura opcional, ouvir o público e o amplificador enquanto o guitarrista ajusta a correia. O baterista marca a entrada com as baquetas e as luzes acendem na primeira nota. No encerramento, deixar o último acorde ressoar enquanto o guitarrista ergue a guitarra e o público reage ao desempenho.

### 6.6. Modo Showman e DualSense

Explorar gestos opcionais. Ao levantar o controle, o jogador ergue o braço da guitarra no palco. Uma inclinação lateral move o corpo do personagem. Balançar no ritmo faz o guitarrista bater a cabeça acompanhando a música. O uso do analógico para distorcer a nota aparece na mão que opera a alavanca.

### Possibilidade futura em discussão

Avaliar um palco 3D estilizado em C++ para ampliar a liberdade de câmera e animação, preservando a identidade visual e a independência da esteira e da interface. Personagens, roupas, instrumentos e cenários personalizáveis também ficam como ideias futuras. A escolha da tecnologia segue em aberto.

## 7. Equipe de desenvolvimento

O jogador assume a direção criativa e aprova os rumos do projeto. O Codex coordena a produção, define interfaces entre sistemas, integra as entregas e acompanha versões, documentação e testes. As especialidades abaixo são funções a distribuir conforme a tarefa.

| Especialidade | Responsabilidade |
| --- | --- |
| Roteiro e narrativa ramificada | Personagens, diálogos em português brasileiro, escolhas, consequências e continuidade |
| Design de jogo e economia | Regras, dificuldade, progressão, contratos, cachês, despesas e equilíbrio das recompensas |
| Direção de arte | Identidade visual, figurinos, instrumentos, cenários e legibilidade |
| Cliente e interface | Menus, esteira, telas da carreira, controles de navegação e integração gráfica |
| Sistemas internos e persistência | Núcleo rítmico, desempenho, dados, migrações, recuperação e futuros serviços online |
| Direção musical | Mapas, coerência dos riffs, solos, acordes e revisão das cinco dificuldades |
| Engenharia de áudio | Separação musical, efeitos, mixagem e latência |
| Direção de palco | Animação, câmeras, luzes, público e cenas da turnê |
| Controles | DualSense, sensores, gatilhos, vibração e alternativas de entrada |
| Inteligência dos adversários | Personalidade musical, estratégia de batalha e dificuldade dos rivais |
| Vistoria independente | Reproduzir defeitos, testar regressões e apontar entregas que precisam de correção |
| Distribuição | Instalador, atualização, compatibilidade de saves e materiais para lançamento |

Fluxo proposto — combinar o escopo, distribuir tarefas, integrar, fazer uma revisão independente e testar com o jogador. Documentar decisões compartilhadas para a equipe trabalhar na mesma versão da história e das regras.

## 8. Carreira do guitarrista

**Decisão do jogador.** A carreira acompanha o guitarrista. A banda pode mudar, acabar ou expulsar o protagonista. A história continua com a possibilidade de reconciliação, carreira solo, entrada em outra banda ou formação de um novo grupo. O protagonista pode acabar enfrentando a própria ex-banda em um festival mundial.

O começo é uma banda de garagem no Brasil. A fama traz excessos, rivalidades, amizades, romances, conflitos e decisões difíceis. A primeira versão terá diálogos, apresentações e cenas em português brasileiro.

### Estrutura e duração

Como meta inicial de produção, avaliar 40 a 60 horas de campanha principal e 80 a 120 horas com conteúdo secundário. Validar a duração com capítulos jogáveis. Incluir caminhos exclusivos, finais diferentes e a opção de continuar depois dos créditos.

| Capítulo provisório | Experiência |
| --- | --- |
| 1. Volume no Máximo | Garagem, primeira guitarra usada, amigos e vizinhos reclamando |
| 2. Primeira Dose | Bares, festas, primeiras oportunidades e primeiros cachês |
| 3. Estrada de Terra | Cidades do interior, viagens apertadas e contas para pagar |
| 4. Nome no Cartaz | Festivais regionais e rivalidades |
| 5. Contrato Assinado | Empresários, gravadoras e patrocínios |
| 6. Brasil Inteiro | Turnê nacional, casas de show e estádios |
| 7. Fronteiras | Primeiros contratos internacionais |
| 8. Sexo, Drogas e Rock | Fama, excessos, festas e escândalos |
| 9. O Preço da Fama | Rupturas, traições e consequências de escolhas antigas |
| 10. Imortal | Turnê mundial e legado do guitarrista |

### A vida entre os shows

Explorar viagens de carro, Kombi, van, ônibus de turnê, avião comercial e jatinho. Usar os interiores, hotéis e camarins para conversas, propostas e acontecimentos. Mostrar a chegada à cidade, os fãs, a equipe preparando o palco, a apresentação da banda e a passagem dos bastidores para o primeiro acorde.

### Decisões com consequências duradouras

Registrar escolhas, promessas, pessoas envolvidas, acordos e consequências pendentes. Cada integrante tem personalidade, ambição, lealdade, ego, relações, satisfação financeira, desgaste, talento, objetivos e memória dos conflitos. Eles podem exigir aumentos, recusar shows, sair ou montar outra banda.

**Cena proposta em Curitiba.** O empresário traz uma oferta de R$ 800 mil condicionada à troca do vocalista, amigo do protagonista desde a garagem. O jogador pode aceitar, recusar, negociar, esconder a oferta ou dispensar o empresário. Cada saída muda o caixa, os contatos, a confiança da equipe e as oportunidades. Horas depois, o antigo vocalista pode voltar como líder de uma banda rival.

## 9. Economia, equipe e evolução das guitarras

Calcular o resultado de cada apresentação antes da divisão entre integrantes e da reserva para a banda. No exemplo discutido, R$ 100 mil de cachê e R$ 12 mil de produtos, descontados R$ 15 mil de comissão, R$ 8,5 mil de transporte, R$ 6 mil de hospedagem, R$ 12 mil de equipe e R$ 18 mil de produção, deixam R$ 52,5 mil.

Permitir contratar empresário, produtor, advogado, técnicos de som e guitarra, motorista, segurança, assessoria de imprensa e gerente de turnê. Cada profissional combina custo, competência, contatos, personalidade e interesses. Um empresário que consegue bons cachês também pode criar conflitos.

**A guitarra é o centro da progressão.** Comprar, colecionar, restaurar e personalizar instrumentos. A guitarra usada da garagem pode acompanhar o jogador até o último estádio.

- Categorias propostas — iniciante, intermediária, profissional, Custom Shop, Signature e lendária.
- Instrumentos e equipamento — corpo, acabamento, braço, captadores, cordas, ponte, correia, amplificador e pedais de distorção, delay, chorus e wah-wah.
- Diferenciar o timbre, a confiabilidade, as possibilidades de expressão e as habilidades de batalha. Preservar a importância de tocar bem em qualquer faixa de preço.

## 10. Batalhas de guitarra na turnê

Duelos com rivais e lendas originais do universo RiffStorm. Cada oponente tem história, instrumento, estilo musical e estratégia. Duas esteiras mostram a disputa no palco. Sequências especiais bem tocadas concedem poderes e os combos carregam habilidades. Alternar solos, improviso, ataques, defesas e respostas musicais.

### Poderes para testar

Usar as mecânicas de duelo da época do PS2 como referência e adaptá-las ao DualSense, aos cinco níveis e ao ritmo do RiffStorm.

| Efeito | Regra proposta |
| --- | --- |
| Inversão dos botões | Espelhar temporariamente os comandos e os indicadores. **Reduzir a penalidade por erro enquanto durar a inversão**, conforme pedido do jogador. |
| Tremor da esteira | Sacudir brevemente a pista do adversário, com intensidade ajustável e alternativa sem movimento. A câmera normal continua sem deslocar a esteira. |
| Aumento de dificuldade | Passar temporariamente para um trecho do nível seguinte. Testar uma variação própria no Insano. |
| Corda rompida | Sinalizar uma corda afetada e permitir recuperá-la com uma sequência curta no botão indicado. |
| Notas duplas | Transformar notas simples em acordes que sejam possíveis de tocar no controle. |
| Alavanca travada | Usar o analógico ou um comando alternativo para recuperar a guitarra. |
| Roubo de poder | Capturar uma habilidade que o rival acumulou e ainda não usou. |
| Desempate | Em morte súbita, disputar a última frase com perda progressiva de desempenho. |
| Desafio de riff | Obrigar o rival a responder uma frase musical. |
| Blindagem e reversão | Bloquear ou devolver um ataque com uma defesa bem executada. |
| Curto-circuito | Interromper a habilidade que o adversário está preparando. |
| Improviso | Recuperar desempenho ao completar uma frase especial. |

Outras possibilidades para balanceamento incluem mudar a velocidade visual e aumentar a pressão sobre o adversário. Durante a inversão, manter a punição reduzida mesmo se houver outros efeitos ativos.

Vitórias podem liberar instrumentos exclusivos, técnicas, músicas, amizades e participações futuras. Derrotas podem mudar a história e abrir uma revanche meses depois.

## 11. Salvamento e evolução técnica

- Manter a carreira jogável offline. Avaliar SQLite para as campanhas, inventário, contratos, relacionamentos, histórico de escolhas e consequências pendentes. Reservar PostgreSQL para quando houver serviços online.
- Usar JSON para conteúdo editável, como mapas, diálogos e definições de personagens. Manter os arquivos de áudio, modelos e cenas separados dos saves.
- Migrar preferências, calibração e recordes do perfil existente. Guardar versão do formato, verificar integridade, testar recuperação e manter três backups rotativos por campanha.
- Proposta de cinco espaços de carreira. Salvar ao concluir shows e confirmar decisões importantes. Gravar cada operação completa de uma vez para manter dinheiro, contratos e inventário coerentes.
- Carreira tradicional com salvamento manual. Carreira hardcore com progresso único por campanha, decisões permanentes e backups voltados à recuperação de falhas. Preparar sincronização em nuvem como opção futura.

### Ordem de produção proposta

1. Organizar equipe, arquitetura e testes do núcleo rítmico.
2. Refinar jogabilidade, testar um palco 3D e validar latência, áudio e controle.
3. Integrar salvamento, economia, equipamento e relações entre os integrantes.
4. Produzir o primeiro capítulo jogável com cenas, decisões e consequências.
5. Validar uma batalha completa, expandir a turnê nacional e depois a internacional, escrever os finais e preparar o lançamento público.
