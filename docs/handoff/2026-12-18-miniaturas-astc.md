# Handoff: miniaturas em ASTC 4×4 (2026-12-18)

O usuário ficou sem créditos na conta. A próxima sessão (em outra conta) começa daqui. Apague este arquivo no commit que fechar a Task 6 do plano.

## Onde está

- **Desenho, aprovado no rumo:** `docs/superpowers/specs/2026-12-18-miniaturas-astc-design.md`.
  - O usuário escolheu "UASTC + zstd" para o disco.
  - O usuário: "esse vai ser o primeiro uso prático do VKG. Então, se você precisar modificar, modifica."
  - O usuário ainda não viu o desenho escrito: mostre o resumo antes da Task 1 e siga se ele não objetar.
- **Plano:** `docs/superpowers/plans/2026-12-18-miniaturas-astc.md`, com seis tasks: o `vkg`, o `owl::texture` na stl, a ligação no app, as páginas KTX2, a fábrica de textura e a limpeza da opção. Nenhuma foi começada.
- **Branch do OwlView:** `claude/astc-thumbs-1797553079`, só com estes documentos, a partir da `main` `ae75f27` (0.1.53-beta).

## Os repositórios

| Repositório | Onde | Estado |
|---|---|---|
| `JoaoRoch4/OwlView` | `~/OwlView-imageview` (worktree) | o branch acima |
| `JoaoRoch4/owl-stl` | `~/owl-stl`, branch `claude/exciting-cannon-gdelux` | 0.18.0 (`df3d81b`, o SVG), à frente da `main` dela (0.17.0); o app já fixa o `df3d81b` no `ports/owl` |
| `JoaoRoch4/upper-level-vulkan` (público) | ligado à sessão pelo `add_repo` | `main` `ca63730`, o commit que o `OWL_VKL_COMMIT` da stl fixa hoje; numa sessão nova, ligue de novo com `add_repo` (`access: push`) |

## Fatos que custaram para achar

- O `ktx` 4.4.2 está no vcpkg do commit do app (`9a5dfef5`) e compila para arm64 Android. Ele mantém o `astc-encoder` e o `basisu` dentro da biblioteca: não precisa de outro port.
- O `vkg::Texture` de hoje só tem `rgba8` e um nível (`src/vkg/objects.cpp:92`, com `TexStorage2D(…, 1, GL_RGBA8, …)`). O app ainda não usa o `owl::gl`: a Task 3 liga.
- O `QNativeInterface::QSGOpenGLTexture::fromNative` (Qt 6.12):
  - não é dono da textura GL;
  - só lê as opções `TextureHasAlphaChannel` e `TextureHasMipmaps`;
  - devolve null antes de a cena iniciar;
  - é documentado "suitable for 2D RGBA textures only". O ASTC fica fora do documentado: prove no X11 e no celular, e se falhar, pergunte antes de ir para a `QRhi`.
- Os testes do `owl::image` (e os do `owl::texture`) moram no app: `tests/tst_owlimage.cpp`, com o `add_qt_test(owlimage)` no `tests/CMakeLists.txt`.
- As miniaturas hoje:
  - `thumbs/v4/<sha1>-<128|256|640>.{webp,bmp}` (`thumbpages`), com o `ThumbService::kLevels` e o `levelFor`;
  - no QML, pelo `ThumbLevel.forPixels` (em `SceneThumbnail.qml`, `MediaTile.qml`, `HomeMasonryTile.qml`, `HomeLine.qml` e `DownloadsView.qml`);
  - a textura pelo `QQuickTextureFactory::textureFactoryForImage` (`thumbservice.cpp:902`).
- A GPU do celular (Adreno 610, GLES 3.2) tem `GL_KHR_texture_compression_astc_ldr` e não tem BCn (`docs/otimizacoes-2026-10-25.md`, "Pesquisa: OpenGL ES").

## Prompt para retomar

> Continue a tarefa das miniaturas em ASTC 4×4 do OwlView. Leia `docs/handoff/2026-12-18-miniaturas-astc.md`, o desenho `docs/superpowers/specs/2026-12-18-miniaturas-astc-design.md` e o plano `docs/superpowers/plans/2026-12-18-miniaturas-astc.md` no branch `claude/astc-thumbs-1797553079`. Ligue o `JoaoRoch4/upper-level-vulkan` e o `JoaoRoch4/owl-stl` à sessão. Mostre ao usuário um resumo do desenho em poucas linhas. Depois execute o plano com superpowers:executing-plans, a partir da Task 1 (o `vkg`), com TDD e os testes na nuvem.
