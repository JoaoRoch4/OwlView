# Visualizador de imagens próprio — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** um visualizador de imagens próprio, desenhado em blocos de textura na GPU, com rolagem suave de quadrinhos, que mora na owl-stl e que o OwlView chama no lugar das imagens dentro do player.

**Architecture:** a owl-stl ganha o alvo `owl::qt-image` e o módulo QML estático `Owl.Image` (`TileGrid` → `TileDecoder` → `TiledImage` → `ZoomView`/`StripView`), compilados pelo app a partir do código, como o `owl::qt-core`. O OwlView ganha o `ImageView` (a fila e a navegação), a tela `ImageViewer.qml` e tira do `PlayerSession` e da tela do player tudo o que é imagem.

**Tech Stack:** C++23, Qt 6.12.1 (Core, Gui, Quick, scene graph), `owl::async::Worker`, Qt Test pela tela (`tests/ui/uiharness`).

**Spec:** `docs/superpowers/specs/2026-12-15-visualizador-de-imagens-design.md`

## Global Constraints

- Dois repositórios: a owl-stl (`/home/user/owl-stl`, `JoaoRoch4/owl-stl`) e o OwlView (este worktree, branch `claude/image-viewer-1797373148`). Os testes da stl moram no OwlView (`tests/`).
- A stl: namespace `owl::external::qt::image`; headers em `include/owl/external/qt/image/`, fontes em `src/external/qt/image/`; guards `OWL_EXTERNAL_QT_IMAGE_<NOME>_H`; `// SPDX-License-Identifier: BSD-3-Clause`; Javadoc; inglês; nada do app (nem `PlayQueue`, nem `Config`, nem `FileActions`).
- O `owl::qt-image` nunca vem pelo vcpkg: o app o pega por `FetchContent` (`SOURCE_SUBDIR src/external/qt`), no commit do `REF` do `ports/owl`. Enquanto não há `REF` novo, compile o app e os testes com `-DFETCHCONTENT_SOURCE_DIR_OWLQT=/home/user/owl-stl`.
- Blocos de **512 × 512** (`kTileSize`); cada nível tem a metade do anterior; o nível 0 é o pixel real.
- Rolagem: `Config.flickDeceleration` (700) e `Config.flickVelocity` (6000), passados pelo app; antecipação de **2 telas à frente, 1 atrás**.
- Nada é decodificado na thread da GUI; nada grava em disco na thread da GUI.
- O app: QML só para UI (decisões em C++), QML fortemente tipado, `Q_PROPERTY` `FINAL`, estilo Material, nenhum preto puro, ícones brancos pelo `Icon.qml` (invertidos no tema claro), log pelo `owl::core::applog`, endereços só em `src/core/addresses.h`, nenhum `reinterpret_cast`, mutex `owl::core::Mutex` com `OWL_GUARDED_BY`.
- Todo commit que muda o app sobe o patch do `VERSION` (hoje `0.1.34-beta`). Uma mudança de header da stl sobe a versão dela (hoje `0.14.0` → `0.15.0`).
- Testes: `cd tests && . /opt/owlview/env.sh && cmake --preset ci -DCMAKE_C_COMPILER=clang-23 -DCMAKE_CXX_COMPILER=clang++-23 -DFETCHCONTENT_SOURCE_DIR_OWLQT=/home/user/owl-stl`; build em `build/build-tests`; rodar com `QT_QPA_PLATFORM=offscreen build/build-tests/tst_<nome>`. Nenhum raw string literal num `tst_*.cpp`.

## Review Focus

1. **Uma imagem enorme num formato sem leitura por região** (um PNG de 12 000 × 12 000): a memória fica no teto; o zoom só fica mais nítido até o nível que cabe nele, e o app não morre. → teste `finestLevelUnderTheCap` (Task 2).
2. **Um arquivo de imagem corrompido ou ilegível:** o visualizador mostra que não abriu, sem tela branca muda nem queda, e o deslizar continua indo para a próxima. → `corruptFileFails` (Task 2), `errorStatus` (Task 3), `aBrokenImageStillSwipes` (Task 8).
3. **Apagar a imagem aberta** (o 🗑 da barra): o visualizador vai para a próxima imagem, ou fecha se não sobrar nenhuma. → `deletingMovesOn` (Task 6).
4. **Uma fila sem outra imagem** (uma imagem só, ou só vídeos em volta): deslizar não trava nem entra em laço; um vídeo ao lado abre o player. → `aloneDoesNotLoop`, `loopQueueDoesNotSpin` (Task 6).
5. **Girar o celular ou mudar o tamanho da janela com zoom:** os blocos são recalculados, o zoom continua dentro dos limites e nada fica em branco. → `resizeKeepsCover` (Task 3).

