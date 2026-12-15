# O que fazer depois (2026-12-15)

A sessão de 2026-12-15 acabou com os créditos. Este é o estado de cada frente e o próximo passo, na ordem.
Apague este arquivo no commit que fechar a última frente.

## 1. PRs para levar à `main` (o usuário disse "Main" para o que estiver pronto)

- **OwlView #67** (`claude/open-by-default-1797376555`, 0.1.35-beta): "Abrir por padrão" de X/Twitter, Instagram, TikTok, Reddit, Vimeo, Dailymotion, Twitch e Bilibili, e o YouTube Music completo (hosts em `addresses.h`, um filtro por site no `AndroidManifest.xml`). No `8a6b1b2` o Build APK e o X11 passaram, e o Tests ainda rodava (execução 49672168994). O `fc7470c` (o merge da `main`, só o #65) foi enviado depois. **Próximo passo:** com o Tests verde, marque como pronto (`gh api -X POST repos/JoaoRoch4/OwlView/pulls/67/ccr/ready_for_review`) e faça o merge. O `claude-review` falha sempre (a chave da revisão; 0,6 s, custo 0) e não conta.
- **OwlView #68** (`claude/masonry-whole-1797377006`, 0.1.36-beta): o bug do mosaico ("o quadrinho ainda aparece comprimido, ele não aparece inteiro"). O Mosaico Auto cortava a tira a três larguras de coluna; agora toda imagem fica inteira, limitada à altura da tela. Os testes **não rodaram localmente**: Tests 49673416522 e o lint 49673419798 foram disparados. **Próximo passo:** verde, merge; vermelho, leia o `tst_masonrylayout` (o novo `QRectF(33.5, 0, 80, 400)` em `wholePicturesFitTheScreen` é a conta da tira 1:5 numa coluna de 147 com `fitHeight` 400). As duas PRs sobem a versão: a segunda a entrar precisa ajustar o `VERSION` se colidir.
- **A outra metade do bug do mosaico (ainda não feita):** a miniatura de uma tira alta é estreita (o `ThumbService` encaixa o lado maior em 640 px: uma página 1:4 vira 160×640, um webtoon 720×27000 vira ~17×640), então ela aparece esticada e borrada no tile. Só a Uma coluna mostra o arquivo original (`HomeMasonryTile.qml`, `originalPicture`). Proposta: mostrar o original decodificado no tamanho do tile (o `OnScreenImage` com `sourceSize`) sempre que a página da miniatura for mais estreita que o tile em pixels; a decisão em C++ (um invokable no `ThumbLevel` ou no `MasonryLayout`), com teste de UI no estilo do `tst_ui_feednav` (`originalOf`). Confirmar com o usuário no celular se ainda incomoda depois do #68.

## 2. O visualizador de imagens (OwlView #66 e owl-stl #9, rascunhos)

Spec: `docs/superpowers/specs/2026-12-15-visualizador-de-imagens-design.md`; plano: `docs/superpowers/plans/2026-12-15-visualizador-de-imagens.md`; o registro (ledger) da execução fica em `.superpowers/sdd/…/progress.md`, ignorado pelo git e perdido com o container: o que importa dele está aqui.

- **Feito:** Tasks 1–4 (o `owl::image` na stl: JPEG, PNG, WebP, AVIF, JPEG XL e RAW, com RAII em volta das bibliotecas C; o `TileGrid` e o `TileDecoder`). Na nuvem, o `af7fca7` passou Tests, Build APK e X11.
- **Task 5 (GIF e animação), parada no RED:**
  - Na stl (`claude/exciting-cannon-gdelux`, commit `c54d740`, WIP): `include/owl/image/animation.h` (`Frame`, `Animation` virtual com `next()`/`rewind()`, `openAnimation`, `animated`, `shownFor`: atraso abaixo de 20 ms vira 100 ms) e um `src/image/animation.cpp` que ainda recusa tudo. O mesmo commit leva mudanças do `TileGrid` (`wantedAt`) que eram para a Task 6.
  - No OwlView (`claude/image-viewer-1797373148`): os testes em `tests/tst_owlimage.cpp` (`spin`, `wrapsAround`, `stillIsNotAnimated`, `gifStill`, `gifBySniff`, `zeroDelay`) e as imagens geradas pelo `tests/data/images/make.py` (`spin.gif/webp/avif`, `still.gif`, `zero.gif`). Localmente: 40 passam, 7 falham (as do GIF e da animação), como esperado.
  - **Falta:** o decodificador GIF pela giflib (`DGifSlurp`, com o descarte e a transparência compostos quadro a quadro), o GIF parado pelo `open()` (formato `"gif"`, o primeiro quadro, na tabela `kFormats`), a WebP animada (`WebPAnimDecoder`) e a sequência AVIF (`avifDecoderNextImage`); a `giflib` nos dois manifestos do vcpkg e `find_package(GIF)` no CMake da stl; o `animated()` sem decodificar pixels. Depois: o commit da stl, o `REF` e o `SHA512` novos em `ports/owl/portfile.cmake`, VERSION, e o Tests na nuvem.
- **Task 5b (SVG parado pela lunasvg):** escrita no plano; o SVG animado vai ao `VectorImage` do Qt (escolha do usuário: "lunasvg + VectorImage").
- **Uma task nova a pôr no plano (escolha do usuário: "Todos sem Qt"):** os outros formatos sem os decodificadores do Qt: libtiff para TIFF, `stb_image` para BMP/TGA/PNM, e código próprio para ICO, WBMP, ICNS e XBM/XPM. No `AndroidManifest.xml`, os tipos MIME de imagem que faltam (os RAW de câmera cr2, cr3, nef, arw, raf, rw2, orf, pef, srw; `image/x-portable-anymap`, `x-icns`, `x-xbitmap`, `x-xpixmap`, `apng`, `heic`/`heif-sequence`). As bibliotecas também nos manifestos do app. O `mediakind` sai do `QImageReader` depois.
- **Tasks 6–14** do plano, depois a revisão final. A Task 6 traz o HEIC para dentro do `owl::image` no Android, pelo `HeifDecoder` em Kotlin com uma ponte JNI sem Qt (a stl pode ter Kotlin, JNI e Python: o `CLAUDE.md` da stl, "Não é só C++"); se pesar demais, volta a ser um decodificador do app.
- Decisões já tomadas na execução (rulings): a WebP animada era `kUnsupported` até a Task 5; a animação do JPEG XL mostra o primeiro quadro; o `irot`/`imir` do AVIF não tem imagem de teste; o RAW só tem o caso `tiffWithoutCamera`; a WebP de origem ímpar usa o caminho sem recorte; o `REF` do port sobe a cada task da stl.

## 3. Ainda abertos de antes

- **"Abrir por padrão" das páginas de post dos boards** (rule34, gelbooru…): junto da Task 11 do visualizador. **Playlists e álbuns do YouTube/YouTube Music:** precisam de tocar listas (o yt-dlp roda com `--no-playlist` em `linkresolver.cpp` e `downloadmanager.cpp`); está no `TODO.md`.
- **Miniaturas como cache de GPU em ASTC 4×4** (o `owl::vk`/`owl::gl`): esperando o usuário.
- Conferir no celular: os links abrindo no OwlView (#67) e o mosaico com quadrinhos (#68).
