# Visualizador de imagens próprio — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** um visualizador de imagens próprio, desenhado em blocos de textura na GPU, com rolagem suave de quadrinhos, decodificado pelas bibliotecas de cada formato (com SIMD) na owl-stl, e que o OwlView chama no lugar das imagens dentro do player.

**Architecture:** a owl-stl ganha o alvo `owl::image` (sem Qt: um `Decoder` por formato sobre a libjpeg-turbo, a libpng, a libwebp, a libavif, a libjxl, a giflib e a LibRaw), compilado pelo app a partir do código, como o `owl::vk`. O OwlView ganha, em `src/media/images/`, o `TileGrid` → `TileDecoder` → `TiledImage`/`AnimatedPicture` → `ZoomView`/`StripView`, o `ImageView` (a fila e a navegação) e a tela `ImageViewer.qml`, e tira do `PlayerSession` e da tela do player tudo o que é imagem. Nenhum decodificador do Qt.

**Tech Stack:** C++23, as bibliotecas de imagem do vcpkg (com SIMD), Qt 6.12.1 (Core, Gui, Quick, scene graph) só no app, `owl::async::Worker`, Qt Test pela tela (`tests/ui/uiharness`).

**Spec:** `docs/superpowers/specs/2026-12-15-visualizador-de-imagens-design.md`

**Mudança de rumo (2026-12-15, no meio da Task 3):** o usuário: "O código que depende de QT e QML você pode colocar dentro do app mesmo. Mas, por exemplo, o código que depende de lib png, lib jpeg, libxml, você deixa na STL", "não usa os decodificadores do Qt, usa os externos com SIMD de compilação"; e escolheu decodificadores próprios na stl. As Tasks 1 e 2 (feitas: o `TileGrid` e o `TileDecoder` sobre o `QImageReader`, no `owl::qt-image` da stl) vão para o app na Task 6, e o `TileDecoder` passa a usar o `owl::image`.

## Global Constraints

- Dois repositórios: a owl-stl (`/home/user/owl-stl`, `JoaoRoch4/owl-stl`) e o OwlView (este worktree, branch `claude/image-viewer-1797373148`). Os testes da stl moram no OwlView (`tests/`).
- A stl, `owl::image`: **sem Qt**; namespace `owl::image`; headers em `include/owl/image/`, fontes em `src/image/`; guards `OWL_IMAGE_<NOME>_H`; `// SPDX-License-Identifier: BSD-3-Clause`; Javadoc; inglês; erros por `std::expected<…, owl::image::Error>`, sem exceção; nenhum `std::function`.
- O `owl::image` vem pelo código: o app o pega por `FetchContent` (`owlimage`, `SOURCE_SUBDIR src/image`), no commit do `REF` do `ports/owl`; as bibliotecas, dos manifestos do vcpkg do app (`vcpkg.json` e `tests/vcpkg.json`): entram a `libjpeg-turbo`, a `libpng` e a `giflib` (a libwebp ganha a feature `anim`); a libavif (`dav1d`), a libjxl e a LibRaw já estão. Enquanto não há `REF` novo, compile com `-DFETCHCONTENT_SOURCE_DIR_OWLIMAGE=/home/user/owl-stl`.
- O que é Qt e QML fica no app, em `src/media/images/` (`owl::media::images`, pasta nova: `cmake/sourcedirs.cmake`, `docs/api/namespaces.dox`), no módulo QML do app (`io.qt.filenameprovider`) e no `MediaPlayer/`.
- Blocos de **512 × 512** (`kTileSize`); cada nível tem a metade do anterior; o nível 0 é o pixel real. Os pixels do `owl::image` são RGBA8 pré-multiplicados.
- Rolagem: `Config.flickDeceleration` (700) e `Config.flickVelocity` (6000); antecipação de **2 telas à frente, 1 atrás**.
- Nada é decodificado na thread da GUI; nada grava em disco na thread da GUI.
- O app: QML só para UI (decisões em C++), QML fortemente tipado, `Q_PROPERTY` `FINAL`, estilo Material, nenhum preto puro, ícones brancos pelo `Icon.qml` (invertidos no tema claro), log pelo `owl::core::applog`, endereços só em `src/core/addresses.h`, nenhum `reinterpret_cast` (`std::bit_cast`), mutex `owl::core::Mutex` com `OWL_GUARDED_BY`.
- Todo commit que muda o app sobe o patch do `VERSION`. Uma mudança de header da stl sobe a versão dela (`0.14.0` → `0.15.0` na Task 9).
- Testes: `cd tests && . /opt/owlview/env.sh && cmake --preset ci -DCMAKE_C_COMPILER=clang-23 -DCMAKE_CXX_COMPILER=clang++-23 -DFETCHCONTENT_SOURCE_DIR_OWLQT=/home/user/owl-stl -DFETCHCONTENT_SOURCE_DIR_OWLIMAGE=/home/user/owl-stl`; build em `build/build-tests`; rodar com `QT_QPA_PLATFORM=offscreen build/build-tests/tst_<nome>`. Nenhum raw string literal num `tst_*.cpp`. As imagens de teste que o Qt não escreve (AVIF, JXL, as animadas) são arquivos pequenos em `tests/data/images/`, feitos pelo `ffmpeg` (o comando de cada uma no `tests/data/images/README.md`).