---

### Task 1: `TileGrid` e o alvo `owl::qt-image` (stl)

**Files:**
- Create: `/home/user/owl-stl/include/owl/external/qt/image/tilegrid.h`, `/home/user/owl-stl/src/external/qt/image/tilegrid.cpp`
- Modify: `/home/user/owl-stl/src/external/qt/CMakeLists.txt` (o alvo `owl-qt-image`, alias `owl::qt-image`, `OWL_VERSION`, as mesmas opções do `owl-qt-core`; `Qt6::Core` e `Qt6::Gui` por ora)
- Modify: `cmake/owl.cmake` (o `owl_add_owl_qt()` confere também a `OWL_VERSION` do `owl::qt-image`)
- Test: `tests/tst_tilegrid.cpp`, `tests/CMakeLists.txt` (`add_qt_test(tilegrid)` linkando `owl::qt-image`)

**Interfaces:**
- Produces:
  - `struct TileKey { int level; int column; int row; friend auto operator<=>(const TileKey&, const TileKey&) = default; };` com `qHash(TileKey)`.
  - `class TileGrid` (valor, sem `QObject`): `static constexpr int kTileSize = 512;` `TileGrid(QSize image_size, QSize view_pixels);` `int levelCount() const;` `QSize levelSize(int level) const;` (`ceil(size / 2^level)`) `int levelFor(double zoom) const;` (zoom = pixels mostrados por pixel da imagem; o maior nível com `2^level <= 1/zoom`, entre 0 e `levelCount()-1`) `int coarsest() const;` `QRect tileRect(TileKey key) const;` (em pixels do nível) `QRectF tileArea(TileKey key) const;` (em pixels do nível 0) `QList<TileKey> tilesIn(int level, const QRectF& area) const;` (área em pixels do nível 0) `QList<TileKey> wanted(const QRectF& visible, double zoom, QPointF direction, double ahead = 2, double behind = 1) const;`.
  - `levelCount()`: o primeiro nível que cabe em `view_pixels` (largura e altura) é o último; uma imagem que já cabe tem 1 nível.
  - `wanted()`: primeiro os blocos de `visible` no nível de `levelFor(zoom)`, do centro para fora; depois os que entram ao deslocar `visible` até `ahead` telas no sentido `direction` (unitário em x ou y; `(0,0)` = parado, sem antecipação); depois até `behind` telas no sentido contrário; sem repetir.

- [ ] **Step 1: Write the failing test** `tst_tilegrid` com:
  - `levels`: `TileGrid({4000,3000},{720,1604})` → `levelCount()==4`, `levelSize(1)=={2000,1500}`, `levelSize(3)=={500,375}`, `coarsest()==3`.
  - `levelForZoom`: `levelFor(1.0)==0`, `levelFor(2.0)==0`, `levelFor(0.5)==1`, `levelFor(0.3)==1`, `levelFor(0.18)==2`, `levelFor(0.01)==3`.
  - `tileCountAndEdges`: no nível 0 há 8 × 6 blocos; `tileRect({0,7,5})=={3584,2560,416,440}`.
  - `smallImageOneLevel`: `TileGrid({300,200},{720,1604}).levelCount()==1`.
  - `wantedVisibleFirstThenAhead`: tira `{720,30000}`, `visible={0,0,720,1604}`, zoom 1, direção `(0,1)` → os 4 primeiros são as linhas 0–3 da coluna 0 (em qualquer ordem dentro delas); a lista termina na linha 9 (1604 + 2×1604 = 4812 px → linha 9); nenhuma linha atrás (já está no topo).
  - `wantedStillHasNoAhead`: o mesmo com direção `(0,0)` → só as linhas 0–3.
- [ ] **Step 2: Run** `QT_QPA_PLATFORM=offscreen build/build-tests/tst_tilegrid` — Expected: não compila (`tilegrid.h` não existe).
- [ ] **Step 3: Implement** `TileGrid` em `tilegrid.{h,cpp}` e o alvo `owl-qt-image` (estático) no `src/external/qt/CMakeLists.txt`; no app, `cmake/owl.cmake` passa o `owl::qt-image` adiante e o `tests/CMakeLists.txt` o linka.
- [ ] **Step 4: Run** o teste — Expected: `Totals: 8 passed` (6 + init/cleanup), 0 failed.
- [ ] **Step 5: Commit** na stl (`git -C /home/user/owl-stl add … && commit`) e no app (o teste e o CMake).

