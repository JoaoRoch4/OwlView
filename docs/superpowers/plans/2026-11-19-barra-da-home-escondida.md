# A barra da home escondida: plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a barra lateral da home (`HomeRail`) ganha um terceiro estado, escondida (0 dp): some sozinha 300 ms depois do último toque, some com um arrasto para a esquerda em qualquer lugar da home e volta com um arrasto para a direita.

**Architecture:** o `HomeRail` passa a ter uma posição contínua `shown` de -1 (escondida) a 1 (aberta), com uma API de arrasto (`beginPull`/`pull`/`endPull`) e o timer de inatividade. Um componente novo, `RailSwipe.qml`, posto por cima da home inteira, segura os handlers passivos (um `PointHandler` para "há um dedo na tela", um `DragHandler` horizontal) e chama essa API; ele cede às fileiras horizontais (`objectName: "sidewaysRow"`) e à miniatura segurada (`blocked`). O conteúdo da home segue a largura assentada da barra (`restWidth`), não a animada.

**Tech Stack:** QML (Qt Quick 6.12, pointer handlers), C++ (`SystemGestures`, JNI), Qt Test pela tela (`tests/ui/uiharness`).

**Spec:** `docs/superpowers/specs/2026-11-19-barra-da-home-escondida-design.md`

## Global Constraints

- Só na home. Gavetas e player não mudam.
- Inatividade: **300 ms**, numa constante só (`HomeRail.hideAfter`, que o teste pode trocar).
- Limiar do arrasto: passado **0.35** de um degrau, ou um flick acima de **600 px/s** (as regras do `EdgeDrag`).
- Larguras: recolhida **36**, aberta **124** (as de hoje), escondida **0**.
- Faixa da borda esquerda na home: **200 dp** no meio (`Main.qml` `edgeBand`), largura `edgeWidth` (24).
- QML fortemente tipado: nenhuma propriedade `var`, toda função anotada, todo `Q_PROPERTY` `FINAL`, qmllint compiler limpo.
- C++ estilo Google; `clangd --check` limpo.
- Um arquivo editado sai do seu bloco unity (`cmake/unity.cmake`): `HomeRail` e `HomeRow` de `qml_home_a`/`qml_home_b`, `src/systemgestures.cpp` de `BLOCK:system`.
- Testes rodam na nuvem (push → workflow `Tests`), não no celular.

## Review Focus

1. **Um toque num ícone da barra recolhida** (tocar, não arrastar) tem de abrir o item, e depois a barra some em 300 ms. O `DragHandler` não pode roubar o toque abaixo do limiar. Coberto em `aTapOnAnIconStillChooses` (Task 1).
2. **A volta à home vinda do player** mostra a barra recolhida de novo, não escondida como ficou. Coberto em `comingBackShowsItFolded` (Task 1).
3. **Arrastar na vertical** (rolar a grade) não pode mexer na barra. Coberto em `aVerticalScrollLeavesIt` (Task 1).
4. **Um menu da barra aberto** (Ordenar) segura a barra: ela não some por baixo do menu. Coberto em `anOpenMenuKeepsIt` (Task 1).
5. **Voltar (Back) com a barra aberta** continua só recolhendo (`HomeScreen.back()`), sem esconder nem sair da home. Sem teste automático (o Back é do Android); conferir no celular.

---

### Task 1: os três estados, o arrasto e a inatividade

**Files:**
- Modify: `MediaPlayer/HomeRail.qml` (o estado, a API de arrasto, o timer; sai o `DragHandler` próprio, linhas 76-104; `objectName: "railSort"` no `sortItem`)
- Create: `MediaPlayer/RailSwipe.qml`
- Modify: `MediaPlayer/CMakeLists.txt` (`RailSwipe.qml` em `QML_FILES`)
- Modify: `cmake/unity.cmake` (tirar `HomeRail` de `qml_home_b`)
- Create: `tests/tst_ui_homerail.cpp`
- Modify: `tests/CMakeLists.txt` (`add_ui_test(homerail)` depois de `add_ui_test(hometitles)`)

**Interfaces:**
- Produces, em `HomeRail`:
  - `property bool hidden: false`, `property bool expanded: false` (já existe)
  - `readonly property real restWidth: hidden ? 0 : railWidth` (o conteúdo ao lado segue esta)
  - `property real shown` em [-1, 1]: -1 escondida, 0 recolhida, 1 aberta (hoje 0..1)
  - `property bool touching: false` (um dedo na home; o `RailSwipe` escreve)
  - `property int hideAfter: 300`
  - `function beginPull(): void`, `function pull(dx: real): void`, `function endPull(velocity: real): void`
  - `function wake(): void`: a barra recolhida e a contagem do zero (ao abrir a home)