## Review Focus

1. **Uma imagem enorme:** um PNG de 12 000 × 12 000 é lido em faixas (nunca inteiro); um AVIF ou JXL enorme fica no teto de 128 MB por nível; o app não morre. → `pngBandsBounded` (Task 4), `finestLevelUnderTheCap` (Task 6).
2. **Um arquivo de imagem corrompido ou ilegível** (bytes ao acaso, um JPEG cortado no meio): erro, sem queda nem tela branca muda; o deslizar continua. → `corruptFails`, `truncatedJpeg` (Task 3), `errorStatus` (Task 7), `aBrokenImageStillSwipes` (Task 12).
3. **Apagar a imagem aberta:** o visualizador vai para a próxima imagem, ou fecha se não sobrar nenhuma. → `deletingMovesOn` (Task 10).
4. **Uma fila sem outra imagem:** deslizar não trava nem entra em laço; um vídeo ao lado abre o player. → `aloneDoesNotLoop`, `loopQueueDoesNotSpin` (Task 10).
5. **Girar o celular ou mudar o tamanho da janela com zoom:** os blocos são recalculados e nada fica em branco. → `resizeKeepsCover` (Task 7).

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

### Task 3: `owl::image`: o núcleo e o JPEG (stl)

**Files:**
- Create: `/home/user/owl-stl/include/owl/image/{image.h,decoder.h,orientation.h,scale.h}`, `/home/user/owl-stl/src/image/{CMakeLists.txt,orientation.cpp,scale.cpp,open.cpp,jpeg.cpp}`
- Modify: `vcpkg.json` e `tests/vcpkg.json` (`libjpeg-turbo`, `libpng`, `giflib`; `libwebp` + `anim`), `cmake/owl.cmake` (`owl_add_owl_image()`: o `FetchContent` `owlimage`, a mesma checagem de versão), `tests/CMakeLists.txt`
- Test: `tests/tst_owlimage.cpp`

**Interfaces:**
- Produces (`owl::image`):
  - `struct Size { int width = 0; int height = 0; }`, `struct Rect { int x, y, width, height; }` (com `operator==` padrão).
  - `enum class Orientation : std::uint8_t` com os valores do EXIF (`kNormal = 1` … `kRotate270 = 8`); `Size shown(Size stored, Orientation)`; `Rect stored(Rect shown, Orientation, Size stored)`; `Pixels turned(Pixels, Orientation)`; `Orientation exifOrientation(std::span<const std::byte> tiff)` (`kNormal` sem a tag).
  - `struct Pixels { Size size; std::size_t stride = 0; std::unique_ptr<std::byte[]> data; }` — RGBA8 pré-multiplicado.
  - `Pixels downscale(const Pixels&, Size)` — média de área (a caixa de cada pixel de saída).
  - `enum class ErrorKind { kUnknownFormat, kCorrupt, kUnsupported }`, `struct Error { ErrorKind kind; std::string message; }`.
  - `class Decoder` (virtual): `size()` (o guardado), `orientation()`, `regions()` (lê uma região sem o quadro inteiro), `format()`, `std::expected<Pixels, Error> read(Rect stored, Size out)` (a região do quadro guardado, reduzida a `out`, ainda não virada).
  - `std::expected<std::unique_ptr<Decoder>, Error> open(std::span<const std::byte> file)` — pelo conteúdo; os bytes são de quem chama e vivem mais que o `Decoder`.
  - `JpegDecoder` (em `jpeg.cpp`): libjpeg-turbo, `JCS_EXT_RGBA`, a escala do IDCT (o maior `1/8 … 8/8` que não fica abaixo de `out`), `jpeg_crop_scanline` e `jpeg_skip_scanlines`, depois `downscale`; a orientação pelo APP1 `Exif`; erros pelo `setjmp` do `error_exit` (nada sai do `read` por exceção).