### Task 2: `TileDecoder` (stl)

**Files:**
- Create: `/home/user/owl-stl/include/owl/external/qt/image/tiledecoder.h`, `/home/user/owl-stl/src/external/qt/image/tiledecoder.cpp`
- Test: `tests/tst_tiledecoder.cpp` (as imagens geradas pelo próprio teste num `QTemporaryDir`)

**Interfaces:**
- Consumes: `TileKey`, `TileGrid` (Task 1); `owl::async::Worker` e `owl::external::qt::async::run` (stl).
- Produces:
  - `struct TileImage { TileKey key; QImage image; int generation = 0; };` — o formato do bloco; o ASTC entra depois aqui (comentário dizendo onde).
  - `class TileDecoder : public QObject`: `explicit TileDecoder(QObject* parent = nullptr);` `void open(const QString& path);` `void request(const QList<TileKey>& keys);` (troca a fila pendente; o bloco em curso termina) `void close();` `void setMaxLevelBytes(qint64 bytes);` (padrão `128 * 1024 * 1024`) `int finestLevel() const;` sinais `opened(QSize size, int generation)` (o tamanho já com a rotação EXIF), `failed(QString reason, int generation)`, `decoded(owl::external::qt::image::TileImage tile)`.
  - Leitura: com `QImageIOHandler::ClipRect` suportado, cada bloco por `setClipRect` (+ `setScaledClipRect` nos níveis > 0); sem ele, o nível inteiro uma vez por `setScaledSize`, guardado (um nível por vez) e cortado. `finestLevel()` = o menor nível cujo `w*h*4` cabe em `maxLevelBytes` quando não há leitura por região (0 quando há).
  - `generation` sobe a cada `open()`; um resultado de uma geração velha não é emitido.

- [ ] **Step 1: Write the failing test** `tst_tiledecoder`:
  - `opensJpegSize`: JPEG 3000×2000 → `opened({3000,2000}, g)`.
  - `exifRotation`: JPEG 3000×2000 gravado com `QImageWriter::setTransformation(QImageIOHandler::TransformationRotate90)` → `opened({2000,3000}, g)`.
  - `regionTileMatchesCrop`: PNG 1600×1200 de cor por bloco (cada bloco 512 pintado com uma cor sua) → o bloco `{0,1,1}` decodificado tem `512×512` e a cor do bloco (1,1) no centro; o bloco `{0,3,2}` tem `64×176`.
  - `levelTileIsHalf`: o mesmo PNG, bloco `{1,0,0}` tem `512×512` e o pixel (300,300) tem a cor do bloco (1,1) do nível 0.
  - `finestLevelUnderTheCap` (Review Focus 1): PNG 2000×2000 com `setMaxLevelBytes(4 * 1000 * 1000)` → `finestLevel()==1`; um pedido de `{0,0,0}` é atendido no nível 1 (o `TileImage.key.level == 1`).
  - `corruptFileFails` (Review Focus 2): um arquivo `.jpg` com 100 bytes aleatórios → `failed(…)`, nenhum `opened`.
  - `oldGenerationIsDropped`: `open(a)`, `request(...)`, `open(b)` antes do fim → nenhum `decoded` com a geração de `a` depois do `opened` de `b`.
- [ ] **Step 2: Run** — Expected: não compila.
- [ ] **Step 3: Implement** `TileDecoder` (um `owl::async::Worker` membro, declarado por último; o resultado volta pela `run(...)` à thread do decoder).
- [ ] **Step 4: Run** — Expected: 7 testes passam.
- [ ] **Step 5: Commit** (stl e app).

### Task 3: `TiledImage` e o módulo `Owl.Image` (stl)

**Files:**
- Create: `/home/user/owl-stl/include/owl/external/qt/image/tiledimage.h`, `/home/user/owl-stl/src/external/qt/image/tiledimage.cpp`
- Modify: `/home/user/owl-stl/src/external/qt/CMakeLists.txt` (`qt_add_qml_module(owl-qt-image URI Owl.Image VERSION 1.0 STATIC …)`, `Qt6::Quick`; o plugin `owl-qt-imageplugin`)
- Modify: `cmake/owl.cmake`, `CMakeLists.txt` (o app linka `owl::qt-image` e `owl-qt-imageplugin`, como os `*plugin` dos módulos dele), `src/main.cpp` (`Q_IMPORT_QML_PLUGIN(Owl_ImagePlugin)`), `tests/CMakeLists.txt` (o `add_ui_test` linka os dois)
- Test: `tests/tst_ui_tiledimage.cpp`

