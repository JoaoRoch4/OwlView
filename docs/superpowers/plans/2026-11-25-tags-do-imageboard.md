# As tags dos posts dos imageboards: plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** um download marcado pelo Image Board Helper como de um post é baixado pelo gallery-dl, as tags do post vão organizadas por namespace para dentro do arquivo e para o `MediaDb` (estilo Hydrus), o `.json` é só cache, o app oferece "Open post page" e "Fill in tags", e o gallery-dl usa a chave da API e o cookie de login do rule34 (do script ou colados nas Configurações).

**Architecture:** (atualizado em 2026-11-25, "1 e 2": o script manda as tags por tipo, e o app só baixa e importa; o gallery-dl fica de reserva; o login no rule34 acontece num Qt WebView do app.) Um terceiro motor no `DownloadManager` (`Engine::kGalleryDl`) roda o gallery-dl num subprocesso por download (no Android, o `libpython.so` do youtubedl-android com um zip próprio no `PYTHONPATH`; fora dele, um `gallery-dl` no PATH). Um importador lê o `.json` (`PostInfo`), grava as tags no arquivo por formato (`TagFile`: TagLib, Exiv2, um gravador de GIF, `.xmp` ao lado), registra no `MediaDb` v2 e apaga o cache. O script manda um gatilho explícito (`AppPost`) pelo servidor e pelo intent.

**Tech Stack:** C++23, Qt 6.12, TagLib 2.3.1, Exiv2 0.28.9 (`xmp`, `png`), SQLite, reflect-cpp, Kotlin (lado Android), TypeScript 7 (`src/ts/` e o script), gallery-dl 1.32.21.

**Spec:** `docs/superpowers/specs/2026-11-25-tags-do-imageboard-design.md`

## Global Constraints

- Nada grava em disco nem faz `fsync` na thread da GUI; o `MediaDb` nunca é escrito da thread da GUI.
- Um subprocesso por download; cancelar mata o processo.
- Só um download com `post` (o gatilho) vai pelo gallery-dl; o app nunca deduz isso do link nem do título, exceto no "Fill in tags", a pedido do usuário.
- Falha do gallery-dl → o download segue pelo caminho de hoje (yt-dlp ou curl) sem tags; falha ao gravar no arquivo → o arquivo fica como veio, as tags só no banco; um arquivo que não relê depois da gravação volta à cópia original.
- Namespaces: `tags_artist`→`creator:`, `tags_copyright`→`series:`, `tags_character`→`character:`, `tags_metadata`→`meta:`, `tags_general` e o resto de `tags`→sem namespace, `rating`→`rating:` (`g`, `s`, `general`, `safe`→`safe`, escolha do usuário; `sensitive`→`sensitive`, `q`/`questionable`→`questionable`, `e`/`explicit`→`explicit`). Nomes como o booru os escreve (`blue_sky`).
- Ao reler, um prefixo só é namespace se for um destes cinco: `creator`, `series`, `character`, `meta`, `rating`.
- SHA-256 do arquivo como veio do gallery-dl, antes da gravação; o `md5` do booru guardado ao lado.
- Gallery-dl 1.32.21 e dependências fixadas: `requests==2.34.2`, `urllib3==2.8.0`, `idna==3.20`, `charset_normalizer==3.5.3`, `certifi==2026.11.20`.
- Estilo Google (`.clang-format`), `std::bit_cast` em vez de `reinterpret_cast`, Q_PROPERTY `FINAL`, QML tipado, `moc_<name>.cpp` incluído no fim de todo `.cpp` com `Q_OBJECT`, textos novos em inglês com tradução no `i18n/qtmediaplayer_pt_BR.ts`, arquivo Android novo em Kotlin.
- Testes na nuvem (`gh workflow run tests.yml --ref <branch>`); toda adição de UI tem teste pela tela.
- A chave da API e o cookie de login nunca vão para o `downloads.json`, o log, a linha de comando nem o intent; ficam no `boards.json` (600) e chegam ao gallery-dl por `config.json` e `cookies.txt` (600) na pasta do run, que some com ela.
- O contrato `types/qtmediaplayer.d.ts` do script e a cópia `src/ts/contract.d.ts` são iguais byte a byte; o job `protocol` compara com o `main` do script, então o script vai para o `main` dele antes do push daqui.

## Review Focus

1. **Um post com vários arquivos** (ugoira, galeria): cada arquivo é importado com as mesmas tags; nenhum fica no cache. Teste: `tst_postimport::importsEveryFileOfAPost` (Task 7).
2. **Um nome que já existe na pasta de destino:** o arquivo novo ganha um nome livre, o antigo não é sobrescrito. Teste: `tst_postimport::neverOverwritesAFileInTheFolder` (Task 7).
3. **Um gallery-dl cancelado ou morto no meio** (o app fechado): a pasta do run some no próximo início, e o download pode ser retomado. Teste: `tst_downloadmanager::galleryDlLeftoversGoAtStart` (Task 8).
4. **Uma tag com `:` sem ser namespace** (`re:zero` geral, `series:re:zero`) e uma tag com vírgula no Matroska: relida igual. Testes: `tst_posttags::colonInANameIsNotANamespace` (Task 1) e `tst_tagfile::matroskaKeepsCommasInTags` (Task 3).
5. **Um arquivo que não dá para gravar** (só leitura, formato que a biblioteca recusa): o arquivo fica igual byte a byte, as tags vão para o banco, a lista diz "Tags in the app only". Teste: `tst_postimport::unwritableFileKeepsItsBytes` (Task 7).
6. **As credenciais vazando:** um download com chave e cookie não deixa nenhum dos dois no log, no `downloads.json` nem nos argumentos do processo, e a pasta do run some com os dois arquivos. Teste: `tst_gallerydl::credentialsOnlyInTheRunFolder` (Task 6).

---

### Task 1: `PostInfo`: o `.json` do gallery-dl em tags com namespace

**Files:**
- Create: `src/posttags.h`, `src/posttags.cpp`
- Create: `tests/data/posttags/safebooru.json` (o do teste descartável, `~/spikes/gallerydl/out/safebooru/*/…jpg.json`), `tests/data/posttags/rule34.json`, `tests/data/posttags/gelbooru.json` (com `tags_character`; gere com `gallery-dl -o tags=true --write-metadata --no-download <post>` num post seguro de cada site)
- Create: `tests/tst_posttags.cpp`
- Modify: `CMakeLists.txt` (fontes do app), `tests/CMakeLists.txt` (`add_qt_test(posttags …)`)