- [ ] **Step 1: Write the failing test** `tst_owlimage` (JPEGs feitos pelo `QImageWriter` do teste, qualidade 100, a imagem de blocos coloridos):
  - `opensJpeg`: 1600×1200 → `size() == {1600,1200}`, `format() == "jpeg"`, `regions()`.
  - `orientationFromExif` (data: as oito orientações escritas pelo `QImageWriter::setTransformation`) → `orientation()` igual, `shown()` certo.
  - `regionMatchesWhole` (data: `{0,0,512,512}`, `{1024,512,512,512}`, `{1536,1024,64,176}`): `read(r, r.size)` igual ao recorte do `QImage` lido inteiro, pixel a pixel (folga 2).
  - `scaledRegion`: `read({0,0,1024,1024}, {512,512})` igual à redução do recorte (folga 6).
  - `turnedRoundTrip` (data: as oito): `turned(read(stored(r)))` igual ao recorte de `shown` do `QImageReader` com `autoTransform` (folga 8).
  - `downscaleAverages`: 4×4 de dois tons → 2×2 com a média exata.
  - `corruptFails` (Review Focus 2): 100 bytes ao acaso → `kUnknownFormat`; um cabeçalho JPEG seguido de lixo → `kCorrupt`.
  - `truncatedJpeg` (Review Focus 2): um JPEG de 1600×1200 cortado na metade → `open` dá certo e o `read` da metade de baixo dá `kCorrupt` ou pixels, nunca queda.
- [ ] **Step 2: Run** — Expected: não compila.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: todos passam; a stl sozinha compila com `-DOWL_IMAGE=ON` e os avisos dela sem achado.
- [ ] **Step 5: Commit** (stl e app; o app sobe o patch).

### Task 4: PNG, WebP, AVIF, JPEG XL e RAW (stl)

**Files:**
- Create: `/home/user/owl-stl/src/image/{png.cpp,webp.cpp,avif.cpp,jxl.cpp,raw.cpp}`; `tests/data/images/` (`blocks.avif`, `blocks.jxl`, os RAW não: a LibRaw lê só o que tem câmera, testado pelo `open` de um DNG pequeno feito pelo teste, se a LibRaw o aceitar, senão só o `kUnsupported`) e `tests/data/images/README.md`
- Test: `tests/tst_owlimage.cpp`

**Interfaces:**
- `PngDecoder`: libpng progressiva por linha (`png_read_row`), RGBA8 (`png_set_expand`, `png_set_gray_to_rgb`, `png_set_strip_16`, `png_set_add_alpha`), pré-multiplicado; `regions()` verdadeiro: lê só até a última linha pedida, reduz enquanto lê (as linhas de entrada somadas na linha de saída) e guarda onde parou; um pedido abaixo segue dali, um acima recomeça. Entrelaçado (Adam7): o quadro inteiro do nível, `regions()` falso. A orientação pelo chunk `eXIf`.
- `WebpDecoder`: `WebPDecode` com `use_cropping` e `use_scaling`, `MODE_rgbA` (pré-multiplicado); a orientação pelo chunk `EXIF` (`WebPDemux`).
- `AvifDecoder` (libavif, dav1d), `JxlDecoder` (libjxl, `JXL_TYPE_UINT8`, 4 canais, `JxlDecoderSetKeepOrientation(true)` e a orientação do `JxlBasicInfo`), `RawDecoder` (LibRaw: `half_size` quando `out` cabe na metade): `regions()` falso; o `read` decodifica o quadro inteiro (o `TileDecoder` guarda um nível) e corta.

- [ ] **Step 1: Write the failing tests:** `pngRegion` (o mesmo de `regionMatchesWhole` em PNG), `pngScaled`, `pngAlphaPremultiplied` (um pixel (255,0,0,128) vira (128,0,0,128)), `pngBandsBounded` (Review Focus 1: um PNG de 8000 × 8000 lido em faixas de 512 linhas, o pico de memória do decodificador (um contador dele, `peakBytes()`) abaixo de 8000 × 4 × 1100), `pngInterlaced`, `webpRegionScaled`, `avifWhole`, `jxlWhole` (os de `tests/data/images/`, comparados com um PNG irmão da mesma imagem, folga do formato), `formatsBySniff` (cada um pelo conteúdo, com a extensão trocada).
- [ ] **Step 2: Run** — Expected: falham.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: todos passam.
- [ ] **Step 5: Commit** (stl e app).