**Interfaces:**
- Consumes: `TileGrid`, `TileDecoder`, `TileImage`.
- Produces: `class TiledImage : public QQuickItem` (`QML_ELEMENT`, em `Owl.Image`):
  - `Q_PROPERTY(QUrl source …)`, `Q_PROPERTY(QSize imageSize READ … NOTIFY imageSizeChanged)`, `enum class Status { Null, Loading, Ready, Error }` (`Q_ENUM`) com `Q_PROPERTY(Status status …)`, `Q_PROPERTY(QString errorString …)`.
  - `Q_PROPERTY(qreal zoom …)` (pixels lógicos mostrados por pixel da imagem; o item não muda o próprio tamanho: quem o usa põe `width: imageSize.width * zoom`).
  - `Q_PROPERTY(QRectF viewport …)` (a parte do item que está na tela, em coordenadas do item), `Q_PROPERTY(QPointF scrollDirection …)`, `Q_PROPERTY(qreal screensAhead … = 2)`, `Q_PROPERTY(int uploadsPerFrame … = 4)`, `Q_PROPERTY(qint64 textureBudget … = 64 MiB)`.
  - Leitura para testes e a ponte de debug: `Q_PROPERTY(int sharpTiles READ … NOTIFY tilesChanged)` (blocos da tela no nível certo), `coarseTiles` (cobertos por um nível mais grosso), `missingTiles` (cobertos por nada; parado e pronto, sempre 0).
  - `Q_INVOKABLE void release();` (solta as texturas; voltam ao ser vistas de novo).
  - O nível `coarsest()` é pedido primeiro e fica sempre (é o que cobre a tela enquanto o nítido chega). No `updatePaintNode`, no máximo `uploadsPerFrame` texturas novas por quadro; o resto espera o quadro seguinte (`update()`). Acima do `textureBudget`, sai o bloco mais longe do `viewport`.
  - `devicePixelRatio` da janela entra no zoom ao escolher o nível.

- [ ] **Step 1: Write the failing test** `tst_ui_tiledimage` (`import Owl.Image`, `TiledImage { width: imageSize.width * zoom; height: imageSize.height * zoom }` numa janela 360×802):
  - `readySharp`: PNG 1600×1200, `zoom: 0.225` (cabe na largura), `viewport` = o item inteiro → `QTRY_COMPARE(status, Ready)`, `QTRY_COMPARE(missingTiles, 0)`, `QTRY_COMPARE(coarseTiles, 0)`.
  - `zoomInIsSharpAgain`: depois, `zoom: 1`, `viewport {0,0,360,802}` → `missingTiles == 0` no primeiro quadro e `QTRY_COMPARE(coarseTiles, 0)`.
  - `uploadsPerFrameCap`: `uploadsPerFrame: 1` → depois de um quadro (`QTRY` no `frameSwapped`), `sharpTiles <= 1`; com o tempo chega a todos.
  - `releaseAndBack`: `release()` → `sharpTiles == 0`; um `update` do `viewport` traz de volta (`QTRY_COMPARE(coarseTiles, 0)`).
  - `resizeKeepsCover` (Review Focus 5): com `zoom: 1`, a janela vai para 802×360 e o `viewport` muda junto → `missingTiles == 0` em todo quadro, até `coarseTiles == 0`.
  - `errorStatus` (Review Focus 2): arquivo corrompido → `QTRY_COMPARE(status, Error)`, `errorString` não vazio.
- [ ] **Step 2: Run** — Expected: falha (`module "Owl.Image" is not installed`).
- [ ] **Step 3: Implement** o `TiledImage` (um `QSGNode` por bloco com `QSGSimpleTextureNode` e `window()->createTextureFromImage`; a textura apagada na thread de render) e o módulo; no app, o plugin linkado e importado.
- [ ] **Step 4: Run** — Expected: 6 passam; `tst_ui_viewmenu` e `tst_ui_feednav` continuam passando (o import novo não quebra a cena).
- [ ] **Step 5: Commit** (stl e app).

### Task 4: `ZoomView` e `StripView` (stl, QML)

**Files:**
- Create: `/home/user/owl-stl/src/external/qt/image/ZoomView.qml`, `/home/user/owl-stl/src/external/qt/image/StripView.qml` (no `QML_FILES` do `Owl.Image`)
- Test: `tests/tst_ui_zoomview.cpp`, `tests/tst_ui_stripview.cpp`