**Interfaces:**
- Produces:
  - `struct PostTag { QString ns; QString name; bool operator==(const PostTag&) const = default; QString text() const; /* "ns:name" ou "name" */ };`
  - `struct PostInfo { QString site; QString id; QUrl post; QUrl source; QUrl file; QString md5; QList<PostTag> tags; QStringList creators() const; };`
  - `std::optional<PostInfo> postInfoFromJson(const QByteArray& json, const QUrl& post);` (reflect-cpp com `rfl::DefaultIfMissing`; `post` vem do gatilho, não do `.json`)
  - `PostTag postTagFromText(const QString& text);` (só os cinco namespaces conhecidos)
  - `struct BoardTitle { QString site; QString id; };` `std::optional<BoardTitle> boardTitle(const QString& title);` (`"rule34 1234567"` → `{"rule34", "1234567"}`; nada mais casa)
  - `QUrl postUrlFor(const QString& site, const QString& id);` (`site` sem ponto ganha `.xxx` só para `rule34`; os outros como o script manda o host; `https://<host>/index.php?page=post&s=view&id=<id>`)

- [ ] **Step 1: Escreva os testes que falham** em `tests/tst_posttags.cpp`:
  - `safebooruTagsByNamespace`: do `safebooru.json`, contém `{"creator","dy.jpeg_(gmmarady)_(artist)"}`, `{"series","original"}`, `{"meta","absurdres"}`, `{"","lighthouse"}`, `{"rating","questionable"}` (o `.json` tem `rating: "q"`); `md5 == "16f77525791b7b057678df877be4b246"`; `site == "safebooru"`, `id == "7345416"`; `source == QUrl("https://x.com/gmmarady/status/2125098172741718066")`.
  - `noTagTwice`: nenhuma `PostTag` repetida, mesmo que esteja em `tags` e em `tags_general`.
  - `colonInANameIsNotANamespace`: `postTagFromText("re:zero") == PostTag{"", "re:zero"}`, `postTagFromText("series:re:zero") == PostTag{"series", "re:zero"}`.
  - `boardTitles`: `boardTitle("rule34 1234567")` → `{"rule34","1234567"}`; `boardTitle("My video")`, `boardTitle("rule34 abc")` → `nullopt`.
  - `postUrls`: `postUrlFor("rule34","42") == QUrl("https://rule34.xxx/index.php?page=post&s=view&id=42")`; `postUrlFor("safebooru.org","7") == QUrl("https://safebooru.org/index.php?page=post&s=view&id=7")`.
  - `brokenJson`: `postInfoFromJson("{", {})` é `nullopt`.
- [ ] **Step 2:** Push numa branch e rode `gh workflow run tests.yml --ref <branch>`. Esperado: `tst_posttags` não compila (FAIL).
- [ ] **Step 3:** Implemente as funções acima em `src/posttags.{h,cpp}`.
- [ ] **Step 4:** Rode o Tests de novo. Esperado: `tst_posttags` PASS.
- [ ] **Step 5:** Commit: `PostInfo: gallery-dl's metadata as namespaced tags`.

### Task 2: `MediaDb` v2: posts, hashes e URLs

**Files:**
- Modify: `src/mediadb.h`, `src/mediadb.cpp`
- Test: `tests/tst_mediadb.cpp`

**Interfaces:**
- Consumes: `PostInfo`, `PostTag` (Task 1).
- Produces (em `MediaDb`, todos travando o mutex, para qualquer thread menos a da GUI quando escrevem):
  - `struct KeptPost { QString path; QString sha256; PostInfo info; };`
  - `bool putPost(const KeptPost& post);` (uma transação: `media` com `path`, `origin` = `info.post`, `sha256`, `md5`; `media_urls` com post, source e file; `tags (name, type)` com o namespace em `type`; `media_tags`)
  - `std::optional<KeptPost> postByUrl(const QUrl& post) const;`
  - `std::optional<KeptPost> postOfFile(const QString& path) const;`
  - `void movePath(const QString& from, const QString& to);` (a conversão e um arquivo movido)
- Migração: `PRAGMA user_version` 1 → 2 só acrescenta (`ALTER TABLE media ADD COLUMN sha256 TEXT`, `… md5 TEXT`, `CREATE TABLE media_urls (media INTEGER NOT NULL REFERENCES media (id) ON DELETE CASCADE, url TEXT NOT NULL, PRIMARY KEY (media, url)) WITHOUT ROWID`, `CREATE INDEX media_by_sha256 ON media (sha256)`).

- [ ] **Step 1: Testes que falham** em `tst_mediadb.cpp`:
  - `postRoundTrip`: `putPost` e depois `postByUrl(info.post)` e `postOfFile(path)` devolvem as mesmas tags (a mesma lista, qualquer ordem), o `sha256` e o `md5`.
  - `versionOneGrowsToTwo`: um `media.db` criado com o esquema da versão 1 (o `CREATE` de hoje, copiado no teste) abre, fica com `user_version == 2`, e os `files` que ele tinha continuam lá.
  - `movePathFollowsTheFile`: depois de `movePath(a, b)`, `postOfFile(b)` acha o post e `postOfFile(a)` não.
  - `samePostTwiceIsOneMedia`: dois `putPost` com o mesmo `info.post` deixam uma linha só em `media`, com as tags do segundo.
- [ ] **Step 2:** Tests na nuvem. Esperado: FAIL (as funções não existem).
- [ ] **Step 3:** Implemente a migração e as funções.
- [ ] **Step 4:** Tests. Esperado: PASS, inclusive os testes antigos do `tst_mediadb` e do `tst_playlistsearch`.
- [ ] **Step 5:** Commit: `MediaDb 2: posts, hashes and URLs, Hydrus-style`.

### Task 3: `TagFile` para vídeo: TagLib (MP4 e Matroska)

**Files:**
- Create: `src/tagfile.h`, `src/tagfile.cpp` (o despachante por formato e o código da TagLib)
- Create: `tests/data/tags/sample.mp4`, `tests/data/tags/sample.webm` (1 s, 16×16, gerados uma vez com `ffmpeg -f lavfi -i color=c=gray:s=16x16:d=1 -c:v libx264 sample.mp4` e `… -c:v libvpx-vp9 sample.webm`; menos de 10 KB cada)
- Create: `tests/tst_tagfile.cpp`
- Modify: `CMakeLists.txt` (`find_package(TagLib CONFIG REQUIRED)`, `target_link_libraries(MediaPlayerApp PRIVATE TagLib::tag)`), `tests/CMakeLists.txt`, `tests/vcpkg.json` (`taglib`)

