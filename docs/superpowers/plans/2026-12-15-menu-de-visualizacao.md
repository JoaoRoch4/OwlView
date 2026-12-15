# Menu de visualização universal — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Um menu de visualização só (Mosaico com combo de colunas, Quadrado, Fileira dupla, Lista), alimentado pela classe virtual `ViewModes`, nas gavetas e na Home; uma coluna mostra a imagem original; os botões ⤒ ‹ › ⤓ do Image Board Helper.

**Architecture:**
- Cada lista expõe um `ViewModes` (Template Method): o `TileViewModes` sobre o `TileLayout` e o `HomeViewModes` sobre o `HomeFeed`.
- O `ViewMenu.qml` desenha o que o `ViewModes` oferece.
- O Quadrado é um modo novo do `TileLayout` e do `HomeGrid`.
- O ‹ e o › usam o `MasonryLayout::postStart`.

**Tech Stack:** C++23, Qt 6.12 (Quick, Qt Test), clang 23.

**Spec:** `docs/superpowers/specs/2026-12-15-menu-de-visualizacao-design.md`

**Execução:** nativa, pedida pelo usuário ("Ja pode implementar o código").

## Global Constraints

- **QML só para UI:** as decisões ficam em C++.
- **QML fortemente tipado:** `Q_GADGET` + `QML_VALUE_TYPE`, `Q_PROPERTY` `FINAL`, funções anotadas, nenhum `var`.
- **Namespaces:** o da pasta (`owl::presentation::ui`, `owl::library::home`); o que o moc vê leva o nome completo.
- **Includes planos:** arquivo novo listado no `CMakeLists.txt` do app e em todo `add_qt_test`/`AppTypes` que já lista `tilelayout.cpp` ou `homefeed.cpp`.
- **Gravação:** pelo `owl::core::SettingsWriter::write`, nunca `QSettings::setValue` na thread da GUI.
- **Valores gravados:** `ViewMode` mantém `Masonry = 0, Double = 1, List = 3, Single = 4, Two = 5` e ganha `Square = 6`.
- **Combo de colunas:** Auto (0), 1, 2, 3, 4.
- **Deitado:** 2 a 4 colunas viram Auto; 1 continua 1.
- **Quadrado:** lado de pelo menos 110 dp, `PreserveAspectCrop`, sem título.
- **Textos novos:** `tr()`/`qsTr()` em inglês, traduzidos no `i18n/qtmediaplayer_pt_BR.ts`.
- **Versão:** `VERSION` sobe um patch.

## Review Focus

- **Um `home/view` antigo** (4 = Uma coluna, 5 = Duas colunas) abre como Mosaico com 1 ou 2 colunas, sem perder a escolha → `tst_homefeed::oldViewsBecomeMasonryColumns`.
- **Girar com 3 colunas:** deitado mostra Auto, e em pé volta a 3 → `tst_homefeed::columnsOnItsSide`.
- **Um `views/<chave>` gravado como 6** (Quadrado) numa gaveta volta como Quadrado → `tst_tilelayout::squareIsKept`.
- **O ‹ dentro de um post longo** vai ao começo dele, e no começo vai ao anterior → `tst_masonrylayout::postStartInsideAndAtStart`.
- **Na Uma coluna**, um vídeo mostra a miniatura, não um `Image` do arquivo → `tst_ui_feednav::videoKeepsThumbnail`.

---

### Task 1: `ViewModes`, `ViewOption`, `TileViewModes` e o Quadrado no `TileLayout`

**Files:**
- Create: `src/presentation/ui/viewmodes.{h,cpp}`, `src/presentation/ui/tileviewmodes.{h,cpp}`, `tests/tst_viewmodes.cpp`
- Modify: `src/presentation/ui/tilelayout.{h,cpp}`, `CMakeLists.txt` (app), `tests/CMakeLists.txt`, `tests/tst_tilelayout.cpp`