**Interfaces:**
- Consumes: `TiledImage` (Task 3).
- Produces:
  - `ZoomView` (um `Flickable` com um `TiledImage`): `required property url source`; `property color background`; `property real flickDeceleration`, `maximumFlickVelocity`; `readonly property real fitZoom` (a imagem inteira na tela; uma tira longa (`altura > 3 × largura`) encaixa na largura); `property real zoom`; `readonly property real pixelZoom` (1 pixel da imagem = 1 pixel da tela, `1 / Screen.devicePixelRatio`); limites `fitZoom … 2 × pixelZoom`; `readonly property alias status` do `TiledImage`; sinais `tapped(point position)`, `swipedNext()`, `swipedPrevious()`. Toque duplo alterna `fitZoom` ↔ `pixelZoom` em volta do ponto tocado; a pinça (`PinchHandler`) muda o `zoom` em volta do centro; com zoom acima do encaixe, um dedo arrasta, e o deslizar para o lado só vira `swiped*` com a borda já alcançada. O `viewport` e o `scrollDirection` do `TiledImage` vêm do `contentX/Y` e do `verticalVelocity/horizontalVelocity`.
  - `StripView` (um `ListView` vertical): `required property QAbstractItemModel pages`, com os papéis `source` (url) e `imageSize` (size); cada delegate é um `TiledImage` na largura (`zoom: width / imageSize.width`), altura pela proporção, sem espaço entre eles; `cacheBuffer` = 2 telas; o `viewport` de cada delegate é a interseção dele com a tela; `scrollDirection` pelo `verticalVelocity`; `readonly property int page` (a página no topo); `property color background`, `flickDeceleration`, `maximumFlickVelocity`; sinais `tapped(point position)`, `swipedNext()`, `swipedPrevious()` (deslizar para o lado).

- [ ] **Step 1: Write the failing tests**
  - `tst_ui_zoomview`: `startsFit` (`zoom == fitZoom` e a imagem inteira visível); `doubleTapPixelZoom` (`QTest` toque duplo no centro → `QTRY_COMPARE(zoom, pixelZoom)`; outro → `fitZoom`); `pinchZooms` (dois pontos por `QTest::touchEvent` num `QPointingDevice` de tela de toque, afastando → `zoom > fitZoom`); `swipeAtFit` (arrastar 200 px para a esquerda → `swipedNext` 1 vez); `swipeWhileZoomedPans` (com `pixelZoom`, arrastar no meio → `contentX` muda e `swipedNext` 0 vezes); `tapSignals` (um toque → `tapped` 1 vez, depois do tempo do toque duplo); `longStripFitsWidth` (720×30000 → `zoom * 720 == width`).
  - `tst_ui_stripview` (rolagem suave): 3 páginas PNG 720×2000 num modelo de teste (`QStandardItemModel` com os dois papéis): `stacksAtWidth` (cada delegate tem a largura da vista e altura 2000 × largura/720); `scrollNeverBlank` (`mousePress` e 40 `mouseMove` de 20 px para cima, depois um flick; a cada passo, em todo delegate visível, `missingTiles == 0`); `pageFollows` (depois de rolar até o fim, `page == 2`); `sidewaysSwipe` (arrastar 200 px para a esquerda → `swipedNext`).
- [ ] **Step 2: Run** — Expected: falha (`ZoomView is not a type`).
- [ ] **Step 3: Implement** os dois QML (Material só no app; aqui só `QtQuick`), tipados (nada de `var`, funções anotadas).
- [ ] **Step 4: Run** — Expected: 7 + 4 passam.
- [ ] **Step 5: Commit** (stl e app).

### Task 5: A stl publicada e o app no `REF` novo

**Files:**
- Modify: `/home/user/owl-stl/CMakeLists.txt` e `/home/user/owl-stl/vcpkg.json` (versão `0.15.0`), `/home/user/owl-stl/CLAUDE.md` (o `owl::qt-image` na lista de alvos: o que é, o pedido do usuário com a data, onde estão os testes)
- Modify: `ports/owl/portfile.cmake` (`REF` = o commit da stl, `SHA512` de `https://github.com/JoaoRoch4/owl-stl/archive/<REF>.tar.gz`), `ports/owl/vcpkg.json` (`0.15.0`)