**Interfaces:**
- Consumes: `PostInfo`, `PostTag`, `postTagFromText` (Task 1).
- Produces:
  - `enum class TagFormat { kMp4, kMatroska, kXmpInside, kGif, kXmpSidecar, kNone };` `TagFormat tagFormatOf(const QString& path);` (pela extensão: mp4/m4v/mov; webm/mkv; jpg/jpeg/png/webp/tif/tiff; gif; avif/heif/heic/jxl; o resto `kNone`)
  - `bool writeTags(const QString& path, const PostInfo& info);` (grava numa cópia `<path>.tagging` na mesma pasta, relê com `readTags`, só então troca pelo original; qualquer falha apaga a cópia e devolve `false`)
  - `std::optional<PostInfo> readTags(const QString& path);`
- Os campos, como no spec: MP4 `©ART` = `info.creators().join("; ")`, `©cmt` = o post, freeforms `----:org.qtmediaplayer:tags` (uma entrada por `PostTag::text()`), `…:post`, `…:source`, `…:md5`, `…:site`, `…:id`; Matroska SimpleTags `ARTIST`, `URL` (o post), `KEYWORDS` (`PostTag::text()` separados por `, `, cada `,` dentro de um nome escrito como `\,`), e `QTMP_SOURCE`, `QTMP_MD5`, `QTMP_SITE`, `QTMP_ID`.

- [ ] **Step 1: Testes que falham** em `tst_tagfile.cpp` (cada um copia a fixture para um `QTemporaryDir`):
  - `mp4RoundTrip` e `matroskaRoundTrip`: `writeTags` devolve `true`; `readTags` devolve as mesmas tags, o post, a source, o md5, o site e o id.
  - `videoStreamUntouched`: depois da gravação, os bytes do stream de vídeo (o `mdat` do MP4; o tamanho do `Cluster` do WebM lido pela TagLib) são iguais aos de antes.
  - `matroskaKeepsCommasInTags`: uma tag `"hello,_world"` volta igual.
  - `formats`: `tagFormatOf("a.MP4") == kMp4`, `"a.webm" == kMatroska`, `"a.jpg" == kXmpInside`, `"a.gif" == kGif`, `"a.avif" == kXmpSidecar`, `"a.txt" == kNone`.
  - `brokenVideoIsLeftAlone`: um `.mp4` de 100 bytes aleatórios: `writeTags` devolve `false` e o arquivo fica igual byte a byte, sem `.tagging` ao lado.
- [ ] **Step 2:** Tests na nuvem. Esperado: FAIL.
- [ ] **Step 3:** Implemente `tagFormatOf`, `writeTags` e `readTags` para `kMp4` e `kMatroska` (os outros formatos devolvem `false`/`nullopt` até as Tasks 4 e 5).
- [ ] **Step 4:** Tests. Esperado: PASS. Build APK na branch (`gh workflow run build-apk.yml --ref <branch>`): a TagLib linka em `arm64-android36`.
- [ ] **Step 5:** Commit: `TagFile: the posts' tags inside MP4 and Matroska, by TagLib`.

### Task 4: `TagFile` para imagens: Exiv2 (XMP dentro e ao lado)

**Files:**
- Modify: `src/tagfile.cpp`
- Create: `tests/data/tags/sample.{jpg,png,webp,tif,avif}` (16×16, gerados com o ImageMagick: `magick -size 16x16 xc:gray sample.<ext>`)
- Modify: `tests/tst_tagfile.cpp`, `CMakeLists.txt` (`find_package(exiv2 CONFIG REQUIRED)`, `Exiv2::exiv2lib`), `tests/CMakeLists.txt`, `tests/vcpkg.json` (`{"name":"exiv2","default-features":false,"features":["png","xmp"]}`)

**Interfaces:**
- Consumes: `TagFormat`, `writeTags`, `readTags` (Task 3).
- Produces: `QByteArray xmpPacket(const PostInfo& info);` e `std::optional<PostInfo> postInfoFromXmp(const QByteArray& packet);` (Exiv2 `XmpParser::encode`/`decode`; usados também pela Task 5). Campos: `Xmp.dc.subject` (bag, `PostTag::text()`), `Xmp.lr.hierarchicalSubject` (bag, `ns|name`, as gerais sem prefixo), `Xmp.dc.creator` (seq, os criadores), `Xmp.dc.source` (o post), e num namespace próprio registrado (`Exiv2::XmpProperties::registerNs("https://qtmediaplayer.local/ns/1.0/", "qtmp")`) `Xmp.qtmp.source`, `.md5`, `.site`, `.id`.
- `kXmpSidecar` grava `<path>.xmp` (o pacote inteiro) e não toca no arquivo.
- `Exiv2::XmpParser::initialize()` e `terminate()` uma vez por processo (`main.cpp` e os testes).

- [ ] **Step 1: Testes que falham:** `jpegRoundTrip`, `pngRoundTrip`, `webpRoundTrip`, `tiffRoundTrip` (as mesmas checagens da Task 3); `pixelsUntouched` (o `QImage` antes e depois é igual); `hierarchicalSubject` (o pacote tem `creator|dy.jpeg_(gmmarady)_(artist)` e `lighthouse`); `avifGetsASidecar` (depois de `writeTags`, o `.avif` igual byte a byte e um `.avif.xmp` que `readTags` lê).
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente `xmpPacket`, `postInfoFromXmp` e os casos `kXmpInside` e `kXmpSidecar`.
- [ ] **Step 4:** Tests e Build APK na branch. Esperado: PASS.
- [ ] **Step 5:** Commit: `TagFile: XMP in JPEG, PNG, WebP and TIFF by Exiv2; a .xmp beside AVIF, HEIF and JXL`.

### Task 5: `TagFile` para GIF: o bloco XMP da especificação

**Files:**
- Create: `src/gifxmp.h`, `src/gifxmp.cpp`
- Create: `tests/data/tags/sample.gif` (2 quadros, 16×16), `tests/tst_gifxmp.cpp`
- Modify: `src/tagfile.cpp` (o caso `kGif`), `CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `xmpPacket`, `postInfoFromXmp` (Task 4).
- Produces: `QByteArray gifWithXmp(const QByteArray& gif, const QByteArray& packet);` (vazio se não for um GIF válido) e `std::optional<QByteArray> gifXmp(const QByteArray& gif);`. Algoritmo: percorre os blocos do GIF (cabeçalho, tabela de cores global, extensões, imagens) até o trailer `0x3B`; remove uma extensão de aplicação `XMP DataXMP` que já exista; insere antes do trailer `0x21 0xFF 0x0B "XMP DataXMP"`, o pacote cru (sem sub-blocos, como a especificação do XMP manda), o "magic trailer" de 258 bytes (`0x01`, depois `0xFF` descendo até `0x00`, depois `0x00`) e o `0x3B`.

- [ ] **Step 1: Testes que falham:** `roundTrip` (o pacote volta igual); `framesUntouched` (o `QImageReader` lê os mesmos 2 quadros, mesmos pixels); `replacesAnOldPacket` (gravar duas vezes deixa um bloco só); `notAGif` (bytes de um PNG → `gifWithXmp` vazio).
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente `gifWithXmp`, `gifXmp` e o caso `kGif` do `writeTags`/`readTags`.
- [ ] **Step 4:** Tests. Esperado: PASS.
- [ ] **Step 5:** Commit: `GIF: the posts' tags in the XMP block the XMP spec defines`.

