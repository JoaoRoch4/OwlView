# Miniaturas em ASTC 4×4 na resolução nativa: plano de implementação

> **Para agentes:** SUB-SKILL OBRIGATÓRIA: use superpowers:executing-plans (ou superpowers:subagent-driven-development) para executar este plano tarefa por tarefa. Os passos usam caixas (`- [ ]`) para o acompanhamento.

**Objetivo:** as miniaturas gravadas em KTX2 (UASTC + RDO + zstd), feitas no tamanho do quadro em pixels do aparelho, com mipmaps, e enviadas à GPU em ASTC 4×4 pelo `vkg` (`owl::gl`).

**Arquitetura:** três repositórios, nesta ordem.
1. O `vkg` (Upper-Level-Vulkan) aprende a criar texturas comprimidas com mipmaps.
2. A stl (`owl-stl`) ganha o `owl::texture`: codificar e transcodificar KTX2, sobre a `ktx` do vcpkg.
3. O app troca as páginas WebP/BMP de 128/256/640 por um `.ktx2` por mídia, no tamanho pedido, e mostra a textura por uma `QQuickTextureFactory` própria que usa o `vkg`.

**Tecnologias:** C++23, OpenGL ES 3.2 (`GL_KHR_texture_compression_astc_ldr`), libktx 4.4.2 (vcpkg, no commit `9a5dfef5` do app), Qt 6.12 (`QQuickTextureFactory`, `QNativeInterface::QSGOpenGLTexture::fromNative`), Qt Test.

**Desenho:** `docs/superpowers/specs/2026-12-18-miniaturas-astc-design.md` (leia antes; ele manda quando o plano e ele divergirem).

## Restrições globais

- O formato da GPU é ASTC 4×4 (`GL_COMPRESSED_RGBA_ASTC_4x4_KHR` = `0x93B0`). O do disco é KTX2 UASTC + RDO + zstd. São escolhas do usuário: não troque.
- O envio à GPU é pelo `vkg`. O usuário: "esse vai ser o primeiro uso prático do VKG. Então, se você precisar modificar, modifica."
- O código que depende de biblioteca C (a libktx) fica na stl; o que depende de Qt, no app. Toda biblioteca C fica atrás de RAII.
- C++23, `std::expected` para erros, nenhum `reinterpret_cast` (o `std::bit_cast` onde uma API C pede), nenhuma gravação em disco na thread da GUI, e o log pelo `owl::core::applog`, sem macros.
- TDD: o teste primeiro, e vê-lo falhar. Toda adição do app também tem teste de tela (`tests/CLAUDE.md`).
- Os testes rodam na nuvem (o usuário): no container pode rodar, no celular não.
- Comentários e código em inglês. Commits, CLAUDE.md e docs em português.
- O app sobe o patch do `VERSION` em todo commit que o muda. A stl sobe a versão a cada task, e o `REF`/`SHA512` do `ports/owl` do app acompanham.
- Cada repositório trabalha no branch `claude/…` da sessão, com PR em rascunho.
  - No OwlView, o merge na `main` é feito sem perguntar quando o Tests, o lint do Build APK e o X11 ficam verdes (a nota `feedback_owlview_main_when_green`).
  - Na stl e no Upper-Level-Vulkan, o merge só quando o usuário pedir.

## Pontos para a revisão (o que os testes das tasks não cobrem)

1. **Uma GPU sem ASTC** (o llvmpipe do X11 da nuvem, um emulador): a miniatura tem de aparecer, em RGBA. O teste de UI offscreen cobre o caminho sem GL; o X11 cobre o GL de desktop.
2. **Um `.ktx2` cortado ou corrompido** (o app morreu no meio da gravação, ou o disco encheu): ler dá erro, o arquivo é apagado e a página é refeita. Nada de crash, e nada de miniatura preta para sempre.
3. **O quadro cresce** (de retrato para paisagem, ou de 3 colunas para 2): um pedido maior que a base refaz o arquivo uma vez, sem um laço de refazer a cada quadro.
4. **Muitas miniaturas pedidas de uma vez** (rolagem rápida): a codificação em segundo plano não pode segurar as threads de decodificação nem acumular sem limite. É uma fila de baixa prioridade, e a mídia que saiu da tela sai da fila.
5. **A textura sobreviver à janela:** fechar o app ou trocar o contexto GL (minimizar no Android) não pode deixar uma textura GL órfã nem apagar uma textura com outro contexto corrente.

---

### Task 1: o `vkg` envia ASTC 4×4 e mipmaps (Upper-Level-Vulkan)