- [ ] **Step 1:** commit e push da stl no branch da sessão (`claude/exciting-cannon-gdelux`; se o PR anterior já entrou na `main` dela, o branch recomeça da `main` como manda a regra do git) e PR em rascunho.
- [ ] **Step 2:** o `REF`, o `SHA512` (`curl -sL …/archive/<REF>.tar.gz | sha512sum`) e a versão no app.
- [ ] **Step 3: Run** um configure dos testes **sem** `FETCHCONTENT_SOURCE_DIR_OWLQT` (busca do GitHub) e `tst_tilegrid`, `tst_tiledecoder`, `tst_ui_tiledimage`, `tst_ui_zoomview`, `tst_ui_stripview` — Expected: todos passam.
- [ ] **Step 4: Commit** no app.

### Task 6: `ImageView` e `ImagePages` (app)

**Files:**
- Create: `src/media/images/imageview.{h,cpp}`, `src/media/images/imagepages.{h,cpp}` (pasta nova: `cmake/sourcedirs.cmake`, `CMakeLists.txt`, `docs/api/namespaces.dox` com `owl::media::images`)
- Test: `tests/tst_imageview.cpp`; `tests/CMakeLists.txt` (`add_qt_test(imageview …)` e os dois no `AppTypes`)

**Interfaces:**
- Consumes: `owl::library::playlist::PlayQueue` (a ordem pelo `nextIndex`/`previousIndex`), `owl::media::formats::mediaKindOf`, `isAnimatedImage`, `isVectorImage`, `owl::library::database::sources::nameOf`, `owl::core::SettingsWriter::write`.
- Produces:
  - `class ImagePages : public QAbstractListModel` (papéis `source` e `imageSize`): as imagens paradas e não animadas da fila, na ordem dela, com o tamanho lido (com EXIF) num `owl::async::Worker`; `Q_INVOKABLE int rowOf(const QUrl& source) const;`.
  - `class ImageView : public QObject` (`QML_ELEMENT`): `enum class Kind { Still, Animated, Vector, Long }` (`Q_ENUM`; `Long` = parada com altura > 3 × largura); propriedades `source`, `kind`, `size`, `index` (entre as imagens), `count` (imagens da fila), `open`, `continuous` (gravada em `viewer/continuous`), `pages` (`ImagePages*`, `CONSTANT`); `Q_INVOKABLE void show(owl::library::playlist::PlayQueue* queue, int row);` `next()`, `previous()`, `close()`, `removed(const QUrl& source)`; sinais `videoWanted(owl::library::playlist::PlayQueue* queue, int row)`, `closed()`.
  - **Navegação** (Ruling sobre o spec, que diz "pulam" e "um vídeo no caminho abre o player"): `next()` vai à entrada seguinte da fila; se ela é imagem, mostra; se é vídeo ou áudio, emite `videoWanted(queue, row)`; sem seguinte, não faz nada. `index`/`count` contam só imagens ("3 / 48"). Ao andar, `queue->setCurrentIndex(row)` (como tocar faz hoje). Nunca mais de `count()` passos (uma fila em repetição não gira para sempre).
  - O tipo e o tamanho de `show()` são lidos fora da thread da GUI; até chegarem, `kind` é `Still` e `size` vazio.

- [ ] **Step 1: Write the failing test** `tst_imageview` (uma `SnapshotQueue` com `a.png, b.jpg, c.mp4, d.gif, e.svg`, os arquivos gerados num `QTemporaryDir`):
  - `showSetsState`: `show(q, 0)` → `source == a.png`, `index == 0`, `count == 4`, `open`.
  - `nextAndPrevious`: `next()` → `b.jpg`, `index == 1`; `previous()` → `a.png`.
  - `videoInThePath`: de `b.jpg`, `next()` → `videoWanted(q, 2)` 1 vez, `source` continua `b.jpg`.
  - `kinds`: `d.gif` animado → `Animated`; `e.svg` → `Vector`; PNG 720×3000 → `Long`.
  - `aloneDoesNotLoop` (Review Focus 4): fila só com `a.png`, `next()` → nada muda, nenhum sinal.
  - `loopQueueDoesNotSpin` (Review Focus 4): fila `a.png, c.mp4` com `setLoop(true)`: `next()` duas vezes termina (um `videoWanted`, sem travar).
  - `deletingMovesOn` (Review Focus 3): em `b.jpg`, `removed(b.jpg)` → vai para a próxima imagem (`source == d.gif`); com uma só imagem, `removed` → `closed` e `open == false`.
  - `continuousIsKept`: `continuous = true` → `QSettings` `viewer/continuous == true` (pelo `SettingsWriter`, sem worker no teste: grava na hora).
  - `pagesAreStills`: `pages()->rowCount() == 2` (`a.png`, `b.jpg`) e `QTRY` o `imageSize` de cada um.
