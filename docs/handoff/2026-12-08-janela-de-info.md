# Handoff: a janela de info única, fase 2d (2026-12-08, 11:05)

O usuário trocou de conta no meio da fatia (c). Este arquivo diz onde o
trabalho parou e o que fazer, na ordem. A tarefa inteira é o
`prompts/owl-info-windows.zip` (`PROMPT_CLAUDE_CODE.md`); as decisões já
tomadas com o usuário estão na memória `unified-info-window.md` (não as
pergunte de novo; ele quer uma pergunta por vez).

## Onde está

- Worktree: `/home/joao/projects/OwlView/.claude/worktrees/info-window`,
  branch local `feat/info-window`. O remote é outra branch:
  `origin/feat/unified-info-window` (push com
  `git push origin HEAD:feat/unified-info-window`).
- No remote: `0bc6bb4` (0.0.54, a página: `infopage.h`, `infowriter.{h,cpp}`,
  `tst_infopage`). Tests 48082163722 verde, 105/105, com o `infopage` no Run.
- **Só local, ainda sem push:**
  - `d014f48` (0.0.55): o Exiv2 com a feature `bmff` do vcpkg (HEIC, AVIF, CR3)
    nos dois `vcpkg.json`; o `cmake/owlstl.cmake` para o configure sem
    `EXV_ENABLE_BMFF`; `Libraries::heif` e o teste `exiv2ReadsHeif`.
  - `829f4b6` (0.0.56): `stl::fileinfo::classify()` (`packages/owl-stl`,
    `classify.{h,cpp}`), o `Container::brand` do FFmpeg, o `InfoReader`
    (`src/media/info/inforeader.{h,cpp}`) e os testes `tst_fileinfokind` e
    `tst_inforeader`.
  - este handoff (só docs).
- X11 48082086565 (do push do `0bc6bb4`) ainda rodava às 11:05.
- O celular estava ocupado: um `maestro termux` recompilando o FFmpeg do
  vcpkg, "+1 hora" (o usuário, 11:00). Nada pesado local até ele acabar.

## O que fazer, na ordem

1. Ler o X11 48082086565
   (`gh run view 48082086565 --json status,conclusion`). Verde: seguir.
   Vermelho: a skill `cloud-builds`, depois corrigir antes de qualquer push.
2. Push dos dois commits:
   `git push origin HEAD:feat/unified-info-window`, e disparar os Tests nessa
   ref (`gh workflow run tests.yml --ref feat/unified-info-window`; o X11 roda
   sozinho no push). O Exiv2 (e a brotli dos testes) recompila uma vez.
3. Na saída do passo Run, conferir `fileinfokind`, `inforeader` e
   `fileinfolibraries` (o `exiv2ReadsHeif`). Uma falha: a skill
   `cloud-tests`.
4. Fatia (c): o `InfoWindow.qml` (abaixo).
5. Depois, o resto da fase 2d (o primeiro item de "Agora" no `TODO.md`):
   `content://`, os modelos de imagem e de áudio, as tags do TagLib e do XMP,
   o "como toca" (o decodificador) carregado ao abrir. Então a fase 3: trocar
   as janelas antigas pela nova.

## Fatia (c): o `InfoWindow.qml`

O desenho é o protótipo que o usuário aprovou,
https://claude.ai/artifact/CQDWL8gWTCvVU3NqL3CjoJ (privado da conta antiga).
A cópia dele fica em `docs/handoff/2026-12-08-janela-de-info/` (exportada
pelo usuário em 2026-12-08 às 11:30): `Main` (o vídeo completo), `File` (o
arquivo comum), `Image` e `Audio` (as páginas de foto e de áudio, para os
modelos que faltam) e o `canvas.json`. Para ver uma prancha, ela precisa do
`_runtime/` da exportação (o React do canvas), que ficou de fora: leia o
HTML. O protótipo dá os papéis e a ordem; as
peças e os valores são os do projeto, nunca os hex do protótipo.

### A lista (o que cada papel usa, e o que decidiu)

A família lida: `MetadataInfo.qml` (a aba Info do player) e o diálogo Info do
`ItemActions.qml` (o item segurado); mais o `AppDialog`, o `SettingsChoice`
(o que recolhe), o `FileBrowserPanel` (chips, carregando) e o `Toast`.