**Repositório:** `JoaoRoch4/upper-level-vulkan`, clone em `/home/user/upper-level-vulkan` (ligado à sessão pelo `add_repo`). Branch `claude/<sessão>`. Antes de escrever código, carregue a skill `vkl-vulkan-hpp`. O CLAUDE.md de lá vale: `python build.py --test`.

**Arquivos:**
- Modificar: `include/vkg/vkg.hpp` (o `Format`, o `Texture::Desc`, o `Level`, o `supports`)
- Modificar: `src/vkg/gl.hpp` e `src/vkg/gl.cpp` (carregar `glCompressedTexSubImage2D`, `glGetStringi`, `glGenerateMipmap` não)
- Modificar: `src/vkg/objects.cpp` (o `Texture::create`)
- Testar: `tests/examples/gles.cpp` (o `vkl_example_gles`, EGL surfaceless no llvmpipe)
- Modificar: `CLAUDE.md` (a linha do vkg) e `docs/PROGRESSO.md`

**Interfaces que esta task entrega:**
```cpp
namespace vkg {
enum class Format : std::uint8_t { rgba8, astc_4x4 };
struct Level { std::uint32_t width; std::uint32_t height; std::span<const std::byte> bytes; };
// Texture::Desc gains: std::span<const Level> levels{};  — when not empty, used in place of
// width/height/pixels; levels[0] is the largest, each next one half of it (floor, min 1).
[[nodiscard]] auto supports(Format format) -> bool;   // GL thread, after init(); cached
}
```

- [ ] **Passo 1: os testes, que falham.** No `gles.cpp`:
  - `astc_void_extent_block_samples_its_colour`: um bloco void-extent de 16 bytes escrito à mão. Os bytes 0–7 são `FC FD FF FF FF FF FF FF` (o cabeçalho de um void-extent LDR, com as coordenadas "todas 1"), e os bytes 8–15 são R, G, B e A em UNORM16 little-endian. Use `0xFFFF, 0x0000, 0x8080, 0xFFFF`, o que dá (255, 0, 128, 255). Crie uma textura 4×4 `astc_4x4`, desenhe-a num `Target` 4×4 com o programa de textura que o exemplo já tem e leia pelo `Readback`. Cada pixel = (255, 0, 128, 255) ± 1. Sem `supports(astc_4x4)`, imprima `[SKIP] astc: no GL_KHR_texture_compression_astc_ldr` e não reprove.
  - `rgba8_mip_levels_upload`: uma textura `rgba8` 8×8 com 4 níveis (8, 4, 2, 1), cada um de uma cor. Leia o nível 2 desenhando num `Target` 2×2 com `textureLod(…, 2.0)` e confira a cor desse nível.
  - `level_with_wrong_byte_count_is_refused`: `astc_4x4` 8×8 com 16 bytes (o certo é 64) dá erro, e nenhuma chamada GL é feita.
  - `level_not_half_of_previous_is_refused`: `rgba8` com níveis 8 e 3 dá erro.
- [ ] **Passo 2:** `python build.py --test`. Esperado: os quatro novos falham (não compilam, ou falham), e o resto passa.
- [ ] **Passo 3: implementar.**
  - O `create` confere os níveis antes de qualquer GL:
    - ASTC: `ceil(w/4) × ceil(h/4) × 16` bytes;
    - RGBA8: `w × h × 4` bytes;
    - cada nível é a metade do anterior (`max(1, prev/2)`).
  - Depois, `TexStorage2D(GL_TEXTURE_2D, n, fmt, w0, h0)` e um `CompressedTexSubImage2D` (ou `TexSubImage2D`) por nível.
  - Com `n > 1`, `GL_TEXTURE_MIN_FILTER` = `GL_LINEAR_MIPMAP_LINEAR` e `GL_TEXTURE_MAX_LEVEL` = `n-1`.
  - O `supports` lê `GL_NUM_EXTENSIONS` e o `glGetStringi`, e guarda o resultado num `static` por formato (o GL é de uma thread).
  - Os erros vão pelo `Result` do vkg.
- [ ] **Passo 4:** `python build.py --test`. Esperado: todos passam (o ASTC pode sair `[SKIP]` no llvmpipe; anote no `PROGRESSO.md` o que o Mesa daqui faz). Rode também `python build.py --tidy` se der tempo.
- [ ] **Passo 5:** commit ("vkg: textura ASTC 4×4 e níveis de mipmap"), push, PR em rascunho. Anote o hash: a Task 2 o fixa.