- [ ] **Step 2: Run** — Expected: não compila.
- [ ] **Step 3: Implement** `ImageView` e `ImagePages`.
- [ ] **Step 4: Run** — Expected: 9 passam.
- [ ] **Step 5: Commit** (sobe o patch).

### Task 7: Imagens de links (app)

**Files:**
- Modify: `src/media/images/imageview.{h,cpp}` (um link `http(s)` é baixado para `<cache>/viewer/<hash>.<ext>` antes de mostrar, pelo `owl::connection::web::filefetch::fetch` num `owl::async::Worker`; `source` passa a ser o arquivo do cache; `Q_PROPERTY(bool fetching …)`, `Q_PROPERTY(QString errorString …)` (vazio quando abriu; o texto do erro de busca ou de leitura) e `Q_PROPERTY(QUrl placeholder …)` (a miniatura da entrada, o papel `kThumbnailRole` da fila); o caminho da pasta pelo `QStandardPaths::CacheLocation`, os 50 mais novos)
- Test: `tests/tst_imageview.cpp`

- [ ] **Step 1: Write the failing test** `remoteIsFetched`: um `QTcpServer` local que responde um PNG 64×64 → `show()` de `http://127.0.0.1:<porta>/x.png` dá `fetching == true` e depois `QTRY` `source` um arquivo local que existe e `fetching == false`; `remoteFailureFails`: 404 → `QTRY` `errorString` não vazio, `fetching == false`.
- [ ] **Step 2: Run** — Expected: falha.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: os 11 do `tst_imageview` passam.
- [ ] **Step 5: Commit** (sobe o patch).

### Task 8: A tela `ImageViewer.qml` (app)

**Files:**
- Create: `MediaPlayer/ImageViewer.qml`; ícones `MediaPlayer/icons/continuous.svg` (Lucide `rows-3`, ISC, traço branco), se faltar algum da barra
- Modify: `MediaPlayer/CMakeLists.txt`
- Test: `tests/tst_ui_imageviewer.cpp` (`add_ui_test(imageviewer)`)

**Interfaces:**
- Consumes: `ImageView` (Task 6/7), `ZoomView`, `StripView` (Task 4), `FileActions` e a `InfoWindow` do app.
- Produces: `ImageViewer` (`required property ImageView view`; sinais `infoWanted(url source)`, `shareWanted(url source)`, `deleteWanted(url source)`), objectNames `viewerBar`, `viewerBack`, `viewerInfo`, `viewerShare`, `viewerDelete`, `viewerContinuous`, `viewerCount`, `zoomView`, `stripView`, `animatedPicture`, `vectorPicture`.
- O que mostra: `Still` → `ZoomView`; `Long` ou `continuous` → `StripView` com `view.pages` (posicionado na página de `view.source`); `Animated` → `AnimatedImage` (um toque no terço do meio pausa/continua, fora dele mostra a barra); `Vector` → o `VectorPicture` do app. A barra de vidro some 3 s depois de aparecer; um toque a traz. O fundo é a cor de fundo do tema (`Config`), nunca preto puro. `swipedNext/Previous` → `view.next()/previous()`. O "3 / 48" é `view.index + 1` / `view.count`. Um erro (`status === Error` ou `errorString`) mostra uma linha de texto "Couldn't open this image" no meio, e o deslizar continua.

- [ ] **Step 1: Write the failing test** `tst_ui_imageviewer` (o `ImageView` de verdade com uma `SnapshotQueue` de 3 PNGs, um GIF e um MP4):
  - `noPlayerControls`: nenhum item com objectName `seekBar`, `playButton`, `controlsSurface` na cena.
  - `swipeGoesOn`: arrastar no `zoomView` 200 px para a esquerda → `QTRY_COMPARE(view.index, 1)`; para a direita → 0.
  - `tapTogglesBar`: um toque → `viewerBar.opacity` 1; outro → `QTRY` 0.
  - `doubleTapZooms`: toque duplo → `zoomView.zoom == zoomView.pixelZoom`.
  - `gifTapPauses`: no GIF, um toque no centro → `animatedPicture.paused == true`; outro → `false`.
  - `continuousStacks`: tocar em `viewerContinuous` → `stripView` visível e `view.continuous == true`.
  - `countShown`: `viewerCount.text == "1 / 4"`.
  - `aBrokenImageStillSwipes` (Review Focus 2): a segunda imagem corrompida → a linha de erro aparece, e arrastar segue para a terceira.
  - `backCloses`: tocar em `viewerBack` → `view.open == false`.