### Task 6: `GalleryDl`: o subprocesso

**Files:**
- Create: `src/gallerydl.h`, `src/gallerydl.cpp`
- Create: `android/src/com/example/qtmediaplayer/GalleryDl.kt`
- Create: `android/gallerydl/requirements.txt` (as versões fixadas das Global Constraints), `cmake/gallerydl_zip.py` (no configure do Android: `pip download --only-binary=:all: --platform any --python-version 3.12 --implementation py --no-deps -r requirements.txt`, extrai as wheels num zip `gallerydl.zip` que vai para os assets do pacote Android; só refaz quando o `requirements.txt` muda)
- Modify: `CMakeLists.txt`, `android/build.gradle` (assets), `tests/CMakeLists.txt`
- Create: `tests/tst_gallerydl.cpp`, `tests/data/gallerydl/fake-gallery-dl.py`

**Interfaces:**
- Produces:
  - `struct BoardLogin { QString apiKey; QString userId; QString cookie; bool isEmpty() const; };` em `gallerydl.h` (a Task 6b guarda e entrega).
  - `namespace gallerydl { struct Run { QStringList files; QString metadata; /* o .json, vazio se não houve */ QString error; }; Run run(const QUrl& post, const QString& dir, bool metadataOnly, const QString& processId, const BoardLogin& login = {}); void cancel(const QString& processId); }`
  - Com `login` não vazio, escreve em `dir` um `config.json` (`{"extractor":{"rule34":{"api-key":…,"user-id":…}}}`) e um `cookies.txt` (Netscape, domínio `.rule34.xxx`), permissão 600, e passa `-c <dir>/config.json --cookies <dir>/cookies.txt`.
  - Argumentos sempre: `-o tags=true --write-metadata -D <dir>`; com `metadataOnly`, mais `--no-download`.
  - No Android, `GalleryDl.kt`: `@JvmStatic fun run(context: Context, args: Array<String>, processId: String): Array<String>` (devolve `[exitCode, stdout, stderr]`) e `@JvmStatic fun cancel(processId: String)`; extrai o asset `gallerydl.zip` para `filesDir/gallerydl/<versão do requirements>` na primeira vez, e roda `<nativeLibraryDir>/libpython.so -m gallery_dl …` com o ambiente que o `YoutubeDL.execute` da youtubedl-android 0.18.1 monta para o yt-dlp (leia no `.aar`: `LD_LIBRARY_PATH`, `PYTHONHOME`, `HOME`, `TMPDIR`, `SSL_CERT_FILE`) e o zip no `PYTHONPATH`. Se o Python ainda não foi extraído, chama antes o `ytdlp::prepare()` que o app já tem.
  - Fora do Android: `QProcess` com `qEnvironmentVariable("MEDIAPLAYER_GALLERYDL", "gallery-dl")` (os testes apontam para o `fake-gallery-dl.py`).

- [ ] **Step 1: Testes que falham** em `tst_gallerydl.cpp`, com o falso (`fake-gallery-dl.py` lê `FAKE_MODE` do ambiente: `ok` escreve `a.jpg` e `a.jpg.json` em `-D`; `two` escreve dois arquivos; `fail` sai com 1 e `ERROR: unsupported URL` no stderr; `hang` dorme 60 s):
  - `downloadsFileAndMetadata` (`files == {dir/a.jpg}`, `metadata == dir/a.jpg.json`), `metadataOnlyWritesNoFile` (o falso confere o `--no-download`), `failureSaysWhy` (`error` contém `unsupported URL`), `cancelStopsAtOnce` (`hang` cancelado em menos de 2 s), `twoFilesBothListed`, `credentialsOnlyInTheRunFolder` (o falso grava os próprios argumentos num arquivo: nenhum contém a chave nem o `pass_hash`; o `config.json` e o `cookies.txt` têm permissão 600 e o conteúdo certo).
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente `gallerydl::run`/`cancel` (desktop) e o `GalleryDl.kt` com o `cmake/gallerydl_zip.py`.
- [ ] **Step 4:** Tests e Build APK na branch: o APK contém `assets/gallerydl.zip` (`unzip -l` no artifact) com `gallery_dl/__init__.py`.
- [ ] **Step 5:** Commit: `gallery-dl in a process of its own, on youtubedl-android's Python`.

### Task 6b: `BoardLogins`: a chave da API e o cookie de login

**Files:**
- Create: `src/boardlogins.h`, `src/boardlogins.cpp`, `tests/tst_boardlogins.cpp`
- Modify: `CMakeLists.txt`, `tests/CMakeLists.txt`, `src/main.cpp` (cria o singleton)

**Interfaces:**
- Consumes: `BoardLogin` (Task 6, `gallerydl.h`).
- Produces:
  - `std::optional<std::pair<QString, QString>> parseApiKeyLine(const QString& text);` (o mesmo teste do script, `src/thumbs/marks.ts`: `api_key=([0-9a-f]{32,})` e `user_id=(\d+)`, em qualquer ordem)
  - `std::optional<QString> parseCookieHeader(const QString& text);` (aceita `user_id=…; pass_hash=…`, com ou sem o `Cookie:` na frente; exige os dois)
  - `class BoardLogins : public QObject` (QML_ELEMENT, `static BoardLogins* instance()`), por site (`"rule34.xxx"`): `Q_INVOKABLE bool setApiKey(const QString& site, const QString& line)`, `Q_INVOKABLE bool setCookie(const QString& site, const QString& text)`, `Q_INVOKABLE void clearApiKey(const QString& site)`, `Q_INVOKABLE void clearCookie(const QString& site)`, `Q_INVOKABLE bool hasApiKey(const QString& site) const`, `Q_INVOKABLE bool hasCookie(const QString& site) const`, `BoardLogin loginFor(const QString& site) const` (thread-safe, para a thread de download), sinal `changed()`. Guarda no `boards.json` pelo `StateFile` (permissão 600; o `StateFile` grava fora da GUI).