**Interfaces:**
- Produces:
  - `struct ViewOption { TileLayout::ViewMode mode; QString name; QString icon; }` (gadget `viewOption`).
  - `class ViewModes : public QObject` (`QML_UNCREATABLE`), com:
    - `QList<ViewOption> options() const`;
    - `virtual TileLayout::ViewMode mode() const = 0`;
    - `virtual QList<int> columnChoices() const = 0`;
    - `virtual int columns() const = 0`;
    - `QString icon() const`;
    - `Q_INVOKABLE void choose(owl::presentation::ui::TileLayout::ViewMode)`;
    - `Q_INVOKABLE void chooseColumns(int)`;
    - `Q_INVOKABLE void next()`;
    - `static QString nameOf(TileLayout::ViewMode)`, `static QString iconOf(TileLayout::ViewMode)`;
    - protegidas: `virtual QList<TileLayout::ViewMode> offeredModes() const = 0`, `virtual void applyMode(TileLayout::ViewMode) = 0`, `virtual void applyColumns(int) = 0`;
    - sinais `optionsChanged`, `modeChanged`, `columnsChanged`.
  - `class TileViewModes final : public ViewModes`, `TileViewModes(TileLayout* layout)`.
  - `TileLayout`:
    - `Q_PROPERTY(owl::presentation::ui::ViewModes* views READ views CONSTANT FINAL)`;
    - `TileLayout::Square = 6`;
    - `nextMode()`: Masonry → Square → Double → List.

- [ ] **Step 1:** escrever os testes que falham.
  - `tst_viewmodes::tileOffersFour`: as opções do `TileViewModes` são Masonry, Square, Double, List, com os nomes "Masonry", "Square", "Double row", "List" e ícones não vazios; `columnChoices()` vazio.
  - `tst_viewmodes::nextCycles`: a partir de Masonry, quatro `next()` dão Square, Double, List, Masonry, e `layout.mode()` acompanha.
  - `tst_viewmodes::chooseIgnoresUnoffered`: `choose(Single)` não muda nada.
  - `tst_tilelayout::squareRows`: largura 360, gap 4, 7 itens, modo Square → linhas de 3, 3 e 1; cada largura e cada altura iguais a `(360 - 2*4) / 3` arredondado para baixo.
  - `tst_tilelayout::squareIsKept`: o `views/<chave>` com 6 volta como Square.
- [ ] **Step 2:** rodar e ver falhar (não compila: não há `viewmodes.h` nem `Square`).
- [ ] **Step 3:** implementar.
  - No `specs()`, o Quadrado: `n = max(1, floor((width + gap) / (110 + gap)))`, `side = floor((width - gap*(n-1)) / n)`; linhas de n itens dentro de cada sequência de arquivos de um nível; altura `side`.
  - No `modeOf`, o 6 vira Square.
  - O `setMode` aceita Square.
- [ ] **Step 4:** rodar `tst_viewmodes` e `tst_tilelayout`. Esperado: todos passam.
- [ ] **Step 5:** commit.

### Task 2: as colunas da Home e o `HomeViewModes`

**Files:**
- Create: `src/library/home/homeviewmodes.{h,cpp}`
- Modify: `src/library/home/homefeed.{h,cpp}`, `tests/tst_homefeed.cpp`, `tests/tst_viewmodes.cpp`, `tests/CMakeLists.txt`, `CMakeLists.txt`

**Interfaces:**
- Consumes: `ViewModes`, `ViewOption` (Task 1).
- Produces:
  - `HomeFeed`:
    - `Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged FINAL)` (0 a 4, gravado em `home/columns`);
    - `Q_PROPERTY(owl::presentation::ui::ViewModes* views READ views CONSTANT FINAL)`;
    - o `masonryColumns()` segue as regras da spec;
    - o `masonry()` é verdadeiro só para Masonry;
    - o `nextView()` chama `views()->next()`.
  - `class HomeViewModes final : public owl::presentation::ui::ViewModes`, `HomeViewModes(HomeFeed* feed)`: oferece Masonry, Square, Double, List; `columnChoices()` dá `{0,1,2,3,4}`.