- Produces, `RailSwipe.qml` (`Item`):
  - `required property HomeRail rail`
  - `required property Item content`: onde procurar `sidewaysRow` (não a si mesmo nem a barra)
  - `property bool blocked: false`: uma miniatura segurada

- [ ] **Step 1: Escrever o teste que falha, `tests/tst_ui_homerail.cpp`**

  A cena inline (como `tst_ui_hometitles.cpp`, sem raw strings), 360×802:
  - um `Item { id: content; objectName: "content"; x: rail.restWidth; ... }` com uma `ListView` horizontal `objectName: "sidewaysRow"` (y 100, altura 120, 20 retângulos de 100), uma `ListView` vertical `objectName: "grid"` (y 260 até o fim, 60 retângulos de 80);
  - `HomeRail { id: rail; objectName: "rail"; feed: ...; height: parent.height; listTools: true }`;
  - `RailSwipe { anchors.fill: parent; rail: rail; content: content; blocked: scene.blocked }`, com `property bool blocked: false` na raiz.

  Testes (`rail` = `find("rail")`, `hideAfter` posto em 5000 onde o tempo não é o assunto):
  - `itHidesAfterAMomentIdle`: logo depois de abrir, `hidden == false`; `QTRY_VERIFY_WITH_TIMEOUT(hidden, 1000)`; `QTRY_COMPARE(rail.width, 0.0)`; `content.x == 0`.
  - `aHeldFingerKeepsIt`: `press(grid)`, `keep(600)`, `hidden == false`; `lift()`; `QTRY_VERIFY(hidden)`.
  - `aSwipeRightBringsItBackThenOpensIt`: `hideAfter=5000`, `hidden=true`; `drag(grid, {+60, 0})` → `QTRY`: `!hidden && !expanded`, `width == 36`, `content.x == 36`; `drag(grid, {+120, 0})` → `QTRY(expanded)`, `width == 124`.
  - `aSwipeLeftFoldsThenHides`: `hideAfter=5000`, `expanded=true`; `drag(grid, {-100, 0})` → `!expanded && !hidden`; `drag(grid, {-60, 0})` → `hidden`.
  - `aShortSwipeSnapsBack`: `hideAfter=5000`, recolhida; `drag(grid, {-8, 0})` (menos de 0.35 de 36 dp) → continua `!hidden`, `width == 36`.
  - `theSidewaysRowScrollsInstead`: `hideAfter=5000`, recolhida; `drag(sidewaysRow, {-150, 0})` → `contentX > 0`; `!hidden`.
  - `aVerticalScrollLeavesIt`: `hideAfter=5000`, recolhida; `drag(grid, {0, -300})` → `grid.contentY > 0`; `!hidden`, `width == 36`.
  - `aHeldPreviewBlocksIt`: `hideAfter=5000`, `scene.blocked=true`; `drag(grid, {-100, 0})` → `!hidden`.
  - `aTapOnAnIconStillChooses`: `QSignalSpy` em `chosen`; `tap` no `RailItem` de "foryou" (dar `objectName: "rail_" + key` ao `RailItem` quando `key` não é vazio) → um sinal com `"foryou"`; depois `QTRY_VERIFY(hidden)`.
  - `anOpenMenuKeepsIt`: `tap(find("railSort"))` → o `HomeSortMenu` aberto (`opened`); com um `QElapsedTimer`, `QTRY_VERIFY(elapsed.elapsed() > 600)` (o `tests/CLAUDE.md` proíbe `qWait` fixo) e então `!hidden`; feche com `QTest::keyClick(&view, Qt::Key_Escape)`; `QTRY_VERIFY(hidden)`.
  - `comingBackShowsItFolded`: espere `hidden`; `rail.visible=false`, `rail.visible=true` (como a home quando o player sai) → `!hidden`, `width == 36` logo em seguida; depois `QTRY_VERIFY(hidden)`.

- [ ] **Step 2: Rodar e ver falhar** (nativo, a partir de `tests/`)

  Run: `native sh -c 'cd tests && cmake --preset termux && cmake --build --preset termux -j 3 --target tst_ui_homerail && ctest --preset termux -R homerail'`
  Expected: FAIL (`RailSwipe` desconhecido, depois os `hidden`).