| Papel | Como | O que decidiu |
|---|---|---|
| A janela | `AppDialog` com `padding: 0` (as linhas tocáveis vão de borda a borda; as margens de 20 ficam dentro delas) e a altura limitada ao overlay menos uma margem, o conteúdo num `Flickable` com o `Config.flickDeceleration`/`flickVelocity` | a peça compartilhada (o diálogo Info do item usa) |
| Título "Info" | `Label` em `HeadingText` | a família (o diálogo Info do item); o `drawtext.h` diz "a panel's title (Info…)" |
| Copiar tudo, fechar | `CircleButton` no cabeçalho, `icons/copy.svg` e `icons/x.svg`, `Accessible.name` | o protótipo põe os dois no cabeçalho; o `CircleButton` é a peça de 44 dp (`TopCorner`) |
| Título do arquivo | `StrongNameText` (16 bold), `elide: Text.ElideRight` | o valor do protótipo no tema |
| Linha de fatos | `DetailText` (13 cinza) | idem |
| Chips do formato | `Rectangle` de raio 4, `Config.fieldColor`, `Label` em `ChipText` | como os chips do `FileBrowserPanel` (raio 4, `ChipText`); o fundo é o mais próximo do `#313131` que o `Config` expõe |
| Lendo | `BusyIndicator` de 28 e um `Label` em `CaptionText` ("Reading the file…"), sob o cabeçalho, enquanto `reader.busy` | a família mostra o carregando com o `BusyIndicator` (3 de 4 arquivos) |
| Vazio | `Label` em `HintText` ("Nothing to show"), quando não está lendo e não há seções | `HintText` é "what is empty" no `drawtext.h` |
| Divisor entre seções | `Rectangle` de 1 em `Config.currentLineColor` | é o `rgba(255,255,255,.08)` do protótipo, exato (alfa 20) |
| Cabeçalho da seção | `AbstractButton` como o do `SettingsChoice`: `SectionLabel` (13, maiúsculas, espaçado), a peek em `DetailText` (só fechada, `ElideRight`, à direita), `Icon` `icons/chevron-down.svg` com `tint: Config.dimTextColor` girando por `IconAnim`; fundo `Config.currentLineColor` quando apertado; 44 de altura | `SettingsChoice` |
| Linha | `AbstractButton`: o rótulo em `DetailText` numa coluna de ~104, o valor em `BodyText` com `wrapMode: Text.WrapAnywhere` | os valores da família (`BodyText` nos dois membros) |
| Chips das tags | pílulas de 32, `Config.currentLineColor`, `ChipText`; o toque copia | o protótipo |
| Copiado | `Toast` dentro da janela, `qsTr("Copied: %1").arg(<rótulo ou tag>)` | o protótipo mostra o que foi copiado; o `Toast` é a peça |

- **Aberta ou fechada:** cada seção começa com o `open` dela; o que o usuário
  inverteu fica numa `property list<int> flipped` da janela (pelo `section`,
  não pelo índice), que se esvazia quando a `source` muda. Assim a troca de
  idioma (que refaz a página) não fecha o que ele abriu.
- **Copiar tudo é C++:** uma função `QString textOf(const InfoPage&)` no
  `infowriter.{h,cpp}` (título, subtítulo, fatos, chips numa linha; depois cada
  seção: o título, `rótulo: valor` por linha, as tags numa linha; uma linha
  em branco entre os blocos, como o `Clipboard::setSections`), um caso no
  `tst_infopage`, e `Q_INVOKABLE QString text() const` no `InfoReader`. O QML
  chama `Clipboard.setText(reader.text())` e mostra o Toast.
- A janela: `property url source`; o `InfoReader` dentro dela lê
  `root.opened ? root.source : ""` (não lê fechada).
- `objectName`s para o teste: `infoWindow`, `infoTitle`, `infoCopyAll`,
  `infoClose`, `infoBusy`, `infoEmpty`, `infoSection-<section>` (o cabeçalho),
  `infoPeek-<section>`, `infoRow-<section>-<índice>`, `infoToast`.

### Os arquivos

- `MediaPlayer/InfoWindow.qml`, listado em `QML_FILES` do
  `MediaPlayer/CMakeLists.txt`. Importa `QtQuick.Controls.Material` (nunca o
  `QtQuick.Controls` sozinho), `pragma ComponentBehavior: Bound`, nenhuma
  propriedade `var`, toda função anotada.
- `tests/tst_ui_infowindow.cpp` com `add_ui_test(infowindow)`. Os tipos C++
  que o QML usa entram nas `SOURCES` do `AppTypes` no `tests/CMakeLists.txt`
  (`infopage.h`, `infowriter.{h,cpp}`, `inforeader.{h,cpp}`), e o `AppTypes`
  passa a linkar `owl-stl::fileinfo` (as macros `OWL_STL_*` do
  `static_assert` do `inforeader.cpp` só existem com ele).
- O teste (`UiHarness::loadPopup("MediaPlayer", "InfoWindow", {source})`,
  `open()`, `QTRY_VERIFY` até `infoBusy` sumir; nada de `qWait` fixo), com o
  `h264_sdr.mp4` de `tests/data/media`:
  - o título é "Test pattern" e há chips MP4 e H.264;
  - um toque no cabeçalho da seção Video esconde as linhas e mostra a peek;
    outro a abre de novo;
  - um toque numa linha põe o valor na área de transferência
    (`QGuiApplication::clipboard()->text()`) e mostra o `infoToast`;
  - o copiar tudo põe o texto inteiro (começa pelo título, tem a seção File);
  - um arquivo que não existe mostra o `infoEmpty`;
  - o fechar fecha (`opened` falso).
- Texto novo ("Copied: %1", "Reading the file…", "Nothing to show"; "Info",
  "Copy all" e "Close" já existem): `lupdate` como no `CLAUDE.md`, traduzir
  (pt_BR com acentos), `lrelease` com "0 unfinished".
- `VERSION` 0.0.57 no mesmo commit; `docs/file-index.md` com os arquivos
  novos; `clang-format --dry-run --Werror` nos `.cpp`/`.h`; `qmllint` (o
  `~/Qt/6.12.1/gcc_arm64/bin/qmllint`) sem achado da categoria compiler.
- Ninguém abre a janela ainda: ligá-la ao "i" do player e ao Info do item é a
  fase 3.