- [ ] **Step 1: Testes que falham:** `apiKeyLine` (a linha do rule34 com `&` na frente e sem; uma linha sem `user_id` → `nullopt`), `cookieHeader` (com e sem `Cookie:`; sem `pass_hash` → `nullopt`), `keptAcrossRuns` (um `BoardLogins` novo lê o que o anterior salvou), `fileIsPrivate` (`boards.json` com `QFile::ReadOwner | QFile::WriteOwner` só), `badInputKeepsTheOld` (`setApiKey` com lixo devolve `false` e a chave anterior fica).
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente.
- [ ] **Step 4:** Tests. Esperado: PASS.
- [ ] **Step 5:** Commit: `BoardLogins: rule34's API key and login cookie, kept private`.

> **Mudança de 2026-11-25 (o usuário: "pode ser 1 e 2"), que vale para as Tasks 7 a 13:** o caminho principal não usa o gallery-dl. O `AppPost` traz `tags` (por tipo), `rating`, `md5`, `source` e `file`. O importador recebe um `PostInfo` pronto, montado por `postInfoFromAppPost` (Task 9) ou por `postInfoFromJson` (o gallery-dl, só de reserva). O Qt WebView faz o login (Task 11c). Onde o texto de uma task abaixo diz "gallery-dl", leia "gallery-dl, só quando o post vem sem `tags`".

### Task 7: O importador de um post

**Files:**
- Create: `src/postimport.h`, `src/postimport.cpp`, `tests/tst_postimport.cpp`
- Modify: `CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `PostInfo`/`postInfoFromJson` (1), `MediaDb::putPost` (2), `writeTags` (3–5), `gallerydl::Run` (6).
- Produces: `struct ImportedFile { QString path; int tags = 0; bool inFile = false; };` `struct Import { QList<ImportedFile> files; QString error; };` `Import importPost(const QStringList& files, const PostInfo& info, const QString& videoFolder, const QString& pictureFolder, MediaDb* db, bool move = true);` (o caminho principal: os arquivos baixados pelo motor de hoje e o `PostInfo` do script) e `Import importGalleryRun(const gallerydl::Run& run, const QUrl& post, const QString& videoFolder, const QString& pictureFolder, MediaDb* db);` (a reserva: `postInfoFromJson` do `.json` de cada arquivo, depois `importPost`, depois apaga a pasta do run). Por arquivo: SHA-256 do arquivo como veio, `writeTags`, move para a pasta pelo tipo (`mediaKindOf`: vídeo e GIF para `videoFolder`, imagem para `pictureFolder`, como o `fetchCurl` hoje) com o nome seguro de hoje (`storageSafeName`, e um sufixo ` (2)` se o nome existir), `putPost`; no fim apaga a pasta do run. Roda na thread de trabalho.

- [ ] **Step 1: Testes que falham** (um `MediaDb` num `QTemporaryDir`, o `run` montado à mão com as fixtures das Tasks 1 e 3):
  - `importsAndTags`: o arquivo está na pasta de imagens, `readTags` devolve as tags do `safebooru.json`, `postByUrl(post)` acha o post, a pasta do run não existe mais.
  - `importsEveryFileOfAPost`: dois arquivos e dois `.json` → dois `ImportedFile`, os dois com tags.
  - `neverOverwritesAFileInTheFolder`: com `a.jpg` já na pasta, o importado vira `a (2).jpg` e o antigo fica igual.
  - `unwritableFileKeepsItsBytes`: um formato `kNone` (`.txt` renomeado) → `inFile == false`, `tags > 0`, o post no banco, os bytes iguais.
  - `sha256IsOfTheFileAsItCame`: o `sha256` no banco é o do arquivo antes da gravação.
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente `importPost`.
- [ ] **Step 4:** Tests. Esperado: PASS.
- [ ] **Step 5:** Commit: `A post's import: tags into the file, then the database, the cache gone`.

### Task 8: O terceiro motor do `DownloadManager`

**Files:**
- Modify: `src/downloadmanager.h`, `src/downloadmanager.cpp`, `src/scriptbridge.cpp`
- Test: `tests/tst_downloadmanager.cpp`

**Interfaces:**
- Consumes: `gallerydl::run` (6), `BoardLogins::loginFor` (6b), `importPost` (7), `MediaDb::postByUrl` (2), `boardTitle`/`postUrlFor` (1). Todo run do gallery-dl leva `BoardLogins::instance()->loginFor(post.site)`.
- Produces:
  - `struct PostRef { QUrl url; QString site; QString id; bool isEmpty() const; };` (em `posttags.h`); a URL vazia com `site` e `id` → `postUrlFor`.
  - `int queue(const QUrl& link, const QUrl& referer, const QString& title, bool reduce, const PostRef& post = {});`
  - `Engine::kGalleryDl`; `Entry`, `Job` e `SavedDownload` ganham `post` (`std::string post_url, post_site, post_id` no `downloads.json`, `rfl::DefaultIfMissing` mantém os arquivos antigos legíveis) e `int tags = -1`.
  - `Q_INVOKABLE QString postAt(int row) const;` (o link do post, vazio sem post)
  - `Q_INVOKABLE bool canFillTags(int row) const;` (feito, `boardTitle(title)` casa, e o arquivo sem post no `MediaDb`) e `Q_INVOKABLE void fillTags(int row);` (o gallery-dl com `metadataOnly`, depois só a gravação e o banco, sem mover o arquivo)
  - `QString workPathOf` cobre também os runs do gallery-dl (`<workRoot>/gallerydl/<run>`), e o `load()` apaga os que sobraram.
- O detalhe da linha: `tr("%n tags", "", tags)` com as tags no arquivo, `tr("Tags in the app only")` quando `inFile` é falso, `tr("No tags")` quando caiu no caminho de hoje.
- Um post que o `MediaDb` já tem: a entrada fica `Done` na hora, com o arquivo que o banco conhece e o detalhe `tr("Already downloaded")`.