- [ ] **Step 1:** testes que falham.
  - `tst_homefeed::oldViewsBecomeMasonryColumns`: `home/view` = 4 → `view()` Masonry e `columns()` 1; 5 → Masonry e 2.
  - `tst_homefeed::columnsOnItsSide`: `columns` 3 → em pé `masonryColumns()` 3, deitado 0, em pé 3 de novo; `columns` 1 deitado dá 1.
  - `tst_homefeed::columnsKept`: um `HomeFeed` novo lê o `columns` gravado.
  - `tst_viewmodes::homeOffersColumns`: as opções do `HomeViewModes` são Masonry, Square, Double, List; `columnChoices()` é `{0,1,2,3,4}`; `chooseColumns(2)` muda `feed.columns()` e emite `columnsChanged`; `chooseColumns(7)` não muda nada.
  - Atualizar os testes antigos do `nextView()`/`Single`/`Two` em `tst_homefeed` para a sequência nova (Masonry → Square → Double → List).
- [ ] **Step 2:** rodar e ver falhar.
- [ ] **Step 3:** implementar.
  - `setView(Single)` vira Masonry com 1 coluna, e `setView(Two)` vira Masonry com 2.
  - O `shownView()` é o próprio `view_`.
- [ ] **Step 4:** rodar `tst_homefeed` e `tst_viewmodes`. Esperado: passam.
- [ ] **Step 5:** commit.

### Task 3: `MasonryLayout::postStart`

**Files:**
- Modify: `src/presentation/ui/masonrylayout.{h,cpp}`, `tests/tst_masonrylayout.cpp`

**Interfaces:**
- Produces: `Q_INVOKABLE qreal postStart(qreal y, int direction) const`, com y em coordenadas do layout e direction 1 ou -1.
  - Direção 1: o menor topo de tile maior que `y + 1`.
  - Direção -1: o maior topo menor que `y - 1`.
  - Sem tile: -1.

- [ ] **Step 1:** teste `tst_masonrylayout::postStartInsideAndAtStart`: 1 coluna, três tiles nos topos 0, 500 e 1200.
  - `postStart(0, 1)` == 500;
  - `postStart(700, -1)` == 500;
  - `postStart(500, -1)` == 0;
  - `postStart(1200, 1)` == -1;
  - `postStart(0, -1)` == -1.
- [ ] **Step 2:** rodar e ver falhar.
- [ ] **Step 3:** implementar sobre `rects_`.
- [ ] **Step 4:** rodar `tst_masonrylayout`. Esperado: passa.
- [ ] **Step 5:** commit.

### Task 4: o `ViewMenu.qml` e o Quadrado na tela

**Files:**
- Create: `MediaPlayer/ViewMenu.qml`, `tests/tst_ui_viewmenu.cpp`
- Modify: `MediaPlayer/ViewButton.qml`, `MediaPlayer/HomeTools.qml`, `MediaPlayer/HomeGrid.qml`, `MediaPlayer/HomeMediaView.qml`, `MediaPlayer/TileView.qml`, `MediaPlayer/CMakeLists.txt`
- Delete: `MediaPlayer/HomeViewMenu.qml`
- Test: `tests/tst_ui_hometitles.cpp`, atualizado para `columns`

**Interfaces:**
- Consumes: `ViewModes` (Tasks 1 e 2).
- Produces: `ViewMenu`, um `SmoothMenu` com `required property ViewModes views`.
  - Um item por opção, `objectName` `"view_" + name`.
  - Um `ComboBox` `objectName` `"columnsCombo"`, visível com o Mosaico e `columnChoices.length > 0`.

