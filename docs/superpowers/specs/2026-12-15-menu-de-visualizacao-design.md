# Um menu de visualização para todas as listas (2026-12-15)

## O pedido

O usuário, 2026-12-15:
- "faça uma classe virtual que crie um menu universal de tipos de visualização, tipo mosaico, quadrado, 2 colunas"
- "o modo mosaico, uma coluna, tem que exibir a imagem inteira com resolução original"
- "E aí você põe aqueles controles que o Image Board Helper tem também"
- "Quadrado é a grade nova recortada todos iguais. E o mosaico põe um combo de quantas colunas vai aparecer, daí a imagem não precisa ser original. pode seguir"
- "Mas uma coluna tem que ser a imagem original."

**Para quê** (a leitura do Claude, não corrigida): rolar quadrinhos e posts longos numa coluna, nítidos, pulando de post em post como no feed do script; e escolher a visualização do mesmo jeito em qualquer lista.

## Como é hoje

- **Dois menus escritos à mão.**
  - As gavetas (Playlist, Arquivos, Downloads) usam o `ViewButton.qml` sobre o `TileLayout`: Masonry, Fileira dupla e Lista.
  - A Home usa o `HomeViewMenu.qml` sobre o `HomeFeed`: Masonry, Uma coluna, Duas colunas (só em pé), Fileira dupla e Lista.
- **O `TileLayout::ViewMode`** é `Masonry = 0, Double = 1, List = 3, Single = 4, Two = 5`. Esses valores são os gravados em `views/<chave>` e `home/view`.
- **As colunas da Home** são do `MasonryLayout` (`fixedColumns`: 1 na Uma coluna, 2 na Duas, 0 = quantas couberem). O tile desenha a miniatura (`SceneThumbnail`, no máximo 640 px).

## Abordagens

1. **Uma classe virtual que diz os modos, e um menu QML só que os desenha** (a escolhida, proposta e aprovada: "pode seguir"). Cada lista tem um `ViewModes`. O menu não conhece a lista; mostra o que ela oferece.
2. **Um menu QML genérico com as opções passadas pelo QML de cada lista.** Descartada: a decisão do que cada lista oferece ficaria no QML, contra a regra do app (QML só para UI).
3. **Pôr os modos no próprio `TileLayout` e fazer o `HomeFeed` usar o `TileLayout`.** Descartada: a Home monta as colunas pelo `MasonryLayout`, e juntar os dois layouts é outra obra.

## O desenho

### A classe virtual: `owl::presentation::ui::ViewModes`

Um `QObject` abstrato (`QML_UNCREATABLE`), em `src/presentation/ui/viewmodes.{h,cpp}`, no molde do Template Method.

- **O que cada lista implementa** (`protected`, virtuais puras):
  - os modos que oferece;
  - o modo atual;
  - aplicar um modo;
  - as escolhas de colunas do Mosaico (vazia: sem seletor);
  - as colunas atuais;
  - aplicar as colunas.
- **O que a base dá ao QML**, igual em toda lista:
  - `options`: uma lista de `ViewOption` (`Q_GADGET`, `QML_VALUE_TYPE`: o modo, o nome traduzido por `tr()`, o ícone), montada de uma tabela `constexpr`;
  - `mode`;
  - `columnChoices`, com 0 = Auto;
  - `columns`;
  - `choose(mode)`, `chooseColumns(n)` e `next()`, este último o toque no botão, que passa ao próximo modo oferecido.
- **As implementações:**
  - `TileViewModes`, sobre um `TileLayout` (as gavetas): Mosaico, Quadrado, Fileira dupla e Lista; sem seletor de colunas.
  - `HomeViewModes`, sobre o `HomeFeed`: Mosaico (com o seletor), Quadrado, Fileira dupla e Lista.
- **Acesso no QML:** o `TileLayout` e o `HomeFeed` ganham a propriedade `views` (`CONSTANT`), dona do seu `ViewModes`.

### O menu: `MediaPlayer/ViewMenu.qml`

- Um `SmoothMenu` com `required property ViewModes views` e um item marcável por opção (`Instantiator` sobre `views.options`).
- Com o Mosaico marcado e escolhas de colunas, mostra embaixo um **combo de colunas: Auto, 1, 2, 3, 4**.
- Substitui o menu do `ViewButton.qml` e o `HomeViewMenu.qml`. Tocar no botão chama `views.next()`; segurar abre o menu, como hoje.