- [ ] **Step 3: Implementar em `HomeRail.qml`**

  - `openness: dragging ? dragOpen : hidden ? -1 : expanded ? 1 : 0`; `shown` animado como hoje (`Behavior`, 220 ms).
  - `function widthAt(level: real): real` = `level < 0 ? railWidth * (1 + level) : railWidth + (openWidth - railWidth) * level`, e `levelAt(w: real): real` a inversa; `width: widthAt(shown)`. Os rótulos usam `Math.max(0, root.shown)` (opacidade e `visible`).
  - `beginPull()`: `pullFrom = shown` (uma `property real pullFrom`), `dragOpen = shown`, `dragging = true`. `pull(dx)`: `dragOpen = levelAt(clamp(widthAt(pullFrom) + dx, 0, openWidth))`. `endPull(velocity)`, o nível final `L`:
    ```
    if (velocity > 600)       L = Math.min(1, Math.floor(dragOpen) + 1)
    else if (velocity < -600) L = Math.max(-1, Math.ceil(dragOpen) - 1)
    else if (dragOpen > pullFrom) L = Math.min(1, Math.floor(dragOpen + 0.65))
    else                       L = Math.max(-1, Math.ceil(dragOpen - 0.65))
    ```
    e então `dragging = false; hidden = L === -1; expanded = L === 1; rest()`.
  - O timer: `Timer { id: idle; interval: root.hideAfter; onTriggered: if (root.canRest()) { root.expanded = false; root.hidden = true } }`. `function canRest(): bool` = `visible && !hidden && !touching && !dragging && !sortMenu.opened && !viewMenu.opened`. `function rest(): void` = `canRest() ? idle.restart() : idle.stop()`. Chame `rest()` em `onTouchingChanged`, `onExpandedChanged`, nos `onClosed` dos dois menus, e em `Component.onCompleted`.
  - `function wake(): void`: `hidden = false; expanded = false; rest()`; `onVisibleChanged: if (visible) wake()`.
  - Atualizar o comentário do topo: os três estados, os gestos na home inteira, os 300 ms.

- [ ] **Step 4: Implementar `RailSwipe.qml`**

  - `PointHandler` passivo (`target: null`, `acceptedButtons: Qt.LeftButton`, aceita toque e mouse): `onActiveChanged`: `rail.touching = active`; ao ficar ativo, `drag.enabled = !blocked && !sidewaysAt(content, point.pressPosition mapeado para content)`; ao soltar, `drag.enabled = Qt.binding(...)`/`true`.
  - `DragHandler { id: drag; target: null; yAxis.enabled: false }`: `onActiveChanged` → `rail.beginPull()` / `rail.endPull(velocity)`; `onActiveTranslationChanged` → guarda `centroid.velocity.x`, `rail.pull(activeTranslation.x)`. Um `onBlockedChanged` no root: `blocked` vira verdadeiro com o dedo na tela (a prévia começou) → `drag.enabled = false`.
  - `function sidewaysAt(item: Item, x: real, y: real): bool`: `childAt` recursivo; verdadeiro quando algum item no caminho tem `objectName === "sidewaysRow"`.
  - Sem `MouseArea`, sem aceitar eventos: os handlers só pegam a posse passiva, e o toque chega ao que está embaixo.

- [ ] **Step 5: Rodar e ver passar**

  Run: o mesmo do Step 2. Expected: PASS em todos.
  Se `theSidewaysRowScrollsInstead` ou `aTapOnAnIconStillChooses` falhar, o problema é a disputa de posse: confira `grabPermissions` do `DragHandler` (padrão: pode tomar dos itens) antes de mexer na lógica.

- [ ] **Step 6: qmllint e formato**

  Run: `./buildApk.py -k -o qmllint` (ou o `all_qmllint` do build). Expected: nenhum aviso da categoria compiler em `HomeRail.qml` e `RailSwipe.qml`. `clang-format --dry-run --Werror tests/tst_ui_homerail.cpp`.

- [ ] **Step 7: Commit**

  ```bash
  git add MediaPlayer/HomeRail.qml MediaPlayer/RailSwipe.qml MediaPlayer/CMakeLists.txt cmake/unity.cmake tests/tst_ui_homerail.cpp tests/CMakeLists.txt
  git commit -m "Home rail: hidden after 300 ms idle, swiped away and back"
  ```

### Task 2: a home usa o RailSwipe, e a borda esquerda é dela