### Task 2: `owl::texture` na stl (KTX2 pela libktx)

**Repositório:** `JoaoRoch4/owl-stl` (`/home/user/owl-stl`, branch `claude/exciting-cannon-gdelux`, hoje na 0.18.0, `df3d81b`, à frente da `main`). O CLAUDE.md da stl vale.

**Arquivos:**
- Criar: `include/owl/texture/texture.h`, `src/texture/CMakeLists.txt`, `src/texture/ktx.cpp`, `src/texture/khandle.h` (o RAII do `ktxTexture2`, no molde do `src/image/chandle.h`)
- Modificar: `CMakeLists.txt` (opção `OWL_TEXTURE`, alvo `owl::texture`, que depende de `owl::image` para a `Image` e a redução), `vcpkg.json` (feature `texture`: `ktx`, sem as features `tools` e `vulkan`)
- Modificar: `src/external/vkl/CMakeLists.txt` (o `OWL_VKL_COMMIT` = o hash da Task 1)
- Versão: 0.19.0 (onde a stl a declara: o `project(owl VERSION …)` e o `vcpkg.json`)
- Testar: no app, `tests/tst_owltexture.cpp` (como o `tst_owlimage`: os testes da stl moram no app); a Task 3 o liga.

**Interfaces que esta task entrega:** as do desenho ("2. A stl"), em `namespace owl::texture`:
- `Gpu`, `Level` (com `std::vector<std::byte>`), `Texture`, `EncodeOptions`;
- `Error` (um enum mais texto, no padrão do `owl::image`);
- `encode(const owl::image::Image&, EncodeOptions)`, `size(std::span<const std::byte>)` e `transcode(std::span<const std::byte>, Gpu, std::uint32_t side)`.

Antes de chamar a libktx, confira a API dela na documentação (Context7 ou o header `ktx.h` do vcpkg). As chamadas são:
- para codificar: `ktxTexture2_Create`, `ktxTexture_SetImageFromMemory`, `ktxTexture2_CompressBasisEx` (com `uastc = KTX_TRUE`, `uastcRDO = KTX_TRUE`), `ktxTexture2_DeflateZstd` e `ktxTexture_WriteToMemory`;
- para transcodificar: `ktxTexture2_CreateFromMemory`, `ktxTexture2_TranscodeBasis(…, KTX_TTF_ASTC_4x4_RGBA | KTX_TTF_RGBA32, 0)` e `ktxTexture_GetImageOffset`.

- [ ] **Passo 1: os testes, que falham** (`tests/tst_owltexture.cpp` no app):
  - `roundTripIsSharp`: uma foto de teste da stl (a mesma JPEG do `tst_owlimage`), codificada e transcodificada para `kRgba8` no nível 0, com PSNR ≥ 40 dB contra a original.
  - `fileIsSmall`: o `.ktx2` da foto com menos de 4 bits por pixel (`bytes × 8 / (w × h) < 4`).
  - `pyramidIsWhole`: uma imagem 333×77 dá os níveis 333×77, 166×38, 83×19, 41×9, 20×4, 10×2, 5×1, 2×1, 1×1.
  - `transcodeStartsAtTheLevelThatCovers`: numa base de 640×480, o `side` 300 começa em 320×240, e o `side` 641 começa em 640×480 (a base, porque nada amplia).
  - `astcLevelsHaveBlockBytes`: em `kAstc4x4`, cada nível tem `ceil(w/4)·ceil(h/4)·16` bytes.
  - `onePixel`: 1×1 funciona.
  - `garbageIsAnError`: bytes aleatórios e um `.ktx2` válido cortado ao meio dão `Error`, sem crash (rode no valgrind ou no ASan uma vez).
- [ ] **Passo 2:** compile o teste contra a stl local e veja falhar. O `tests/` do app usa o port do vcpkg; para desenvolver, aponte o `ports/owl/portfile.cmake` para o commit do branch, como nas tasks do `owl::image`.
- [ ] **Passo 3: implementar.**
  - A pirâmide é feita pelo `owl::image` (`scale.h`), sempre a partir do nível anterior.
  - A RDO e o nível da UASTC vêm do `EncodeOptions`.
  - O `size` lê só o cabeçalho, pelo `ktxTexture2_CreateFromMemory` com `KTX_TEXTURE_CREATE_NO_FLAGS`, sem carregar os dados.
- [ ] **Passo 4:** os testes passam. `tst_owlimage` continua passando.
- [ ] **Passo 5:** commit na stl (0.19.0), push.