### Os modos

- **Mosaico** (o `Masonry` de hoje): imagens inteiras em colunas.
  - **Home:** o número de colunas vem do combo.
    - **1 coluna:** a imagem original (abaixo).
    - **2 a 4 colunas:** fixas, das miniaturas.
    - **Auto:** quantas couberem, como hoje.
  - **Gavetas:** o mosaico continua o mesmo de hoje, sem combo.
- **Quadrado** (novo, `Square = 6`): uma grade de quadrados iguais, a miniatura recortada no centro (`PreserveAspectCrop`), sem título.
  - **Tamanho:** quadrados de pelo menos 110 dp, quantos couberem na largura (3 em pé no celular).
  - **Onde:** no `TileLayout` (linhas de N quadrados) e no `HomeGrid` (células quadradas).
- **Fileira dupla e Lista:** como hoje.
- **`Single` e `Two`:** saem do menu. Um `home/view` gravado como 4 vira Mosaico com 1 coluna, e como 5 vira Mosaico com 2.

### Uma coluna: a imagem original

- **De onde vem:** no Mosaico com 1 coluna, o tile de uma imagem mostra o próprio arquivo (`source` do item) num `Image` sem `sourceSize`, na resolução original, com a miniatura por baixo enquanto ele carrega (`asynchronous`).
  - **Vídeos:** continuam com a miniatura.
  - **GIF e WebP animados:** o primeiro quadro, parado (o player é que anima).
- **Memória:** a imagem só é pedida perto da tela e solta ao se afastar, pela mesma regra do `OnScreenImage` (`Config.thumbScreensAhead`).
- **Limite da GPU:** a GPU do celular aceita até 16384 px por lado. Uma imagem maior é reduzida pelo Qt a esse limite; isso é do hardware, não do app.

### Os controles do Image Board Helper: `MediaPlayer/FeedNav.qml`

- **Os botões:** quatro botões flutuantes, ⤒ topo, ‹ post anterior, › próximo post e ⤓ fim, como o `buildFeedNav` do script (`src/panel/nav.ts`).
- **Onde aparecem:** só no Mosaico com 1 coluna, como no script, que os mostra no feed de uma coluna.
- **O que o ‹ e o › fazem:** vão para o começo do post anterior ou do próximo, contados pela posição na tela, como o `jumpPost`. Dentro de um post longo, o ‹ volta ao começo dele. O pulo é instantâneo, sem animação.
- **Quem calcula:** o C++. O `MasonryLayout::postStart(y, direção)` devolve o y do começo; o QML só move a lista.
- **Visual:** vidro sobre o conteúdo, como as outras camadas (`docs/design.md`).

## Fora do escopo

- O seletor de colunas nas gavetas: o `TileLayout` monta linhas, não colunas.
- A imagem original com 2 colunas ou mais.
- O cache em ASTC (outro pedido, que ainda espera uma decisão).

## Decisões do Claude (o usuário pode corrigir)

- **As escolhas do combo** são Auto, 1, 2, 3 e 4.
- **Deitado**, 2 a 4 colunas viram Auto, como a regra de 2026-12-05 para as Duas colunas; 1 coluna continua 1.
- **O Quadrado** usa quadrados de pelo menos 110 dp, sem título.
- **Os animados** aparecem parados na Uma coluna.
- **Os botões ⤒ ‹ › ⤓** aparecem só com 1 coluna.

## Testes (Qt Test, pela tela também)

- `tst_viewmodes`:
  - as opções de cada implementação;
  - o `next()`;
  - a conversão do `home/view` 4 e 5;
  - as colunas deitado.
- `tst_tilelayout`: as linhas do Quadrado.
- `tst_masonrylayout`: o `postStart`.
- `tst_ui_viewmenu`:
  - tocar num item troca o modo;
  - o combo aparece só no Mosaico da Home e troca as colunas.
- `tst_ui_feednav`:
  - os botões aparecem só com 1 coluna;
  - o › leva ao começo do post seguinte e o ‹ volta.
- Um teste de tela confere que, com 1 coluna, o tile de uma imagem carrega o arquivo no tamanho dele, e que com 2 colunas carrega a miniatura.
- A versão sobe um patch; os textos novos entram no `.ts`.
