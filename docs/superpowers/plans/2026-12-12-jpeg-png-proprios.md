# JPEG e PNG pelo libjpeg-turbo e pelo libpng — plano

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a foto do player e as miniaturas decodificadas pelo libjpeg-turbo (NEON) e pelo libpng do vcpkg, no lugar dos leitores do Qt.

**Architecture:** dois plugins de formato estáticos do app (`qowljpeg`, `qowlpng`) no molde do `qavif`/`qjxl` (`src/media/formats/`), importados no `main.cpp`. O `qjpeg` do Qt ganharia do plugin do app (ver abaixo), então a biblioteca dele sai do APK pelo Gradle; o PNG do Qt é embutido no QtGui e perde para um plugin.

**Tech Stack:** C++23, Qt 6.12.1 (`QImageIOHandler`/`QImageIOPlugin`), libjpeg-turbo 3.2.0 (API libjpeg, `JPEG::JPEG`), libpng 1.6.59 (`PNG::PNG`), Qt Test.

**Spec:** `docs/superpowers/specs/2026-12-12-jpeg-png-proprios-design.md`

## O que o teste de prioridade mostrou (2026-12-12, Qt 6.12.1 de desktop)

Um programa com um plugin estático de chaves `jpeg`, `jpg` e `png`:

- **JPEG:** o `qjpeg` dinâmico do Qt ganha, pelo caminho e pelo conteúdo (o `QImageReader` usa o primeiro plugin da chave, e os dinâmicos vêm antes). O `QT_PLUGIN_PATH` não muda isso; `QCoreApplication::setLibraryPaths({})` muda. Por isso o `libplugins_imageformats_qjpeg_*.so` sai do APK (Tarefa 3), e os testes limpam as pastas de plugins.
- **PNG:** o plugin ganha pelo caminho; pelo conteúdo, só se o `capabilities()` reconhecer a assinatura com o formato vazio.

## Global Constraints

- Só leitura; JPEG 2000, APNG e escrita ficam com o Qt ou fora.
- Regras do `CLAUDE.md`: namespace `owl::media::formats`, Javadoc, `std::bit_cast` (nenhum `reinterpret_cast`), clang-format, `#include "moc_<name>.cpp"` se houver `Q_OBJECT` num header, nada de disco na thread da tela.
- Dependências novas só estas duas, nos dois manifestos: `"libjpeg-turbo"` e `"libpng"` em `vcpkg.json` e em `tests/vcpkg.json`.
- Testes rodam na nuvem (`gh workflow run tests.yml --ref ccr-fa2da33a-q869o9 -R JoaoRoch4/OwlView`); o celular não compila aqui.
- O commit que liga os plugins ao app (Tarefa 3) sobe o `VERSION` de `0.1.0-beta` para `0.1.1-beta`.

## Review Focus

1. **JPEG cortado no fim** (download pela metade): sem travar nem fechar o app; o `read()` devolve a imagem com o resto cinza, como o `qjpeg`. Teste na Tarefa 1.
2. **Cabeçalho inválido** (um `.jpg` que é HTML, um `.png` vazio): `read()` devolve `false`, sem `longjmp` atravessando objetos C++ vivos. Testes nas Tarefas 1 e 2.
3. **Orientação 6 do EXIF com `scaledSize`** (a foto de celular em pé, aberta no tamanho da tela): as mesmas dimensões que o Qt dá. Teste na Tarefa 1.
4. **Foto enorme** (panorama de 12000×3000) pedida no tamanho da tela: decodificada pela escala do DCT, sem alocar a imagem inteira. Teste na Tarefa 1.
5. **PNG de 16 bits e PNG com paleta e `tRNS`**: cores e transparência certas. Testes na Tarefa 2.

---

### Task 1: o leitor de JPEG

**Files:**
- Create: `src/media/formats/jpeghandler.h`, `src/media/formats/jpeghandler.cpp`, `src/media/formats/jpeg.json`
- Modify: `CMakeLists.txt` (o alvo `qowljpeg`, ao lado do `qavif`), `vcpkg.json`, `tests/vcpkg.json`, `tests/CMakeLists.txt`
- Test: `tests/tst_jpeghandler.cpp`