### Task 5: Animações (stl)

**Files:**
- Create: `/home/user/owl-stl/include/owl/image/animation.h`, `/home/user/owl-stl/src/image/{animation.cpp,gif.cpp}` (o WebP e o AVIF animados nos arquivos deles); `tests/data/images/{spin.gif,spin.webp,spin.avif}` (3 quadros 64×64, 100 ms cada; o comando no README)
- Test: `tests/tst_owlimage.cpp`

**Interfaces:**
- `struct Frame { Pixels pixels; std::chrono::milliseconds duration; }`; `class Animation` (virtual): `size()`, `frameCount()`, `loops()` (0 = sempre), `std::expected<Frame, Error> next()` (o seguinte, voltando ao primeiro no fim), `rewind()`.
- `std::expected<std::unique_ptr<Animation>, Error> openAnimation(std::span<const std::byte>)`: GIF (giflib `DGifSlurp`, o descarte e a transparência de cada quadro compostos num quadro inteiro), WebP (`WebPAnimDecoder`), AVIF (`avifDecoderNextImage`). Uma imagem parada dá `kUnsupported`; um GIF de um quadro também (é parado). Duração 0 ou abaixo de 20 ms vale 100 ms (o que os navegadores fazem).
- `bool animated(std::span<const std::byte>)`: mais de um quadro, sem decodificar os pixels.

- [ ] **Step 1: Write the failing tests:** `gifFrames` (3 quadros, 100 ms, as cores de cada um), `webpFrames`, `avifFrames`, `stillIsNotAnimated`, `wrapsAround` (o quarto `next()` é o primeiro).
- [ ] **Step 2: Run** — Expected: falham.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: todos passam.
- [ ] **Step 5: Commit** (stl e app).

### Task 5b: SVG parado pela lunasvg (stl)

**Files:**
- Create: `/home/user/owl-stl/src/image/svg.cpp`; `tests/data/images/quads.svg` (100×100, quatro quadrados de 50 nas cores do `blocks`, um gradiente linear no de baixo à direita) e `tests/data/images/spin.svg` (um `<animateTransform>`), escritos à mão
- Modify: `/home/user/owl-stl/src/image/{formats.h,open.cpp,CMakeLists.txt}` (`find_package(lunasvg CONFIG)`, `lunasvg::lunasvg`), `/home/user/owl-stl/include/owl/image/decoder.h`, `vcpkg.json` e `tests/vcpkg.json` (`lunasvg`)
- Test: `tests/tst_owlimage.cpp`

**Interfaces:**
- `open()` reconhece o SVG pelo conteúdo (`isSvg`: depois do BOM, da declaração XML, de comentários e do DOCTYPE, a raiz é `<svg`); o `Decoder` dele tem `format() == "svg"`, `regions() == true`, `size()` do `width`/`height` do documento (sem eles, o `viewBox`; sem nenhum, `kCorrupt`), e o `read(region, out)` desenha só a região, numa escala `out / region` (a matriz da lunasvg: escala e translação), em RGBA pré-multiplicado (a lunasvg desenha em ARGB32 pré-multiplicado).
- `bool svgAnimated(std::span<const std::byte>)` em `decoder.h`: o SVG tem `<animate`, `<animateTransform`, `<animateColor`, `<animateMotion`, `<set` ou um `@keyframes` (sem desenhar nada). O app manda esse para o `VectorPicture`.

- [ ] **Step 1: Write the failing tests:** `svgWhole` (o `quads.svg` em 100×100: as quatro cores no meio de cada quadrado, ±1), `svgRegionSharp` (a região 40..60 × 40..60 lida em 200×200: a borda entre dois quadrados cai entre as colunas 99 e 100, sem cinza no meio), `svgGradient` (a cor muda ao longo do quadrado do gradiente), `svgAnimated` (verdadeiro no `spin.svg`, falso no `quads.svg` e num PNG), `svgBySniff` (com `<?xml …?>` e um comentário antes da raiz).
- [ ] **Step 2: Run** — Expected: falham.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: todos passam.
- [ ] **Step 5: Commit** (stl e app, com o `REF` novo).