### Task 3: o app recebe `owl::texture` e `owl::gl`

**Arquivos:**
- Modificar: `ports/owl/portfile.cmake` (o `REF`/`SHA512` da stl 0.19.0) e `ports/owl/vcpkg.json` (a versão e a feature `texture`)
- Modificar: `vcpkg.json` (as features `["fileinfo", "serial", "texture"]` do `owl`)
- Modificar: `cmake/owl.cmake` (o `FetchContent` do `src/external/vkl` com `OWL_VK=OFF`, `OWL_GL=ON` e `OWL_VKC=OFF`, como o `qt-core` já faz no mesmo arquivo; o mesmo commit do `REF`)
- Modificar: `CMakeLists.txt` (o `MediaPlayerApp` linka `owl::texture` e `owl::gl`)
- Modificar: `tests/CMakeLists.txt` (`add_qt_test(owltexture)` + `owl::texture`) e o vcpkg/manifest dos testes, se for separado
- Modificar: `.github/apt/tests.txt` e `.github/apt/x11.txt` (o `libgles-dev`, para o `GLES3/gl32.h` do `vkg` no Linux; o NDK já o tem)
- `VERSION` (patch)

- [ ] **Passo 1:** com o `tests/tst_owltexture.cpp` da Task 2, rode-o pelo `tests/` do app. Esperado: passa.
- [ ] **Passo 2:** compile o app (`cmake --preset` de Linux no container ou só a nuvem). O `#include <owl/gl/gl.h>` num `.cpp` de teste qualquer compila e linka.
- [ ] **Passo 3:** commit e push. Dispare o Tests e o lint do Build APK no branch (a skill `cloud-builds`). A primeira execução compila a `ktx` para o Android e enche o cache do vcpkg (uns minutos a mais).

### Task 4: as páginas em KTX2, no tamanho pedido (`thumbpages`, `ThumbLevel`)

**Arquivos:**
- Modificar: `src/media/thumbs/thumbpages.{h,cpp}`
  - `path(dir, key)` → `<key>.ktx2`;
  - `find(dir, key)`;
  - `base(bytes)`: o lado maior da base, pelo `owl::texture::size`;
  - uma função pura nova, `pageSide(int requested, int have, QSize source) -> std::optional<int>`, que diz se refaz e em que lado.
- Modificar: `src/media/thumbs/thumbservice.h`
  - o `kLevels` sai, e o `levelFor` passa a arredondar para cima a múltiplos de `kStep = 64`, entre 64 e `kMax = 2048`;
  - os `static_assert` mudam junto: 1 → 64, 64 → 64, 65 → 128, 600 → 640, 4000 → 2048, 0 → 640, que é o padrão quando o tamanho não é conhecido;
  - a pasta passa para `thumbs/v5`.
- Testar: `tests/tst_thumbpages.cpp`

- [ ] **Passo 1: os testes, que falham:**
  - `pageSideMakesTheFirstPage`: (300, 0, 2000×1000) → 320.
  - `pageSideGrowsOnlyWhenTheSourceHasMore`: (700, 320, 2000×1000) → 704; (700, 320, 400×300) → 400; (700, 400, 400×300) → nada.
  - `pageSideKeepsASmallerRequest`: (128, 704, …) → nada.
  - `ktx2PathAndFind`: o `.ktx2` gravado é achado, e um `.webp` velho na pasta é ignorado.
  - `oldFoldersAreSwept`: o `v4` some na limpeza que já existe.
- [ ] **Passo 2:** veja falhar. **Passo 3:** implemente. **Passo 4:** passa.
- [ ] **Passo 5:** commit, com o `VERSION` subindo.

### Task 5: o `ThumbService` grava o `.ktx2` em segundo plano e lê pela fábrica de textura

**Arquivos:**
- Criar: `src/media/thumbs/compressedtexture.{h,cpp}`
  - `CompressedTextureFactory : QQuickTextureFactory`, que guarda um `owl::texture::Texture`;
  - o `createTexture(QQuickWindow*)` chama o `vkg::init` uma vez, cria o `vkg::Texture` com os níveis e devolve o `fromNative(id, window, size, TextureHasMipmaps)`;
  - a textura GL morre com a `QSGTexture`: o `vkg::Texture` fica num objeto filho dela, apagado na thread de render;
  - `textureSize()` e `textureByteCount()` dizem a verdade;
  - `image()` devolve um `QImage` vazio (não há pixels na CPU).
