# Handoff 2026-12-20: o leitor de tirinhas em blocos de 256

Branch `claude/strip-reader` (worktree `~/.cache/wt/OwlView-strips`, a partir da `main` 43eef65, 0.1.75-beta). Trabalho **em andamento**: o C++ está escrito mas nunca foi compilado, e o resto da lista abaixo falta.

## Os pedidos do usuário (2026-12-20, nesta ordem)

1. "faz o decodificador de png ler só as linhas da faixa"
2. Colou o log da 0.1.75-beta (maxxxl): "ta carregando as tirinhas mas lento"
3. "faz a pinça funcionar nas tirinhas depois" / "faz um leitor em c++" / "que constroi em blocos de 256"
4. "ai faz o transcode com o glk"
5. "o crédito tá acabando organiza tudo para a próxima sessão"

A ordem combinada: **primeiro o leitor (3), depois o transcode (4), e por último a pinça.**

## Por que as tirinhas estão lentas

- O leitor de PNG do Qt decodifica o arquivo inteiro a cada faixa de 1024 linhas pedida (`sourceClipRect` + `sourceSize`). A tirinha de teste, `rule34_14713586_…png`, tem 3512x28063 px e 394 MB decodificada, e são umas 6 faixas por tela.
- A thread de leitura do Qt Quick (`QQuickPixmapReader`) pega o pedido mais novo primeiro (`for (int i = jobs.size() - 1; …)`, `qquickpixmapcache.cpp` v6.12.1).
- O PR #96 (0.1.75-beta) só fez a tirinha carregar: subiu o limite do Qt de 256 MB para 1 GB.

## O desenho (passo 3)

- **`src/media/images/stripreader.{h,cpp}`** (escritos, não compilados):
  - `StripReader` é o serviço compartilhado (`shared()`). Um `owl::async::Worker` faz os blocos e guarda os últimos (LRU de 64 MB, `kKeptBytes`), e no máximo 2 arquivos ficam abertos (`QFile::map` + `owl::image::open`).
  - Cada bloco tem **256 linhas de saída na largura mostrada**. A linha guardada correspondente é `floor(linha_mostrada × altura_guardada / altura_mostrada)`, e o último bloco vai até o fim do arquivo.
  - **Em PNG** (`regions()` e orientação normal), o `Decoder::read` do owl-stl continua o stream de onde o bloco anterior parou. Ele só recomeça quando alguém pede uma linha acima (`stream_->row() > y0`), e o `restarts()` conta esses recomeços.
  - **A ordem:** o pump espera 15 ms (`kGather`) para juntar a rajada de pedidos. Depois faz primeiro o menor bloco da última imagem feita.
  - **Sem leitura por linhas** (GIF, AVIF, JXL, RAW), **virada** (EXIF) **ou que o owl::image não abre** (HEIC, BMP), a imagem é lida inteira na largura da tela pelo `QImageReader`, cortada e todos os blocos são guardados (`whole()` + `cut()`).
  - Nunca amplia: a largura e as linhas pedidas ficam limitadas ao tamanho guardado, e a GPU estica a imagem.
  - O log (`owl.media`) mostra:
    - `strips: <arquivo> WxH png, read by rows`;
    - `first block … in N ms`;
    - `down to the last block … (made, restarts, peak KB)`.
  - `StripResponse`/`StripProvider` seguem o molde do `ThumbResponse`/`ThumbProvider`:
    - o `cancel()` só finaliza o que ainda está esperando;
    - um bloco já guardado é finalizado na hora (o Qt aceita isso, `qquickpixmapcache.cpp:1014`).
  - `StripImages` (`QML_SINGLETON`): `rows` e `block(source, width, height, index)`.
  - O endereço é `image://strip/<base64url da fonte>/<largura>/<altura>/<índice>`. Um link (http) dá um endereço vazio.

## O que falta no passo 3 (em ordem)

1. **`src/core/addresses.h`:** `#define OWL_STRIP_PROVIDER "strip"` e `#define OWL_STRIP_URL "image://" OWL_STRIP_PROVIDER "/"`, ao lado do `OWL_THUMB_*`.
2. **`CMakeLists.txt`:** os dois arquivos ao lado do `animatedpicture` (por volta da linha 255). O app já linka `owl::image`.
3. **`src/core/owl.h`:** `namespace media::images { class StripProvider; class StripReader; }` e os `using`.
4. **`src/main.cpp`:** depois do provider `thumb` (por volta da linha 155), `engine.addImageProvider(QStringLiteral(OWL_STRIP_PROVIDER), new owl::StripProvider(owl::StripReader::shared()));` e `#include "stripreader.h"`.
5. **QML:**
   - `qml/ui/widgets/LongPicture.qml`:
     - `import io.qt.filenameprovider`;
     - `strip: StripImages.rows`;
     - `picture: StripImages.block(root.picture, root.pixelWidth, root.pixelHeight, index)`;
     - sem `sourceSize`, `sourceClipRect` e `autoTransform`.
   - `qml/ui/player/ComicView.qml`: o mesmo no delegate, com `source:` em vez de `picture:`.
