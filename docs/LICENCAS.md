# Licenças e conteúdo do RiffStorm

O código-fonte próprio do RiffStorm usa a [licença MIT](../LICENSE). Você pode usá-lo, modificá-lo e distribuí-lo, inclusive em um produto comercial de código fechado. Inclua o aviso de direitos autorais e o texto da licença nas cópias ou partes substanciais que distribuir. A licença contém os termos completos e a exclusão de garantias.

## O que acompanha o projeto

| Material | Condições de uso |
| --- | --- |
| Código próprio do jogo e do editor, testes, scripts de compilação e ferramentas | MIT, conforme o arquivo `LICENSE` na raiz. |
| SDL2, miniaudio e nlohmann/json | Cada biblioteca mantém seus próprios termos. Preserve os avisos aplicáveis ao distribuir. |
| Gravações, pistas isoladas, mapas de notas, capas, ilustrações, capturas, roteiro, diálogos e demais conteúdos criativos | Ficam fora da licença MIT do código. Verifique as autorizações de cada item antes de redistribuir, inclusive o material da demo e o conteúdo gerado pelas ferramentas. |
| Nome e identidade visual do RiffStorm | A licença do código não concede autorização de uso de marca. |
| Modelos, pesos e pacotes baixados separadamente | Consulte os termos de cada fornecedor e versão antes de incluí-los em um pacote. |

Essa distinção vale mesmo quando um arquivo contém código e conteúdo criativo, como falas do roteiro. A presença de um arquivo no Git ou em um pacote de teste não dá permissão automática para redistribuí-lo.

Na prévia 2.0, a MIT inclui os scripts próprios do cliente experimental. O Unity, seus pacotes e recursos de terceiros seguem os termos de seus respectivos fornecedores. A carreira usa o SQLite do Windows. O pacote do jogo não inclui uma cópia dessa DLL do sistema.

## Dependências incluídas

- [SDL2](../third_party/licenses/SDL2-LICENSE.txt)
- [miniaudio](../third_party/licenses/miniaudio-license.txt)
- [nlohmann/json](../third_party/licenses/json-license.txt)

Os mapas em [charts](../charts) identificam gravações específicas. O jogador precisa providenciar os áudios correspondentes. Use fontes autorizadas e mantenha a biblioteca pessoal fora do controle de versão.

## Ao montar um pacote

O CMake copia os avisos das bibliotecas para o destino. Copie também o `LICENSE` da raiz conforme o [guia de contribuição](../CONTRIBUTING.md). Confira a lista de arquivos do pacote antes de compartilhá-lo. Substitua ou retire qualquer conteúdo para o qual você não tenha os direitos necessários.