- [ ] **Step 2: Run** — Expected: falha (`ImageViewer` não existe).
- [ ] **Step 3: Implement** o QML.
- [ ] **Step 4: Run** — Expected: 9 passam.
- [ ] **Step 5: Commit** (sobe o patch).

### Task 9: O app usa o visualizador e o player esquece as imagens

**Files:**
- Modify: `src/media/playback/playersession.{h,cpp}` (saem `image`, `imageAnimated`, `imageVector`, `imageSize`, `imageLong`, `showImage`, `setImage`, `imageChanged` e o que o `PlayerRest` e o `Shape` faziam por imagem; o `load()` de uma imagem solta o player (`stop`, `setSource({})`, o descanso) e emite `imageWanted(owl::library::playlist::PlayQueue* queue, int row)`), `src/media/playback/mediainfo.cpp`, `src/presentation/ui/backstack.h` (o `BackPlace` ganha `bool viewer`)
- Modify: `MediaPlayer/UiMain.qml` (o `ImageView` e o `ImageViewer` como camada acima da Home; `session.imageWanted` → `imageView.show`; `imageView.videoWanted` → `session.playFrom(queue, row)`; o Voltar e o `BackStack`; o app em segundo plano → `release()` dos blocos e o `MemoryCare`; sai todo `showingImage`), `MediaPlayer/PlayerControls.qml`, `MediaPlayer/VideoStage.qml` (saem o `showingImage`, os `Image`, o `AnimatedImage`, o `VectorPicture` e o `ComicView`), `MediaPlayer/CMakeLists.txt` (sai o `ComicView.qml`)
- Delete: `MediaPlayer/ComicView.qml`
- Modify: `.github/x11/tours/photo.sh` (abre a `photo.png` e confere a tela do visualizador sem a barra do player)
- Test: `tests/tst_backstack.cpp` (o lugar `viewer`), `tests/tst_ui_controlssurface.cpp` e os outros que citavam `showingImage` (ajustados), X11

- [ ] **Step 1: Write the failing test** em `tst_backstack`: `viewerIsAPlace` — `visit({viewer: true})` depois da Home, `back()` volta à Home.
- [ ] **Step 2: Run** — Expected: falha (`viewer` não existe no `BackPlace`).
- [ ] **Step 3: Implement** o `BackPlace::viewer`, o `imageWanted`, a camada no `UiMain` e a limpeza do player; `grep -rn "showingImage\|imageLong\|session.image\|ComicView" MediaPlayer MediaControls src` não acha nada.
- [ ] **Step 4: Run** `tst_backstack`, todos os `tst_ui_*`, o app offscreen 15 s (`QT_QPA_PLATFORM=offscreen timeout 15 build/build-linux-ci/MediaPlayerApp --scratch`, nenhuma linha `unavailable`, `non-existent`, `ReferenceError`, `TypeError`) e o `all_qmllint` (nenhum achado fora do "can be shadowed" local) — Expected: tudo passa.
- [ ] **Step 5: Commit** (sobe o patch), push, o PR em rascunho e os Tests, o Build APK e o X11 na nuvem.

### Task 10: Versão, tradução, documentos, perf

**Files:**
- Modify: `VERSION`, `i18n/qtmediaplayer_pt_BR.ts`, `src/CLAUDE.md` (o visualizador: onde mora, o `ImageView`, o player sem imagens), `TODO.md` ("Testar no celular": o visualizador, a rolagem de um capítulo e de uma tira longa medida pela ponte de debug, o `uploadsPerFrame` e o `textureBudget` ajustados no celular; o ASTC depois), `docs/file-index.md`, `docs/file-index.pt-BR.md`

- [ ] **Step 1:** `lupdate` e a tradução das entradas novas; **Run** `lrelease i18n/qtmediaplayer_pt_BR.ts -qm /tmp/x.qm` — Expected: `0 unfinished`.
- [ ] **Step 2:** os documentos.
- [ ] **Step 3: Run** o `perf` da rolagem no Xvfb (o app rolando um capítulo de 40 páginas pelo `xdotool`, como no perfil de rolagem anterior) — Expected: nenhum trecho da thread da GUI ou de render acima de 16 ms; anote o resultado no `TODO.md`.
- [ ] **Step 4: Commit** e push; os Tests, o Build APK e o X11 verdes.