6. **Testes:**
   - **`tests/tst_stripreader.cpp`** (novo). Vai em `add_qt_test(stripreader ${APP_SRC}/media/images/stripreader.h ${APP_SRC}/media/images/stripreader.cpp)`, com `owl::image` no `target_link_libraries(app_under_test …)` (`tests/CMakeLists.txt`, por volta da linha 558). Os casos:
     - um PNG em gradiente de 300x6000 mostrado a 150x3000 (12 blocos, o último com 184 linhas), com as cores conferidas;
     - os blocos 5,4,3,2,1,0 pedidos em sequência dão `restarts() == 0`, e um bloco repetido vem do guardado (`made()` não muda);
     - um cancelamento;
     - o `peakBytes()` muito menor que a imagem inteira (uma de 1000x16000);
     - uma imagem estreita não é ampliada;
     - um JPEG gravado com `QImageWriter::setTransformation(Rotate90)` passa pelo `whole()`.
     - Use o `StripProvider` + `QSignalSpy` em `finished` e `textureFactory()->image()`.
   - **`tests/ui/uiharness.cpp`:** registrar o provider `strip` no engine do `view_` (como o app).
   - **`tests/CMakeLists.txt` (`AppTypes`):** os dois arquivos do strip reader.
   - **`tests/tst_ui_longpicture.cpp`:**
     - `kStrip = 256`;
     - uma imagem de 200x4000 num tile de 180 dá 3600 linhas, então 15 blocos (`longStrip14` existe, `longStrip15` não);
     - a checagem de `sourceSize` vira `source` começando por `OWL_STRIP_URL`, mais `implicitWidth == 180` e `implicitHeight == 256`;
     - o "second strip" (1024–2048) vira o `longStrip7` (1792–2048), com as mesmas rolagens (3200, 2300, 1900).
7. **Fechamento:**
   - `VERSION` 0.1.76-beta;
   - o `src/CLAUDE.md` (o `media/images/` agora também tem o leitor de tirinhas);
   - `docs/file-index.md`;
   - clang-format 23 (`native sh -c '$HOME/llvm-23/bin/clang-format -i …'`).
8. **Revisão e publicação:**
   - portão de código;
   - commit e PR em rascunho;
   - na nuvem: Tests (`gh workflow run tests.yml --ref claude/strip-reader`), Build APK release e `-f variant=maxxxl` (a xxl está no celular), X11.
9. **Instalar a maxxxl** (o caminho da instalação está na memória e no `CLAUDE.md`; apagar os APKs depois), pedir o log ao usuário e comparar o tempo por bloco. O merge só quando ele pedir.

## O passo 4: "o transcode com o glk"

**Leitura não confirmada:** "glk" não existe em nenhum repositório. Entendi como o caminho KTX + GL das miniaturas: cada bloco vira KTX2 (`owl::texture::KtxImg::encode`), é transcodificado para ASTC (`transcode`) e sobe pela `owl::gl` como textura comprimida (`CompressedTextureFactory`, `src/media/thumbs/compressedtexture.h`, que o `ThumbResponse::textureFactory()` já usa). **Confirme com o usuário antes de começar.**

- O encode UASTC é lento: as páginas das miniaturas levam 3 a 85 s. Ele não cabe na primeira exibição.
- **A proposta:** a primeira vez usa o bloco RGBA; em segundo plano, cada bloco vira KTX2 no disco (por arquivo + largura). Das próximas vezes, o bloco sai do transcode para ASTC, sem decodificar o PNG.
- O `StripResponse` passaria a aceitar um `shared_ptr<const KtxTex>`, como o `ThumbResponse::finish`.

## Outras pendências desta sessão

- **A pinça nas tirinhas:** depois do leitor. O endereço já leva a largura, para pedir outras larguras.
- **O binário do `maestro`** no celular é das 04:40 de 2026-12-20, anterior ao zipalign (maestro PR #35). Perguntei se recompilo e o usuário não respondeu.
- **O `GL error 0x0502`:** o OwlView já limpa o erro (PR #95, 0.1.74). O conserto de raiz fica dentro da `vkg` (Upper-Level-Vulkan, `src/vkg/objects.cpp`, preso no owl-stl por `OWL_VKL_COMMIT`): o `Texture::create` lê o `glGetError` uma vez no fim. São três repositórios.
- **O `.debug` e o `.reldebug`:** a `~/.android/debug.keystore` é nova (criada nesta sessão). Os instalados são do `joao.jks`, então só dá para instalar se o usuário mandar desinstalar.
- **O estado local:**
  - `~/projects/OwlView` está na `main` 43eef65, com as exclusões (`.idea/`, a transcrição), os não rastreados e as duas stashes do usuário (não apague).
  - O celular está em `192.168.0.126:37465` (`adb -s …`), com a 0.1.75-beta maxxxl.