- [ ] **Step 1: Testes que falham** (o `MEDIAPLAYER_GALLERYDL` apontando para o falso da Task 6):
  - `postGoesThroughGalleryDl`: `queue(link, {}, "rule34 1", false, {url, "rule34", "1"})` → `saved` com o arquivo do falso, detalhe `"N tags"`, `postAt(0) == url`.
  - `withoutPostNothingChanges`: sem `PostRef`, o motor é o de hoje (o yt-dlp falso dos testes atuais).
  - `galleryDlFailureFallsBack`: `FAKE_MODE=fail` → o download termina pelo motor de hoje, detalhe `"No tags"`.
  - `alreadyDownloadedIsNotFetched`: com o post no banco, nenhum processo roda e o detalhe é `"Already downloaded"`.
  - `galleryDlLeftoversGoAtStart`: uma pasta `gallerydl/<run>` deixada no `workRoot` some depois de um `DownloadManager` novo carregar.
  - `fillTagsForAnOldDownload`: uma entrada `Done` antiga com título `"rule34 1"` e sem post → `canFillTags` verdadeiro; `fillTags` → o arquivo ganha as tags, `canFillTags` falso depois.
  - `postSurvivesARestart`: o `PostRef` e as tags voltam do `downloads.json`.
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente, e passe o `PostRef` do `ScriptBridge::queueDownload` ao `queue` (a assinatura muda na Task 9).
- [ ] **Step 4:** Tests. Esperado: PASS, inclusive todo o `tst_downloadmanager` de antes.
- [ ] **Step 5:** Commit: `Downloads: a post goes through gallery-dl, its tags into the file and MediaDb`.

### Task 9: O gatilho: o contrato, o servidor e o intent

**Files:**
- Modify (QtMediaPlayer): `src/ts/contract.d.ts`, `src/ts/app.d.ts`, `src/ts/bridge.mts`, `src/ts/dist/bridge.mjs` (gerado: `npm run build` em `src/ts`), os testes `node:test` de `src/ts`, `src/scriptbridge.cpp`, `src/openwith.{h,cpp}`, `android/src/com/example/qtmediaplayer/PlayerActivity.java`, o QML que trata o `downloadRequested` (`MediaPlayer/UiMain.qml`, `downloadShared`)
- Test: `tests/tst_scriptbridge.cpp`, `tests/tst_openwith.cpp` (se existir; senão, o caso entra no `tst_scriptbridge`)

**Interfaces:**
- Contrato (os dois repositórios, byte a byte): `interface AppPost { /** The post's page. */ url?: string; /** The board's host, e.g. "rule34.xxx". */ site: string; /** The post's id on it. */ id: string }` e `AppDownloadRequest` ganha `/** A post of an image board: the app downloads it with gallery-dl and keeps its tags. */ post?: AppPost`. `AppPost` também tem `/** The user's rule34 API line, "&api_key=…&user_id=…", which the app keeps for gallery-dl. */ apiKey?: string`.
- `app.d.ts`: `queueDownload(url: string, referer: string, title: string, reduce: boolean, postUrl: string, postSite: string, postId: string): number`.
- `bridge.mts`: `post` ausente ou `null` → strings vazias; presente: `site` e `id` texto não vazio (`id` só algarismos), `url` vazio ou http(s), senão 400 `"post isn't a board's post"`. Um `apiKey` presente vai ao app por `app.setApiKey(site, apiKey)` (novo em `app.d.ts`; o `ScriptBridge` chama `BoardLogins::setApiKey`) e nunca entra no log do servidor. O intent não leva a chave.
- Intent: extras `S.com.example.qtmediaplayer.extra.POST_URL`, `…POST_SITE`, `…POST_ID` lidos no `PlayerActivity` junto com o `MODE`; `fetch(link, reduce, postUrl, postSite, postId)`; `OpenWith::downloadRequested(const QString& link, bool reduce, const QString& postUrl, const QString& postSite, const QString& postId)` e `Q_INVOKABLE static QStringList startPost()` (`[url, site, id]`, vazia sem post) para o cold start.

- [ ] **Step 1: Testes que falham:** no `node:test`, `post` válido chega ao `queueDownload`, `post` com `id: "abc"` dá 400, sem `post` as três strings vazias; no `tst_scriptbridge`, um `POST /v1/download` com `post` cria uma entrada com `postAt(row)` igual ao `url` dado.
- [ ] **Step 2:** `npm test` em `src/ts` e Tests na nuvem. Esperado: FAIL.
- [ ] **Step 3:** Implemente os dois caminhos.
- [ ] **Step 4:** `npm test` e `npm run build` (o `dist` regenerado) e Tests (o job `protocol` só passa depois da Task 12 subir o contrato no `main` do script). Esperado: os testes C++ e `node:test` PASS.
- [ ] **Step 5:** Commit: `The script's trigger: AppPost by the server and the intent`.

### Task 10: A conversão leva as tags

**Files:**
- Modify: `src/reducemanager.cpp`
- Test: `tests/tst_reducemanager.cpp` (ou o teste que já cobre a saída da conversão)

**Interfaces:**
- Consumes: `readTags`/`writeTags` (3), `MediaDb::postOfFile`/`movePath` (2).
- Depois de uma conversão terminar (a saída já no lugar, na thread do `ReduceManager`): `readTags(original)` ou, sem tags no arquivo, `postOfFile(original)`; `writeTags(saída, info)`; um registro no banco para a saída (o mesmo post, `putPost` com o caminho novo e o SHA-256 dela).

- [ ] **Step 1: Teste que falha:** `convertedKeepsTheTags` (com a conversão falsa que o teste do `ReduceManager` já usa, a saída `readTags` devolve as tags da entrada, e `postOfFile(saída)` acha o post).
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente.
- [ ] **Step 4:** Tests. Esperado: PASS.
- [ ] **Step 5:** Commit: `Reduce: the 1080p copy keeps the post's tags`.

### Task 11: A tela: "Open post page" e "Fill in tags"

**Files:**
- Modify: `MediaPlayer/DownloadsView.qml` (o menu do item), `src/fileactions.{h,cpp}` (a ação `openPost`), `i18n/qtmediaplayer_pt_BR.ts`
- Test: `tests/tst_ui_downloads.cpp`, `tests/tst_fileactions.cpp` (ou o teste de tela do menu do arquivo que já existe)

**Interfaces:**
- Consumes: `DownloadManager::postAt`, `canFillTags`, `fillTags` (8), `MediaDb::postOfFile` (2).
- `DownloadsView.qml`: dois `MenuItem` novos, `qsTr("Open post page")` (visível quando `postAt(menuRow) !== ""`, abre com `Qt.openUrlExternally`) e `qsTr("Fill in tags")` (visível quando `canFillTags(menuRow)`).
- `FileActions::actionsFor` acrescenta `{key: "openPost", text: tr("Open post page")}` quando `MediaDb::instance()->postOfFile(path)` existe; `run("openPost", url)` chama `QDesktopServices::openUrl(post)`.
- Traduções: `Open post page` → `Abrir página do post`; `Fill in tags` → `Preencher tags`; `%n tags` → `%n tag`/`%n tags`; `Tags in the app only` → `Tags só no app`; `No tags` → `Sem tags`; `Already downloaded` → `Já baixado`.