### Task 6: `TileGrid` e `TileDecoder` no app, sobre o `owl::image`

**Files:**
- Move: `/home/user/owl-stl/{include/owl/external/qt/image,src/external/qt/image}/{tilegrid,tiledecoder}.*` → `src/media/images/{tilegrid,tiledecoder}.{h,cpp}` (namespace `owl::media::images`); sai o `owl::qt-image` da stl e do `cmake/owl.cmake`
- Create: `src/media/images/heifsource.{h,cpp}` (Android: o `HeifDecoder` atrás da interface `owl::image::Decoder`; fora do Android não existe)
- Modify: `CMakeLists.txt`, `cmake/sourcedirs.cmake`, `docs/api/namespaces.dox`, `tests/CMakeLists.txt`, `tests/tst_tilegrid.cpp`, `tests/tst_tiledecoder.cpp`

**Interfaces:**
- `TileDecoder` (mesma interface da Task 2): o arquivo mapeado (`QFile::map`, ou lido inteiro se o motor de arquivos não mapeia) e o `owl::image::Decoder` vivem juntos na fonte do worker; o bloco é `read(stored(área), tamanho no nível)` + `turned`, entregue num `QImage` `Format_RGBA8888_Premultiplied` que fica com os bytes (a função de limpeza do `QImage` solta os `Pixels`, sem cópia). `finestLevel()` = 0 quando `regions()`, senão o teto. Um `open()` de arquivo que não é imagem → `failed`.

- [ ] **Step 1:** os testes da Task 1 e 2 passam a compilar o código do app (`add_qt_test(tilegrid src/media/images/tilegrid.*)`, idem o decoder) — Expected antes da mudança: não compilam (os headers mudaram de lugar).
- [ ] **Step 2:** mover e trocar o `QImageReader` pelo `owl::image`.
- [ ] **Step 3: Run** `tst_tilegrid`, `tst_tiledecoder` — Expected: passam (os 15 de antes, o `regionTileOfTurnedJpeg` agora pelo libjpeg-turbo).
- [ ] **Step 4: Commit** (stl: sai o `owl::qt-image`; app: sobe o patch).

### Task 7: `TiledImage` (app)

**Files:**
- Create: `src/media/images/tiledimage.{h,cpp}` (`QML_ELEMENT` no módulo do app); no `AppTypes` dos testes
- Test: `tests/tst_ui_tiledimage.cpp` (`add_ui_test(tiledimage)`; a cena importa `io.qt.filenameprovider`)

**Interfaces:** as da antiga Task 3 (`source`, `imageSize`, `status`, `errorString`, `zoom`, `viewport`, `scrollDirection`, `screensAhead`, `uploadsPerFrame`, `textureBudget`, `sharpTiles`, `coarseTiles`, `missingTiles`, `textureCount`, `release()`), no namespace `owl::media::images`.

- [ ] **Step 1: Write the failing test:** `readySharp`, `zoomInIsSharpAgain`, `uploadsPerFrameCap`, `releaseAndBack`, `resizeKeepsCover` (Review Focus 5), `errorStatus` (Review Focus 2).
- [ ] **Step 2: Run** — Expected: falha (`TiledImage is not a type`).
- [ ] **Step 3: Implement** (um `QSGSimpleTextureNode` por bloco, um nó por nível, o mais grosso por baixo; a textura apagada na thread de render; no máximo `uploadsPerFrame` texturas novas por quadro).
- [ ] **Step 4: Run** — Expected: 6 passam; `tst_ui_viewmenu` e `tst_ui_feednav` continuam passando.
- [ ] **Step 5: Commit** (sobe o patch).

### Task 8: `ZoomView`, `StripView` e `AnimatedPicture` (app)

**Files:**
- Create: `MediaPlayer/ZoomView.qml`, `MediaPlayer/StripView.qml`, `src/media/images/animatedpicture.{h,cpp}` (`QQuickItem`: os quadros do `owl::image::Animation` num worker, um à frente, cada um uma textura; `source`, `paused`, `status`, `imageSize`)
- Test: `tests/tst_ui_zoomview.cpp`, `tests/tst_ui_stripview.cpp`, `tests/tst_ui_animatedpicture.cpp`

**Interfaces:** `ZoomView` e `StripView` como na antiga Task 4 (agora no módulo `MediaPlayer`, com Material); `AnimatedPicture` toca os quadros no ritmo de cada `duration` (um `QTimer` na GUI, o próximo quadro já decodificado), `paused` para.