- [ ] **Step 1:** `tst_ui_viewmenu` que falha.
  - `tapChangesMode`: abre o menu sobre um `TileViewModes`, toca "Square", e `layout.mode()` vira Square.
  - `comboOnlyOnHomeMasonry`: sobre o `TileViewModes` o combo não aparece; sobre o `HomeViewModes` no Masonry aparece, e escolher "2" deixa `feed.columns()` em 2.
  - `comboHiddenOutsideMasonry`: com Square, o combo some.
- [ ] **Step 2:** rodar e ver falhar.
- [ ] **Step 3:** implementar o `ViewMenu.qml` e trocar os menus.
  - **Tocar no botão** chama `views.next()`, e o ícone vem de `views.icon`.
  - **O Quadrado na Home:** o `HomeGrid` com `square` → células quadradas de pelo menos 110 dp, crop, sem título.
  - **O Quadrado nas gavetas:** o `TileView` com crop no Square.
- [ ] **Step 4:** rodar `tst_ui_viewmenu` e `tst_ui_hometitles`. Esperado: passam.
- [ ] **Step 5:** commit.

### Task 5: a imagem original na Uma coluna e os botões ⤒ ‹ › ⤓

**Files:**
- Create: `MediaPlayer/FeedNav.qml`, `tests/tst_ui_feednav.cpp`
- Modify: `MediaPlayer/OnScreenImage.qml` (`property bool keep: true`; com `false`, a imagem sai quando se afasta), `MediaPlayer/HomeMasonryTile.qml` (`property bool original`), `MediaPlayer/HomeMasonry.qml`, `MediaPlayer/CMakeLists.txt`

**Interfaces:**
- Consumes: `MasonryLayout::postStart` (Task 3), `HomeFeed::masonryColumns` (Task 2).
- Produces:
  - `FeedNav` com os sinais `top()`, `previous()`, `next()` e `bottom()`, e os botões `objectName` `"navTop"`, `"navPrev"`, `"navNext"` e `"navBottom"`.
  - O `OnScreenImage` `objectName` `"originalPicture"` no tile.

- [ ] **Step 1:** `tst_ui_feednav` que falha.
  - `onlyWithOneColumn`: o `FeedNav` é visível com 1 coluna e invisível com 2.
  - `nextAndPrevious`: com 1 coluna e três imagens, o › leva o topo da vista ao começo do segundo tile, e o ‹ volta ao primeiro.
  - `originalWithOneColumn`: uma imagem PNG de 1200×800 em disco; com 1 coluna, o `originalPicture` carrega `sourceSize` 1200×800, e com 2 colunas, `source` vazio.
  - `videoKeepsThumbnail`: um vídeo com 1 coluna não tem `originalPicture` com `source`.
- [ ] **Step 2:** rodar e ver falhar.
- [ ] **Step 3:** implementar.
  - O tile põe o `OnScreenImage` (`keep: false`, `PreserveAspectFit`, `autoTransform`, sem `sourceSize`) por cima da `SceneThumbnail`, só para `ItemKind.Image` com `original`.
  - O `HomeMasonry` mostra o `FeedNav` com `fixedColumns === 1`.
  - O alvo do ‹/›: `contentY = top.height + postStart(contentY + topInset - top.height, dir) - topInset`.
- [ ] **Step 4:** rodar `tst_ui_feednav`. Esperado: passa.
- [ ] **Step 5:** commit.

### Task 6: versão, tradução, documentação e a nuvem

- [ ] **Step 1:** `VERSION` sobe um patch.
- [ ] **Step 2:** `lupdate` e as traduções (Square → Quadrado, Columns → Colunas, Auto → Auto…); o `lrelease` diz "0 unfinished".
- [ ] **Step 3:** atualizar o `src/CLAUDE.md` (Listas), o `TODO.md` (o que conferir no celular) e o `docs/file-index.md`.
- [ ] **Step 4:** o build do app de desktop passa, e a suíte local afetada passa.
- [ ] **Step 5:** commit, push, PR em rascunho, Tests e Build APK disparados.