- [ ] **Step 1: Testes que falham** (pela tela, com `QTest::mouseClick` nas posições dos itens):
  - `postMenuOpensThePost`: numa lista com uma entrada com post, segurar o item abre o menu com "Open post page"; o toque chama o `openUrlExternally` (um `QDesktopServices::setUrlHandler("https", …)` no teste registra o link) com o link do post.
  - `noPostNoMenuItem`: numa entrada sem post, o item não aparece.
  - `fillTagsFromTheMenu`: numa entrada antiga `"rule34 1"`, "Fill in tags" aparece, e o toque deixa o detalhe da linha em `"N tags"`.
  - `fileMenuHasOpenPost` (no `tst_fileactions`): `actionsFor` de um arquivo com post tem `openPost`; de um sem post, não.
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente o QML e a ação; regenere o `.ts` com o `lupdate` do `CLAUDE.md` e traduza; `lrelease … -qm /tmp/x.qm` diz "0 unfinished".
- [ ] **Step 4:** Tests e o X11 na branch (`gh workflow run x11.yml --ref <branch>`). Esperado: PASS, sem erro de QML.
- [ ] **Step 5:** Commit: `Downloads and the file menu: Open post page, Fill in tags`.

### Task 11b: Configurações: colar a chave e o cookie

**Files:**
- Modify: `MediaPlayer/ScriptBridgeSettings.qml` (a seção Image Board Helper), `i18n/qtmediaplayer_pt_BR.ts`
- Test: `tests/tst_ui_scriptbridge.cpp`

**Interfaces:**
- Consumes: `BoardLogins` (6b).
- Dois grupos para `rule34.xxx`: "API key" (`qsTr("Paste API key")` cola da área de transferência com `setApiKey`; `qsTr("Clear")`; a linha `qsTr("Key saved")` ou `qsTr("No key")`; uma colagem inválida mostra `qsTr("Not a key: paste the whole &api_key=…&user_id=… line")`) e "Login cookie" (`qsTr("Paste login cookie")`, `qsTr("Clear")`, `qsTr("Cookie saved")`/`qsTr("No cookie")`, inválida: `qsTr("Not a login cookie: paste user_id=…; pass_hash=…")`). Nunca mostra o valor guardado.
- Traduções: `Paste API key` → `Colar chave da API`; `Paste login cookie` → `Colar cookie de login`; `Clear` → `Apagar`; `Key saved` → `Chave salva`; `No key` → `Sem chave`; `Cookie saved` → `Cookie salvo`; `No cookie` → `Sem cookie`; as duas mensagens de erro, como o script já traduz (`apiKeyBad`).

- [ ] **Step 1: Testes que falham** (pela tela): `pasteApiKey` (com a linha na área de transferência, o toque em "Paste API key" deixa "Key saved" e `hasApiKey("rule34.xxx")`), `pasteBadApiKey` (lixo → a mensagem de erro, a chave anterior fica), `pasteCookie`, `clearCookie`, `neverShowsTheSecret` (nenhum `Text` da seção contém a chave nem o `pass_hash`).
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente e traduza (`lrelease` "0 unfinished").
- [ ] **Step 4:** Tests e X11 na branch. Esperado: PASS.
- [ ] **Step 5:** Commit: `Settings: paste rule34's API key and login cookie`.

### Task 11c: Login no rule34 pelo app (Qt WebView)

**Files:**
- Create: `MediaPlayer/BoardLogin.qml` (a página com o `WebView`), `android/src/com/example/qtmediaplayer/BoardCookies.kt`
- Modify: `MediaPlayer/ScriptBridgeSettings.qml` (o botão "Log in to rule34"), `MediaPlayer/CMakeLists.txt`, `CMakeLists.txt` (`find_package(Qt6 COMPONENTS WebView)`, só no Android; `QtWebView::initialize()` no `main.cpp`, antes do `QGuiApplication`), `src/boardlogins.{h,cpp}`, os workflows (`qtwebview` nos módulos do Qt do Android em `build-apk.yml`)
- Test: `tests/tst_boardlogins.cpp`, `tests/tst_ui_scriptbridge.cpp`

**Interfaces:**
- Consumes: `BoardLogins` (6b).
- Produces: `Q_INVOKABLE bool BoardLogins::takeBrowserLogin(const QString& site, const QString& cookieHeader, const QString& userAgent);` (guarda o cookie e o User-Agent; falso se o cabeçalho não tem `pass_hash`), `BoardLogin` ganha `QString userAgent`, `gallerydl::run` passa `-o user-agent=<userAgent>` quando há um; `BoardCookies.kt`: `@JvmStatic fun cookiesFor(url: String): String` (o `CookieManager.getInstance().getCookie(url)`, inclusive os `HttpOnly`).
- `BoardLogin.qml`: `WebView { url: "https://rule34.xxx/index.php?page=account&s=login&code=00" }`; a cada `loadingChanged` terminado com uma URL de `page=account&s=home`, chama `BoardLogins.takeBrowserLogin("rule34.xxx", <cookies pelo JNI>, webView.httpUserAgent)` e fecha com `qsTr("Logged in")`. Fora do Android (testes, X11) o botão fica escondido: o Qt WebView de desktop precisaria do WebEngine.
- Traduções: `Log in to rule34` → `Entrar no rule34`; `Logged in` → `Conectado`.

- [ ] **Step 1: Testes que falham:** `tst_boardlogins::browserLoginKeepsCookieAndAgent` (o cabeçalho e o User-Agent voltam em `loginFor`), `tst_boardlogins::browserLoginWithoutPassHashIsRefused`, `tst_gallerydl::userAgentGoesToGalleryDl` (o falso registra o `-o user-agent=…`), `tst_ui_scriptbridge::loginButtonOnlyOnAndroid` (no desktop, o botão não está visível).
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente; Build APK na branch com o `qtwebview` instalado.
- [ ] **Step 4:** Tests e Build APK. Esperado: PASS; o APK tem `libQt6WebView*.so` e o plugin Android do WebView.
- [ ] **Step 5:** Commit: `Settings: log in to rule34 in a WebView; its cookies and agent for gallery-dl`.

### Task 14: `FileMetadata`: todos os campos no cartão Info

(Pedido do usuário de 2026-11-25: "cria uma struct que mostra todos os campos possíveis em metadados de um arquivo mesmo não sendo usados e mostra no menu Info"; e "se não tiver no próprio player, cria um campo: source, url, site, webpage, download link".)