- [ ] **Step 1: Write the failing tests:** os 7 do `tst_ui_zoomview` e os 4 do `tst_ui_stripview` da antiga Task 4; `tst_ui_animatedpicture`: `plays` (o `spin.gif` passa pelos 3 quadros: a cor no centro muda, `QTRY`), `pauses` (`paused: true` → a cor fica).
- [ ] **Step 2: Run** — Expected: falham.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: todos passam.
- [ ] **Step 5: Commit** (sobe o patch).

### Task 9: A stl publicada e o app no `REF` novo

**Files:**
- Modify: `/home/user/owl-stl/CMakeLists.txt` e `/home/user/owl-stl/vcpkg.json` (versão `0.15.0`), `/home/user/owl-stl/CLAUDE.md` (o `owl::image` na lista de alvos: o que é, os pedidos do usuário com a data, as bibliotecas e o SIMD, onde estão os testes)
- Modify: `ports/owl/portfile.cmake` (`REF`, `SHA512`), `ports/owl/vcpkg.json` (`0.15.0`)

- [ ] **Step 1:** commit e push da stl no branch da sessão e PR em rascunho.
- [ ] **Step 2:** o `REF`, o `SHA512` e a versão no app.
- [ ] **Step 3: Run** um configure dos testes sem os `FETCHCONTENT_SOURCE_DIR_*` e os testes das Tasks 3–8 — Expected: passam.
- [ ] **Step 4: Commit** no app.

### Task 10: `ImageView` e `ImagePages` (app)

**Files:**
- Create: `src/media/images/imageview.{h,cpp}`, `src/media/images/imagepages.{h,cpp}`
- Test: `tests/tst_imageview.cpp`; `tests/CMakeLists.txt` (`add_qt_test(imageview …)` e os dois no `AppTypes`)

**Interfaces:**
- Consumes: `owl::library::playlist::PlayQueue` (a ordem pelo `nextIndex`/`previousIndex`), `owl::media::formats::mediaKindOf`, `isVectorImage`, `owl::image::svgAnimated`, `owl::image::animated` e `owl::image::open` (o tamanho e a orientação), `owl::library::database::sources::nameOf`, `owl::core::SettingsWriter::write`.
- Produces:
  - `class ImagePages : public QAbstractListModel` (papéis `source` e `imageSize`): as imagens paradas e não animadas da fila, na ordem dela, com o tamanho lido (com a orientação) pelo `owl::image` num `owl::async::Worker`; `Q_INVOKABLE int rowOf(const QUrl& source) const;`.
  - `class ImageView : public QObject` (`QML_ELEMENT`): `enum class Kind { Still, Animated, Vector, Long }` (`Q_ENUM`; `Long` = parada com altura > 3 × largura; `Vector` = só o SVG animado, `owl::image::svgAnimated`; o SVG parado é `Still` ou `Long`); propriedades `source`, `kind`, `size`, `index` (entre as imagens), `count` (imagens da fila), `open`, `continuous` (gravada em `viewer/continuous`), `pages` (`ImagePages*`, `CONSTANT`); `Q_INVOKABLE void show(owl::library::playlist::PlayQueue* queue, int row);` `next()`, `previous()`, `close()`, `removed(const QUrl& source)`; sinais `videoWanted(owl::library::playlist::PlayQueue* queue, int row)`, `closed()`.
  - **Navegação** (Ruling sobre o spec, que diz "pulam" e "um vídeo no caminho abre o player"): `next()` vai à entrada seguinte da fila; se ela é imagem, mostra; se é vídeo ou áudio, emite `videoWanted(queue, row)`; sem seguinte, não faz nada. `index`/`count` contam só imagens ("3 / 48"). Ao andar, `queue->setCurrentIndex(row)` (como tocar faz hoje). Nunca mais de `count()` passos (uma fila em repetição não gira para sempre).
  - O tipo e o tamanho de `show()` são lidos fora da thread da GUI; até chegarem, `kind` é `Still` e `size` vazio.