**Files:**
- Modify: `MediaPlayer/HomeScreen.qml` (o `ColumnLayout` com `id: content` e `leftMargin: root.SafeArea.margins.left + rail.restWidth`, linha 168; o scrim com `Math.max(0, rail.shown)`; um `RailSwipe` depois do `HomeRail`, antes do `Toast`)
- Modify: `MediaPlayer/HomeRow.qml:35` (`objectName: "sidewaysRow"` na `ListView`)
- Modify: `cmake/unity.cmake` (tirar `HomeRow` de `qml_home_a`, `HomeScreen` já fora; tirar `src/systemgestures.cpp` de `BLOCK:system` e ele terminar com o `#include "moc_systemgestures.cpp"`, que já tem)
- Modify: `src/systemgestures.h:25`, `src/systemgestures.cpp:14-47`
- Modify: `MediaPlayer/Main.qml:1064-1067`

**Interfaces:**
- Consumes: `HomeRail.restWidth`, `HomeRail.shown`, `RailSwipe { rail, content, blocked }` (Task 1).
- Produces: `Q_INVOKABLE void SystemGestures::excludeSideBands(qreal top, qreal left_height, qreal right_height, qreal width)`: a faixa da esquerda e a da direita com alturas próprias; uma altura 0 não vira retângulo.

- [ ] **Step 1: `HomeScreen.qml`**

  `RailSwipe { anchors.fill: parent; rail: rail; content: content; blocked: root.preview !== null && root.preview.source.toString() !== "" }`. Atualizar o comentário do `ColumnLayout` ("Beside the rail folded"): segue a largura assentada, uma vez por mudança de estado.

- [ ] **Step 2: `HomeRow.qml`**: `objectName: "sidewaysRow"`.

- [ ] **Step 3: `SystemGestures`**: a nova assinatura; no laço, a esquerda com `left_height`, a direita com `right_height`, pulando a de altura 0. `clangd --check=src/systemgestures.cpp --check-locations=false` sem diagnóstico (precisa do `compile_commands.json` de um configure nativo).

- [ ] **Step 4: `Main.qml`**

  `SystemGestures.excludeSideBands((height - edgeBand) / 2, edgeBand, home.visible ? 0 : edgeBand, edgeWidth)`: na home, só a esquerda; no player, as duas, como hoje.

- [ ] **Step 5: Os testes de sempre**

  Run: `./buildApk.py -k` (as verificações: qmllint, clangd, clang-tidy nos arquivos fora dos blocos). Expected: nenhum achado.
  Push: `git push -u origin home-rail-hide`, então `gh run watch` da execução `Tests`. Expected: verde, `tst_ui_homerail` incluído.

- [ ] **Step 6: Commit**

  ```bash
  git add MediaPlayer/HomeScreen.qml MediaPlayer/HomeRow.qml cmake/unity.cmake src/systemgestures.h src/systemgestures.cpp MediaPlayer/Main.qml
  git commit -m "Home: the rail swiped anywhere, the left edge's band kept from Back"
  ```

### Task 3: no celular

- [ ] **Step 1:** `./buildApk.py` (build nativo, assina, instala com `adb install -r -g`, abre).
- [ ] **Step 2:** conferir com o usuário: a barra some 300 ms depois do toque; arrastar para a esquerda e para a direita no meio da grade; a borda esquerda no meio traz a barra e fora dela é o Voltar; uma fileira de "Para você" rola sem mexer na barra; segurar uma miniatura e deslizar move a prévia; Voltar com a barra aberta recolhe (Review Focus 5).
- [ ] **Step 3:** item no `TODO.md` com o que ficou por conferir, se algo ficar.

---

## Adendo: o cabeçalho B e as gavetas (spec, seção "Adendo")

### Task 4: as opções da lista no cabeçalho da home

**Files:**
- Create: `MediaPlayer/HomeTools.qml` (Ordenar, Visualização, Títulos `objectName: "namesButton"`, Adicionar esta pasta `objectName: "addFolderButton"`; `required property HomeFeed feed`, `property bool listTools`, `property bool inFolder`, `readonly property bool menuOpen`, `signal addFolder()`)
- Modify: `MediaPlayer/HomeRail.qml` (sai o bloco do meio, `listTools`, `inFolder`, `viewIcon()`; `property bool held` no lugar dos menus em `canRest()`; `readonly property real barsShown: 1 - Math.max(0, -shown)`)
- Modify: `MediaPlayer/HomeListBar.qml` (só o título), `MediaPlayer/HomeScreen.qml` (o `HomeTools` na linha do título; a linha com `Layout.preferredHeight: 56 * rail.barsShown`, `clip`; `rail.held: tools.menuOpen`)
- Modify: `cmake/unity.cmake` (tirar `HomeListBar`), `MediaPlayer/CMakeLists.txt`
- Test: `tests/tst_ui_hometitles.cpp` (o `namesButton` agora no `HomeTools`), `tests/tst_ui_homerail.cpp` (o menu do `HomeTools` segura a barra; `barsShown` 0 escondida, 1 recolhida)