**Files:**
- Create: `src/filemetadata.h`, `src/filemetadata.cpp`, `tests/tst_filemetadata.cpp`
- Modify: `src/mediainfo.{h,cpp}` (as seções vêm do `FileMetadata`), `src/downloadmanager.{h,cpp}` (`std::optional<DownloadRecord> recordOf(const QString& path) const`), `i18n/qtmediaplayer_pt_BR.ts`
- Test: `tests/tst_ui_info.cpp` (novo)

**Interfaces:**
- Consumes: `MediaDb::postOfFile` (2), `readTags` (3–5), o registro do `downloads.json` (8).
- Produces: `struct FileMetadata` com grupos `File` (nome, pasta, tamanho, MIME, criado, modificado), `Tags` (todas as chaves do `QMediaMetaData`), `Video` (codec, resolução, fps, bitrate, HDR, rotação, duração), `Audio` (codec, bitrate, taxa, canais), `Exif` (marca, modelo, lente, data da foto, exposição, abertura, ISO, distância focal, flash, GPS lat/lon/alt, orientação, espaço de cor, software), `Xmp` (`dc:subject`, `dc:creator`, `dc:source`, `lr:hierarchicalSubject`), `Post` (site, id, página, source, md5, SHA-256, tags por namespace) e `Origin` (fonte, site, página, link de download, referer, baixado em) — todos `QString`, vazio quando não há; `FileMetadata fileMetadataOf(const QString& path)` (arquivo, EXIF/XMP pelo Exiv2, post e origem); `void FileMetadata::takePlayer(const QMediaMetaData&)`; `QList<InfoSection> infoSectionsOf(const FileMetadata&)` — todo campo vira uma linha, vazio como "—"; um grupo inteiro vazio vem `collapsed`.
- `InfoSection` ganha `bool collapsed` (o QML do Info recolhe).

- [ ] **Step 1: Testes que falham:** `tst_filemetadata`: `everyFieldHasARow` (as linhas de `infoSectionsOf` cobrem todos os campos, vazios como "—"), `exifOfAJpeg` (uma fixture JPEG com EXIF gravado pelo Exiv2 no teste: marca, modelo, ISO), `postAndOrigin` (um arquivo com post no `MediaDb` e um registro de download: site, página, link de download, tags por namespace), `emptyGroupsCollapse`; `tst_ui_info`: o Info de um arquivo comum mostra "—" nos campos de Post e os grupos vazios recolhidos.
- [ ] **Step 2:** Tests. Esperado: FAIL.
- [ ] **Step 3:** Implemente; o `MediaInfo` passa a montar as seções pelo `FileMetadata` (as do decodificador e do renderizador continuam como hoje).
- [ ] **Step 4:** Tests e X11. Esperado: PASS.
- [ ] **Step 5:** Commit: `Info: every metadata field a file may have, empty ones as —`.

### Task 12: O Image Board Helper manda o gatilho

**Files (repositório `~/projects/ImageBoardHelper`, numa branch nova a partir do `origin/main`; hoje o clone está em `rub-edges`):**
- Modify: `types/qtmediaplayer.d.ts` (o mesmo texto da Task 9), `src/post/app.ts`, `src/header.txt` e `src/core/site.ts` (versão `2.2.0`), `CHANGELOG.md`, `image-board-helper.user.js` (gerado por `npm run build`), `docs/qtmediaplayer.md` (o contrato)

**Interfaces:**
- Consumes: `AppPost` (Task 9).
- `appDownload(fileUrl, reduce, title)` manda `post: { url: modal.link.href, site: SITE, id: postId(modal.link), apiKey, tags, rating, md5, source, file }` no corpo; `tags` = `{ artist, character, copyright, metadata, general }` lidos da barra lateral da página do post (`li.tag-type-artist a`, …: o texto do link, espaços trocados por `_`), ou, quando o post está aberto no visualizador do script sem a barra, pela API com a chave (`s=post&id=<id>&json=1&fields=tag_info`, `type` `artist`/`character`/`copyright`/`metadata`/`tag`); `rating`, `md5`, `source` e `file` da mesma resposta ou da página; uma função nova `postTags(id): Promise<AppPostTags | null>` em `src/post/post.ts`, com teste em `tools/`; com `apiKey` = o `GM_getValue('r34ApiKey')` quando `SITE === 'rule34.xxx'` e houver chave (exporte o `apiKey()` de `src/thumbs/marks.ts`); `sendToApp` acrescenta aos `extras` do intent `S.${APP}.extra.POST_URL=${encodeURIComponent(modal.link.href)}`, `S.${APP}.extra.POST_SITE=${SITE}` e `S.${APP}.extra.POST_ID=${postId(modal.link)}` quando `mode !== 'play'`.

- [ ] **Step 1:** Mude o contrato e o `app.ts`; suba a versão e o `CHANGELOG.md` ("2.2.0: the app downloads a post with gallery-dl and keeps its tags").
- [ ] **Step 2:** `npm run build && npm run check`. Esperado: tudo verde (o build confere as duas versões iguais).
- [ ] **Step 3:** `diff types/qtmediaplayer.d.ts ~/projects/QtMediaPlayer/src/ts/contract.d.ts` não imprime nada.
- [ ] **Step 4:** Commit, push da branch, PR e merge no `main` do script (o workflow Tests dele verde); só então o push do QtMediaPlayer, para o job `protocol` comparar com o contrato novo.
- [ ] **Step 5:** Commit: `2.2.0: the app downloads a post with gallery-dl and keeps its tags`.

### Task 13: Fechamento: documentação, nuvem e celular

**Files:**
- Modify: `CLAUDE.md` (seção Image Board Helper: o `post` do contrato e os extras do intent; uma linha sobre o gallery-dl e as tags apontando para o spec), `src/CLAUDE.md` (o `DownloadManager` com três motores, `TagFile`, `MediaDb` v2), `docs/file-index.md` (regenerado), `TODO.md` (o que falta conferir no celular)

- [ ] **Step 1:** Atualize os documentos.
- [ ] **Step 2:** Push e as três execuções na nuvem: Tests (inclusive `protocol`), Build APK e X11. Esperado: todas `success`.
- [ ] **Step 3:** `./buildApk.py -g` instala o APK da nuvem; no celular, um ⬇ App num post de vídeo do rule34 e num de imagem: o arquivo na pasta, a linha com "N tags", "Open post page" abre o post, o cookie colado nas Configurações e a chave vinda do script aparecem como "Cookie saved"/"Key saved", e `exiftool`/`ffprobe` no container mostram as tags dentro do arquivo (puxado com `adb pull`).
- [ ] **Step 4:** Commit: `Docs: the image boards' tags`.