- [ ] **Step 1: Write the failing test** `tst_imageview` (uma `SnapshotQueue` com `a.png, b.jpg, c.mp4, d.gif, e.svg`, os arquivos gerados num `QTemporaryDir`):
  - `showSetsState`: `show(q, 0)` → `source == a.png`, `index == 0`, `count == 4`, `open`.
  - `nextAndPrevious`: `next()` → `b.jpg`, `index == 1`; `previous()` → `a.png`.
  - `videoInThePath`: de `b.jpg`, `next()` → `videoWanted(q, 2)` 1 vez, `source` continua `b.jpg`.
  - `kinds`: `d.gif` animado → `Animated`; `e.svg` com um `<animateTransform>` → `Vector`; um `f.svg` parado → `Still`; PNG 720×3000 → `Long`.
  - `aloneDoesNotLoop` (Review Focus 4): fila só com `a.png`, `next()` → nada muda, nenhum sinal.
  - `loopQueueDoesNotSpin` (Review Focus 4): fila `a.png, c.mp4` com `setLoop(true)`: `next()` duas vezes termina (um `videoWanted`, sem travar).
  - `deletingMovesOn` (Review Focus 3): em `b.jpg`, `removed(b.jpg)` → vai para a próxima imagem (`source == d.gif`); com uma só imagem, `removed` → `closed` e `open == false`.
  - `continuousIsKept`: `continuous = true` → `QSettings` `viewer/continuous == true` (pelo `SettingsWriter`, sem worker no teste: grava na hora).
  - `pagesAreStills`: `pages()->rowCount() == 2` (`a.png`, `b.jpg`) e `QTRY` o `imageSize` de cada um.
- [ ] **Step 2: Run** — Expected: não compila.
- [ ] **Step 3: Implement** `ImageView` e `ImagePages`.
- [ ] **Step 4: Run** — Expected: 9 passam.
- [ ] **Step 5: Commit** (sobe o patch).

### Task 11: Imagens de links (app)

**Files:**
- Modify: `src/media/images/imageview.{h,cpp}` (um link `http(s)` é baixado para `<cache>/viewer/<hash>.<ext>` antes de mostrar, pelo `owl::connection::web::filefetch::fetch` num `owl::async::Worker`; `source` passa a ser o arquivo do cache; `Q_PROPERTY(bool fetching …)`, `Q_PROPERTY(QString errorString …)` (vazio quando abriu; o texto do erro de busca ou de leitura) e `Q_PROPERTY(QUrl placeholder …)` (a miniatura da entrada, o papel `kThumbnailRole` da fila); o caminho da pasta pelo `QStandardPaths::CacheLocation`, os 50 mais novos)
- Test: `tests/tst_imageview.cpp`

- [ ] **Step 1: Write the failing test** `remoteIsFetched`: um `QTcpServer` local que responde um PNG 64×64 → `show()` de `http://127.0.0.1:<porta>/x.png` dá `fetching == true` e depois `QTRY` `source` um arquivo local que existe e `fetching == false`; `remoteFailureFails`: 404 → `QTRY` `errorString` não vazio, `fetching == false`.
- [ ] **Step 2: Run** — Expected: falha.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — Expected: os 11 do `tst_imageview` passam.
- [ ] **Step 5: Commit** (sobe o patch).

### Task 12: A tela `ImageViewer.qml` (app)

**Files:**
- Create: `MediaPlayer/ImageViewer.qml`; ícones `MediaPlayer/icons/continuous.svg` (Lucide `rows-3`, ISC, traço branco), se faltar algum da barra
- Modify: `MediaPlayer/CMakeLists.txt`
- Test: `tests/tst_ui_imageviewer.cpp` (`add_ui_test(imageviewer)`)

**Interfaces:**
- Consumes: `ImageView` (Task 10/11), `ZoomView`, `StripView`, `AnimatedPicture` (Task 8), `FileActions` e a `InfoWindow` do app.
- Produces: `ImageViewer` (`required property ImageView view`; sinais `infoWanted(url source)`, `shareWanted(url source)`, `deleteWanted(url source)`), objectNames `viewerBar`, `viewerBack`, `viewerInfo`, `viewerShare`, `viewerDelete`, `viewerContinuous`, `viewerCount`, `zoomView`, `stripView`, `animatedPicture`, `vectorPicture`.
- O que mostra: `Still` → `ZoomView`; `Long` ou `continuous` → `StripView` com `view.pages` (posicionado na página de `view.source`); `Animated` → `AnimatedPicture` (um toque no terço do meio pausa/continua, fora dele mostra a barra); `Vector` (um SVG animado) → o `VectorPicture` do app; um SVG parado vai pelo `ZoomView` como as outras. A barra de vidro some 3 s depois de aparecer; um toque a traz. O fundo é a cor de fundo do tema (`Config`), nunca preto puro. `swipedNext/Previous` → `view.next()/previous()`. O "3 / 48" é `view.index + 1` / `view.count`. Um erro (`status === Error` ou `errorString`) mostra uma linha de texto "Couldn't open this image" no meio, e o deslizar continua.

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