**Interfaces:**
- Produces:
  - `class owl::media::formats::JpegHandler : public QImageIOHandler` com `static bool canRead(QIODevice* device)` (os bytes `FF D8 FF` por `peek`), `bool canRead() const override`, `bool read(QImage* image) override`, `QVariant option(ImageOption) const override`, `void setOption(ImageOption, const QVariant&) override`, `bool supportsOption(ImageOption) const override` para `Size`, `ScaledSize` e `ImageTransformation`; `int lastDecodedWidth() const` (a largura que o libjpeg entregou antes da redução final, para o teste do panorama).
  - `QImageIOHandler::Transformations exifTransformation(QByteArrayView app1)`: a tag `0x0112` de um segmento APP1 `Exif\0\0` (TIFF `II` ou `MM`), `TransformationNone` se faltar ou estiver quebrada.
  - `class OwlJpegPlugin : public QImageIOPlugin` (`Q_PLUGIN_METADATA(... FILE "jpeg.json")`), chaves `["jpeg", "jpg"]`, MIME `image/jpeg`; `capabilities()` responde `CanRead` para essas chaves e, com a chave vazia, para um dispositivo que `JpegHandler::canRead` aceita.
  - Alvo CMake `qowljpeg` (`qt_add_plugin(... STATIC CLASS_NAME OwlJpegPlugin PLUGIN_TYPE imageformats)`, `find_package(JPEG REQUIRED)`, `JPEG::JPEG`); o mesmo alvo em `tests/CMakeLists.txt`.

- [ ] **Step 1: Write the failing test** `tests/tst_jpeghandler.cpp`. As fotos são geradas no teste (`QImage` com faixas de cor, salvas pelo `qjpeg` em memória; o EXIF é um segmento APP1 inserido depois do `FF D8`). Cada caso compara `JpegHandler` com o `QImageReader` do Qt lendo os mesmos bytes (o `initTestCase` não limpa as pastas de plugins: o Qt é a referência).
  - `sameAsQt()`: 640×480 colorida; dimensões iguais e diferença média por canal ≤ 2.
  - `scaledToTheScreen()`: 4000×3000 com `ScaledSize` 1080×810 → 1080×810, diferença média ≤ 3.
  - `exifOrientations()` (dados 1 a 8): `option(ImageTransformation)` igual ao do Qt; e com `QImageReader::setAutoTransform(true)` pelo plugin (via `QImageReader(&buffer, "jpeg")` com o plugin importado e as pastas limpas num caso à parte) as dimensões finais iguais às do Qt.
  - `orientationSixScaled()`: orientação 6, 4000×3000, `ScaledSize` como o `QQuickImage` pede para uma tela de 1080×2400 → mesmas dimensões que o Qt.
  - `grayAndCmyk()`: uma escala de cinza (`Format_Grayscale8`) e uma CMYK (montada no teste pelo próprio libjpeg-turbo, `in_color_space = JCS_CMYK`) → formatos e pixels como os do Qt (diferença média ≤ 2).
  - `truncatedTail()`: os bytes cortados em 60% → `read()` verdadeiro, 640×480.
  - `notAJpeg()`: `"<html>"` → `canRead` falso e `read()` falso.
  - `hugePanoramaScaled()`: 12000×3000 com `ScaledSize` 1600×400 → 1600×400; a imagem intermediária decodificada não passa de 3000×750 (o handler expõe isso só para o teste: `int lastDecodedWidth() const`).
  - `exifTransformationParses()`: APP1 com `II` e com `MM`, orientação 3 → `TransformationRotate180`; APP1 cortado → `TransformationNone`.

- [ ] **Step 2: Run test to verify it fails**

Commit e push; `gh workflow run tests.yml --ref ccr-fa2da33a-q869o9 -R JoaoRoch4/OwlView`. Expected: a execução falha ao compilar o `tst_jpeghandler` (`jpeghandler.h` não existe).

- [ ] **Step 3: Implement `JpegHandler`, `exifTransformation` e `OwlJpegPlugin`**

  - Fonte do libjpeg: um `jpeg_source_mgr` que lê do `QIODevice` em blocos de 64 KB (o `content://` do Android chega como dispositivo, não caminho); no fim dos dados, os dois bytes `FF D9` (o que o libjpeg faz com um arquivo cortado).
  - Erros: `error_exit` faz `longjmp` para um `setjmp` numa função que só guarda tipos triviais e o `jpeg_decompress_struct`; `output_message` vira `qWarning`.
  - `jpeg_save_markers(JPEG_APP0 + 1, 0xFFFF)` e `JPEG_APP0 + 2` (o ICC: `jpeg_read_icc_profile` → `QColorSpace::fromIccProfile`).
  - Escala: a maior `scale_denom` em {1, 2, 4, 8} (`scale_num` 1) cujo resultado ainda cobre o `ScaledSize` nas duas medidas; depois `QImage::scaled(..., Qt::SmoothTransformation)` até o tamanho pedido.
  - Saída: `JCS_EXT_BGRX` em `Format_RGB32` (cor), `JCS_GRAYSCALE` em `Format_Grayscale8`, CMYK convertido como o `qjpeg` (Adobe invertido).
  - O `ImageTransformation` vem do EXIF; o handler não gira a imagem (o `QImageReader` gira com o `autoTransform`).

