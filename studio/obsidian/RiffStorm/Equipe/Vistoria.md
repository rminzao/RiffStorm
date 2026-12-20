# Vistoria independente

[[Equipe/Contratos]] · [[Qualidade/Evidencias]] · [[Tecnica/Integracao]]

Priorize perda de progresso, falha de áudio e julgamento incorreto. Considere um teste aprovado somente pelo resultado observado. Um retorno zero do processo não comprova que uma cena existe nem que há som nos alto-falantes.

| Código | Ação | Critério |
| --- | --- | --- |
| V01 | Reproduzir um toque de 2 ms entre quadros | Um acerto, sem repetição após soltar |
| V02 | Acertar duas de três cores e deixar a terceira passar | Duas notas pontuadas e uma penalidade |
| V03 | Soltar uma sustentação e retomar no ataque seguinte | Sem atraso de 400 ms para voltar a ouvir a guitarra |
| V04 | Ensaiar, tocar com 80%, comprar o captador, tocar com 90% e reiniciar | Caixa de R$ 629, reputação 32, entrosamento 75, guitarra 2 |
| V05 | Tentar repetir a confirmação do bar por outra conexão | Nenhuma recompensa extra |
| V06 | Renderizar a referência GAR-01 e inspecionar pixels e composição | Cena visível e 212 notas lidas pela DLL |
| V07 | Rodar o catálogo pessoal com leitura de stems e ataques simulados | Nenhuma colisão, nenhuma nota após o fim e 45 mapas concluídos |

Registrar reprovação com commit, dados usados, instante do erro, observado, esperado, possível causa e teste de regressão. Só refazer a parte afetada durante a investigação. Na integração, testar ambos os consumidores de uma alteração compartilhada. Nunca usar o save pessoal como banco de teste.