### Task 13: O app usa o visualizador e o player esquece as imagens

**Files:**
- Modify: `src/media/playback/playersession.{h,cpp}` (saem `image`, `imageAnimated`, `imageVector`, `imageSize`, `imageLong`, `showImage`, `setImage`, `imageChanged` e o que o `PlayerRest` e o `Shape` faziam por imagem; o `load()` de uma imagem solta o player (`stop`, `setSource({})`, o descanso) e emite `imageWanted(owl::library::playlist::PlayQueue* queue, int row)`), `src/media/playback/mediainfo.cpp`, `src/presentation/ui/backstack.h` (o `BackPlace` ganha `bool viewer`)
- Modify: `MediaPlayer/UiMain.qml` (o `ImageView` e o `ImageViewer` como camada acima da Home; `session.imageWanted` → `imageView.show`; `imageView.videoWanted` → `session.playFrom(queue, row)`; o Voltar e o `BackStack`; o app em segundo plano → `release()` dos blocos e o `MemoryCare`; sai todo `showingImage`), `MediaPlayer/PlayerControls.qml`, `MediaPlayer/VideoStage.qml` (saem o `showingImage`, os `Image`, o `AnimatedImage` e o `ComicView`; o `VectorPicture` vai para o `ImageViewer`), `MediaPlayer/CMakeLists.txt` (sai o `ComicView.qml`)
- Delete: `MediaPlayer/ComicView.qml`
- Modify: `.github/x11/tours/photo.sh` (abre a `photo.png` e confere a tela do visualizador sem a barra do player)
- Test: `tests/tst_backstack.cpp` (o lugar `viewer`), `tests/tst_ui_controlssurface.cpp` e os outros que citavam `showingImage` (ajustados), X11

- [ ] **Step 1: Write the failing test** em `tst_backstack`: `viewerIsAPlace` — `visit({viewer: true})` depois da Home, `back()` volta à Home.
- [ ] **Step 2: Run** — Expected: falha (`viewer` não existe no `BackPlace`).
- [ ] **Step 3: Implement** o `BackPlace::viewer`, o `imageWanted`, a camada no `UiMain` e a limpeza do player; `grep -rn "showingImage\|imageLong\|session.image\|ComicView" MediaPlayer MediaControls src` não acha nada.
- [ ] **Step 4: Run** `tst_backstack`, todos os `tst_ui_*`, o app offscreen 15 s (`QT_QPA_PLATFORM=offscreen timeout 15 build/build-linux-ci/MediaPlayerApp --scratch`, nenhuma linha `unavailable`, `non-existent`, `ReferenceError`, `TypeError`) e o `all_qmllint` (nenhum achado fora do "can be shadowed" local) — Expected: tudo passa.
- [ ] **Step 5: Commit** (sobe o patch), push, o PR em rascunho e os Tests, o Build APK e o X11 na nuvem.

### Task 14: Versão, tradução, documentos, perf

**Files:**
- Modify: `VERSION`, `i18n/qtmediaplayer_pt_BR.ts`, `src/CLAUDE.md` (o visualizador: onde mora, o `ImageView`, o player sem imagens), `TODO.md` ("Testar no celular": o visualizador, a rolagem de um capítulo e de uma tira longa medida pela ponte de debug, o `uploadsPerFrame` e o `textureBudget` ajustados no celular; o ASTC depois), `docs/file-index.md`, `docs/file-index.pt-BR.md`

- [ ] **Step 1:** `lupdate` e a tradução das entradas novas; **Run** `lrelease i18n/qtmediaplayer_pt_BR.ts -qm /tmp/x.qm` — Expected: `0 unfinished`.
- [ ] **Step 2:** os documentos.
- [ ] **Step 3: Run** o `perf` da rolagem no Xvfb (o app rolando um capítulo de 40 páginas pelo `xdotool`, como no perfil de rolagem anterior) — Expected: nenhum trecho da thread da GUI ou de render acima de 16 ms; anote o resultado no `TODO.md`.
- [ ] **Step 4: Commit** e push; os Tests, o Build APK e o X11 verdes.