- Criar: `src/media/thumbs/gpuformats.{h,cpp}`: o atômico `astcOnGpu()`, preenchido no `QQuickWindow::sceneGraphInitialized` pelo `vkg::supports(vkg::Format::astc_4x4)` (só com o RHI em OpenGL). Fora do GL fica falso.
- Modificar: `src/media/thumbs/thumbservice.cpp`:
  1. Na leitura do disco, `find` → `transcode(bytes, astcOnGpu() ? kAstc4x4 : kRgba8, side)` → `ThumbResponse`, com a fábrica própria (ASTC) ou com o `textureFactoryForImage` (RGBA vira `QImage`). Um arquivo que não lê é apagado e refeito.
  2. Uma página que falta, ou cujo `pageSide` pede refazer: decodificar no lado pedido (os decodificadores de hoje, com `kTop` trocado pelo lado pedido), responder já em RGBA, e pôr numa fila de baixa prioridade o `encode` + `thumbpages::write` (`.part` + rename). Mídia que saiu da tela (`lower`) sai da fila, e a fila tem um tamanho máximo.
  3. Linhas de log (`kMedia`): `thumbs: ktx2 <w>x<h> <bytes> B in <ms> ms` ao gravar, e `thumbs: upload astc|rgba <w>x<h> levels <n>` uma vez por formato.
- Modificar: `tests/stubs/thumbservice_stub.cpp`, se a interface pública mudar.
- Modificar: os `Image` das miniaturas recebem `mipmap: true` (`qml/ui/drawers/SceneThumbnail.qml`, `qml/ui/home/HomeMasonryTile.qml`, `qml/ui/drawers/MediaTile.qml`, `qml/ui/drawers/DownloadsView.qml`, `qml/ui/home/HomeLine.qml`).
- Testar: `tests/tst_compressedtexture.cpp` e um teste de tela.

- [ ] **Passo 1: os testes, que falham:**
  - `factoryReportsSizeAndBytes`: uma `Texture` ASTC de 64×32 com 7 níveis dá `textureSize() == 64×32` e `textureByteCount()` igual à soma dos níveis.
  - `withoutGlTheFormatIsRgba`: no offscreen dos testes, `astcOnGpu()` é falso.
  - Tela: no `tst_ui_scenethumbnail`, numa pasta de teste com uma imagem de 1200×800, o primeiro `ready` mostra a miniatura; depois de esperar a fila, existe `<key>.ktx2`; ao recarregar o quadro, a segunda carga veio do arquivo (pelo log ou por um contador de teste do serviço).
- [ ] **Passos 2 a 4:** veja falhar, implemente, veja passar. Rode também `tst_thumbpages`, `tst_thumbqueue` e `tst_ui_*` de miniatura.
- [ ] **Passo 5:** commit e push. No X11 da nuvem, confira no log a linha `thumbs: upload …` e nenhum erro do QML.

### Task 6: a opção "Comprimir miniaturas" sai, e o fechamento

**Arquivos:**
- `src/core/preferences.{h,cpp}`: o `compressThumbs` sai (a chave antiga no QSettings fica, ignorada).
- `src/main.cpp`: as linhas 105–108.
- O `setCompress`/`compress()` do `ThumbService`.
- `qml/ui/settings/ThumbSettings.qml`: a chave sai; o "Refazer miniaturas" (`ThumbLevel.redoAll`) fica.
- `tests/tst_ui_thumbsettings.cpp` e `tests/tst_preferences.cpp`.
- `i18n/qtmediaplayer_pt_BR.ts` (`lupdate`, "0 unfinished").
- `src/CLAUDE.md` (a seção das miniaturas: KTX2, a base, o ASTC pelo `vkg`), `TODO.md` ("Testar no celular", com os três itens do desenho), `docs/file-index.md` e `docs/file-index.pt-BR.md`, `VERSION`.

- [ ] **Passo 1:** o teste de tela do `ThumbSettings` sem a chave (ele falha enquanto ela existir). **Passos 2 a 4:** remova, passa.
- [ ] **Passo 5:** commit e push. Tests, lint e X11 verdes → merge na `main` (a nota do usuário). Dispare debug e relDbg para o `native maestro B -Ag`.

## Depois do plano

- Uma revisão do branch inteiro (superpowers:executing-plans, "Final Review").
- No celular, o `TODO.md`:
  - a memória de textura com `dumpsys meminfo` (a linha `GL mtrack`), antes e depois;
  - o tempo de codificar uma página no A53, e daí o `uastc_level` e a `rdo_quality` finais;
  - o tamanho da `thumbs/v5` contra o da `v4`;
  - o mosaico em paisagem nítido.