Testes: `theViewButtonCyclesAndHoldPicks` (toque: `feed.view` passa à próxima; segurar abre o menu), `addFolderOnlyInAFolder` (invisível fora; dentro, um toque emite `addFolder`), `onlyWhereTheTilesHaveNoName` e `theButtonShowsAndHidesTheTitles` (de `hometitles`, no `HomeTools`), `anOpenMenuKeepsIt` (o menu do `HomeTools`), `theTopBarFollowsTheRail` (`barsShown` 1 → 0 ao esconder).

### Task 5: os cabeçalhos das gavetas

**Files:**
- Create: `MediaPlayer/IdleHide.qml` (`Item`: `property bool touching`, `property bool held`, `property int hideAfter: 300`, `property bool hidden`, `readonly property real shown` animado de 1 a 0, `function wake(): void`, `function rest(): void`; a contagem só começa no primeiro toque)
- Modify: `MediaPlayer/PlaylistInfo.qml`, `MediaPlayer/FileBrowserPanel.qml` (um `PointHandler` passivo → `touching`; a linha de botões e as abas com altura `× shown`, `visible: shown > 0`; `onVerticalOvershootChanged` da `TileView`: abaixo de -24 → `wake()`; `held: searchOpen`; `property alias headerHideAfter`; ao abrir, `wake()`)
- Modify: `tests/tst_ui_drawer.cpp` (`headerHideAfter: 600000` no `open()`)
- Create: `tests/tst_ui_drawerheader.cpp`

Testes: `theHeaderHidesAfterATouch` (um toque na lista, solta: `QTRY` o cabeçalho com altura 0), `pullingDownAtTheTopBringsItBack` (`drag(list, {0, +120})` com a lista no topo: o cabeçalho volta), `pullingDownMidListLeavesIt` (rolada, `drag {0,+60}`: continua escondido), `anOpenSearchKeepsIt`.

---

## Adendo: o Vulkanic Ashes no app, etapa 1 (spec, "Adendo de 2026-11-20")

### Task 6: as opções Vidro e Desfoque
- `src/preferences.{h,cpp}`: `Q_PROPERTY(bool glass …FINAL)` e `glassBlur`, chaves `glass`/`glassBlur`, padrão `true`. Teste em `tests/tst_preferences.cpp` (guarda e relê).
- `MediaPlayer/SettingsPanel.qml`: seção "Appearance" com dois `SettingsToggle` (`objectName` `glassToggle`, `blurToggle`; o segundo `enabled: Preferences.glass`). Teste de tela: um toque inverte a preferência.
- `lupdate` + tradução.

### Task 7: o Config.qml no Ashes escuro
- Valores escuros nos papéis atuais e os papéis novos do spec. Nenhum nome muda.

### Task 8: GlassSurface, as sombras e a saída
- `MediaPlayer/GlassSurface.qml`: `property Item backdrop`, `property color tint`, `property real shown` (0–1, a saída), lê `Preferences.glass`/`glassBlur`; `icons/glass-grain.svg`.
- `MediaPlayer/EasedShade.qml` (o degradê t² de 9 paradas, horizontal) e `MediaPlayer/BarShadow.qml` (a faixa com a máscara).
- Teste de tela `tst_ui_glass.cpp`: com as opções ligadas o efeito de desfoque existe e é visível; desligadas, não; a sombra some com `shown` 0.

### Task 9: a home
- `HomeScreen.qml`: o cabeçalho flutua, `GlassSurface` com a lista de fonte, `BarShadow`; `EasedShade` sobre o conteúdo; `HomeMediaView`/`HomeGrid`/`HomeMasonry`/`HomeFolders`/`HomePlaylists` ganham `topInset`.
- `HomeRail.qml`: `GlassSurface` + `RectangularShadow` que seguem `shown`.
- Miniaturas: `RectangularShadow` (`shadow-tile`).

### Task 10: as gavetas
- `PlaylistInfo.qml`, `FileBrowserPanel.qml`: `GlassSurface` (fonte vinda de `Main.qml`: `home` ou `videoOutput`), `drawerGlassColor`, `gradient-depth-panel`, a linha `gradient-edge`, o `BarShadow` sob as abas, a saída do cabeçalho.

### Task 11: Ashes, celular
- `drawerGlassColor` e `easing-exit` no Ashes; build no celular e medida de fps.