- [ ] **Step 4: Run test to verify it passes**

Commit, push e o mesmo `gh workflow run tests.yml`. Expected: `tst_jpeghandler` passa (`gh run view <id> --log | grep -A3 "tst_jpeghandler"` mostra `Totals: … 0 failed`).

- [ ] **Step 5: Commit** — `git add src/media/formats/jpeg* tests/tst_jpeghandler.cpp CMakeLists.txt tests/CMakeLists.txt vcpkg.json tests/vcpkg.json` e commit "Leitor de JPEG pelo libjpeg-turbo (plugin qowljpeg, ainda não ligado ao app)". Sem subir o `VERSION`: o app ainda não o importa.

### Task 2: o leitor de PNG

**Files:**
- Create: `src/media/formats/pnghandler.h`, `src/media/formats/pnghandler.cpp`, `src/media/formats/png.json`
- Modify: `CMakeLists.txt` (o alvo `qowlpng`), `tests/CMakeLists.txt`
- Test: `tests/tst_pnghandler.cpp`

**Interfaces:**
- Produces: `class owl::media::formats::PngHandler : public QImageIOHandler` com a mesma forma do `JpegHandler` (`static bool canRead(QIODevice*)` pelos 8 bytes da assinatura PNG, `Size` e `ScaledSize`); `class OwlPngPlugin` com a chave `["png"]`, MIME `image/png`, `capabilities()` como o do JPEG; alvo `qowlpng` com `find_package(PNG REQUIRED)` e `PNG::PNG`.

- [ ] **Step 1: Write the failing test** `tests/tst_pnghandler.cpp`, com PNGs gerados pelo próprio libpng no teste (o Qt não escreve paleta com `tRNS` nem 16 bits por canal em todos os casos), comparados com o leitor embutido do Qt:
  - `rgbAndRgba()`: 300×200 RGB e RGBA → pixels idênticos aos do Qt.
  - `paletteWithTrns()`: paleta de 4 cores, uma transparente → `hasAlphaChannel()` e o alfa de cada pixel como o do Qt.
  - `sixteenBit()`: RGB 16 bits → 8 bits, diferença máxima por canal ≤ 1.
  - `grayAndGrayAlpha()`: cinza 8 bits e cinza com alfa → como o Qt.
  - `interlaced()`: Adam7 → idêntico ao não entrelaçado.
  - `scaled()`: 2000×1000 com `ScaledSize` 500×250 → 500×250.
  - `notAPng()`: 8 bytes errados → `canRead` falso, `read()` falso; um PNG cortado no meio do `IDAT` → `read()` falso sem travar.

- [ ] **Step 2: Run test to verify it fails** — como na Tarefa 1; Expected: `pnghandler.h` não existe.

- [ ] **Step 3: Implement `PngHandler` e `OwlPngPlugin`**

  - Leitura pelo `png_set_read_fn` a partir do `QIODevice`; erros com o `setjmp(png_jmpbuf(...))`, na mesma disciplina da Tarefa 1.
  - Transformações: `png_set_strip_16`, `png_set_palette_to_rgb`, `png_set_tRNS_to_alpha`, `png_set_gray_to_rgb` (cinza com alfa) ou saída `Format_Grayscale8` (cinza sem alfa), `png_set_bgr` + `png_set_filler(0xFF, PNG_FILLER_AFTER)`, `png_set_interlace_handling`; saída `Format_ARGB32` com alfa, `Format_RGB32` sem. O gama (`gAMA`) e o `iCCP` como o `qpng` (o `QColorSpace` da imagem).
  - `ScaledSize`: decodifica inteiro e reduz com `Qt::SmoothTransformation` (o PNG não tem escala na decodificação).
  - APNG: o plugin lê só a imagem padrão, como o Qt.

- [ ] **Step 4: Run test to verify it passes** — Expected: `tst_pnghandler` com `0 failed`.

- [ ] **Step 5: Commit** — "Leitor de PNG pelo libpng (plugin qowlpng, ainda não ligado ao app)".

### Task 3: ligar os dois ao app, medir e conferir na tela

**Files:**
- Modify: `src/main.cpp` (`Q_IMPORT_PLUGIN(OwlJpegPlugin)` e `Q_IMPORT_PLUGIN(OwlPngPlugin)`, com os outros), `CMakeLists.txt` (`qowljpeg` e `qowlpng` no `target_link_libraries` do `MediaPlayerApp`, onde estão `qavif`, `qjxl` e `qraw`), `android/build.gradle.kts` (`packaging.jniLibs.excludes += "**/libplugins_imageformats_qjpeg_*.so"`, com o motivo num comentário), `src/media/formats/jpeghandler.cpp` e `pnghandler.cpp` (a linha de log), `VERSION` (`0.1.1-beta`), `src/CLAUDE.md` (a lista do `media/formats/`), `docs/file-index.md`, `TODO.md` (o item "Testar no celular")
- Test: `tests/tst_ui_photodecode.cpp`, `tests/tst_photobench.cpp`

**Interfaces:**
- Consumes: `OwlJpegPlugin`, `OwlPngPlugin`, os alvos `qowljpeg`/`qowlpng` (Tarefas 1 e 2).
- Produces: a linha de log de cada decodificação, `picture: <jpeg|png> <largura>x<altura> -> <largura>x<altura> in <ms> ms (libjpeg-turbo|libpng)`, por `qInfo().noquote()`.

- [ ] **Step 1: Write the failing tests**
  - `tst_ui_photodecode.cpp` (`add_ui_test(photodecode)` ligado a `qowljpeg` e `qowlpng`; o `initTestCase` chama `QCoreApplication::setLibraryPaths({})` depois de criado o app, como o teste de prioridade mostrou): uma cena com um `Image { asynchronous: true; autoTransform: true; sourceSize.width: 360; sourceSize.height: 802 }` carrega um JPEG de 4000×3000 com orientação 6 e depois um PNG; um `qInstallMessageHandler` guarda as linhas. Asserções: `status === Image.Ready`, `implicitWidth`/`implicitHeight` como as do Qt para os mesmos bytes, e uma linha `picture: jpeg` e uma `picture: png` capturadas.
  - `tst_photobench.cpp` (`add_qt_test(photobench)`, ligado aos dois plugins): uma foto de 4000×3000 e um PNG de 2000×2000 decodificados 10 vezes no tamanho 1080×2400 pelo Qt (pastas de plugins como vêm) e pelos plugins (o handler direto), imprimindo a média de cada um com `qInfo`; a única asserção é que os dois decodificam. O número vai ao usuário; a decisão de seguir é dele.

- [ ] **Step 2: Run tests to verify they fail** — Expected: `tst_ui_photodecode` falha (nenhuma linha `picture:`, a linha de log não existe).

- [ ] **Step 3: Implement** a linha de log nos dois `read()` (um `QElapsedTimer` do começo ao fim), os imports no `main.cpp`, o link dos alvos, o `excludes` do Gradle, o `VERSION` e os documentos listados.

- [ ] **Step 4: Run tests to verify they pass** — `tests.yml` verde; o log do `tst_photobench` com as médias. Depois o `build-apk.yml` (`gh workflow run build-apk.yml --ref ccr-fa2da33a-q869o9 -R JoaoRoch4/OwlView`) verde, e no artifact `MediaPlayerApp-unsigned` o `unzip -l` não lista `libplugins_imageformats_qjpeg` e lista as bibliotecas do app; no `libMediaPlayerApp_arm64-v8a.so`, `llvm-nm -D --defined-only` não precisa mostrar nada do libjpeg (estático), mas `llvm-objdump -d | grep -c "jsimd_.*neon"` > 0 confirma o NEON do libjpeg-turbo, e `llvm-nm | grep png_init_filter_functions_neon` o do libpng.

- [ ] **Step 5: Commit** — "0.1.1-beta: fotos JPEG e PNG pelo libjpeg-turbo e pelo libpng", e o X11 (`-f tour=photo`) para as capturas.

## Conferir no celular (vai para o `TODO.md`)

Instalar com `native maestro B -g`, abrir uma foto de câmera e um PNG grande, e ler no `logcat` (`-l` do maestro) as linhas `picture:` com os tempos; comparar com o mesmo arquivo na versão anterior (o tempo até a foto aparecer).
