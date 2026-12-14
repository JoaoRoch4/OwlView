# Varredura recursiva de tags — plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O `TagScan` desce em todas as subpastas de uma pasta escolhida, lê as tags de dentro dos arquivos e procura os posts online; um "Refazer tudo" recomeça com um `media.db` novo; a Info mostra as tags do banco.

**Architecture:** Uma caminhada pura (`tagwalk`) acha os arquivos; o `TagScan` ganha um modo "pasta" ao lado do modo de hoje (os arquivos do índice), um leitor de tags injetável e o `redoAll()`; o `MediaDb` ganha `reset()`; uma seção QML nova em Configurações → Arquivos; o `InfoReader::read` junta as tags do banco.

**Tech Stack:** C++23, Qt 6.12.1 (Quick, Qt Test), SQLite, owl-stl; testes em `tests/` (preset `ci` na nuvem).

**Spec:** `docs/superpowers/specs/2026-12-14-varredura-recursiva-de-tags-design.md`

## Global Constraints

- Nada de disco nem de rede na thread da interface; a caminhada e o `reset()` rodam no worker do `TagScan`.
- Dado partilhado entre threads: `owl::core::Mutex` com `OWL_GUARDED_BY`; nenhum `reinterpret_cast`.
- Todo `Q_PROPERTY` é `FINAL`; QML sem `var`, funções anotadas, só `QtQuick.Controls.Material`.
- Endereços (a chave de configuração não conta) em `src/core/addresses.h`.
- Textos em inglês (`qsTr`/`tr`), traduzidos em `i18n/qtmediaplayer_pt_BR.ts` (lupdate + "0 unfinished").
- Log pelo `owl::core::applog` (categoria `kJobs`), em inglês.
- `VERSION` sobe o patch; `docs/file-index.md` regenerado com os arquivos novos; `#include "moc_<name>.cpp"` no fim de todo `.cpp` com `Q_OBJECT`.
- O "Buscar tags" da aba do Image Board Helper fica onde está e continua com os arquivos do índice.
- O PR #56 (outra thread) muda o `PostKey`, o fim do `keyOf()` e as linhas depois do `lookUp()` em `tagscan.cpp`: faça o merge da `main` depois que ele entrar e não reescreva essas partes.

## Review Focus

1. **Parar no meio da caminhada** de uma árvore grande: o botão volta a Buscar em menos de 1 s, sem travar a interface (teste em Task 3).
2. **Arquivo apagado entre a caminhada e a leitura:** conta como conferido, sem erro nem tag (Task 3).
3. **"Refazer tudo" com o índice caminhando:** as escritas do índice caem no banco novo, sem travar nem corromper (Task 4: `reset()` sob a trava do `MediaDb`).
4. **Pasta do cartão SD ou de outro provedor no seletor:** recusada com aviso, a pasta anterior fica (Task 3, `setFolderFromTree` com uma URI fora do armazenamento).
5. **Fechar o app no meio de uma varredura:** o destrutor do `TagScan` para e espera o worker (já é assim; Task 3 confere que o modo pasta também).

---

### Task 1: A caminhada recursiva

**Files:**
- Create: `src/jobs/tagwalk.h`, `src/jobs/tagwalk.cpp`
- Test: `tests/tst_tagwalk.cpp`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces: `namespace owl::jobs::tagwalk { QStringList mediaUnder(const QString& root, const std::atomic_bool& stop); }` — caminhos absolutos dos arquivos de mídia sob `root`, em qualquer profundidade, ordenados por caminho.

- [ ] **Step 1: Write the failing tests** (`tst_tagwalk`, árvore num `QTemporaryDir`):
  - `findsEveryDepth`: `a.mp4`, `1/2/3/4/5/b.jpg` → os dois.
  - `skipsHiddenAndAndroid`: `.thumbs/c.mp4` e `Android/media/d.mp4` (Android logo abaixo da raiz) → nenhum; `x/Android/e.mp4` → achado.
  - `doesNotFollowLinks`: `link -> ..` (symlink) → nada repetido, termina.
  - `onlyMedia`: `f.txt` → fora (o critério é `owl::media::formats::mediaKindOf(name) != kNone`).
  - `stopsAtOnce`: `stop` já `true` → lista vazia.
- [ ] **Step 2:** `cmake --build build/build-tests --target tst_tagwalk` falha (arquivo não existe).
- [ ] **Step 3:** Implementar com `QDirListing` (`ExcludeOther`) e uma pilha de pastas, como o `walk()` de `mediaindex.cpp` sem o `kMaxDepth`: pula nomes com `.`, pastas que são links e `Android` na profundidade 0; confere `stop` a cada entrada.
- [ ] **Step 4:** `QT_QPA_PLATFORM=offscreen build/build-tests/tst_tagwalk` passa.
- [ ] **Step 5:** Commit "TagScan: a caminhada sem limite de profundidade".

### Task 2: `MediaDb::reset()`

**Files:**
- Modify: `src/library/database/mediadb.h`, `src/library/database/mediadb.cpp`
- Test: `tests/tst_mediadb.cpp`

**Interfaces:**
- Produces: `bool MediaDb::reset();` — fecha o banco, renomeia o arquivo para `<path>.bak` (apaga o `.bak` anterior), abre um novo com `kSchema` + `migrate()`, chama `tags_changed_`; devolve `false` (e reabre o antigo) se o rename falhar. Nunca da thread da interface. Guarda o caminho em `path_`.

- [ ] **Step 1: Write the failing test** `resetStartsEmptyAndKeepsBackup`: um `putPost` com a tag `artist:x`; `QVERIFY(db.reset())`; `allTags()` vazio; `QFile::exists(path + ".bak")`; um `putFileTags` depois funciona e `allTags()` tem 1.
- [ ] **Step 2:** o teste falha (`reset` não existe).
- [ ] **Step 3:** Implementar sob `mutex_`; o abrir do construtor vira uma função `open(path)` usada pelos dois.
- [ ] **Step 4:** `tst_mediadb` passa inteiro.
- [ ] **Step 5:** Commit "MediaDb: reset() com o antigo em media.db.bak".

### Task 3: O modo pasta do `TagScan`

**Files:**
- Modify: `src/jobs/tagscan.h`, `src/jobs/tagscan.cpp`, `src/storage/folderpicker.{h,cpp}`, `src/main.cpp`
- Test: `tests/tst_tagscan.cpp` (novo), `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `tagwalk::mediaUnder` (Task 1).
- Produces, em `TagScan`:
  - `using TagReader = QList<owl::library::post::PostTag> (*)(const QString& path);` e `void setTagReader(TagReader reader);` (main passa `&owl::library::database::readFileTags`).
  - `Q_PROPERTY(QString folder READ folder NOTIFY changed FINAL)` — vazio = todo o armazenamento (`FileBrowser::storagePath()`); guardado em `QSettings` `tagScan/folder`.
  - `Q_PROPERTY(QString folderName READ folderName NOTIFY changed FINAL)` — o nome da pasta, ou "" para o armazenamento inteiro (o QML escreve o texto).
  - `void setFolder(const QString& path);`, `bool setFolderFromTree(const QString& tree_uri);` (como o do `DownloadManager`: `owl::storage::treeUriPath`; recusa emite `folderRefused()`).
  - `Q_INVOKABLE void chooseFolder();` → `owl::storage::folderpicker::pick(TagScan*)` (propósito 2 no `TreePicker`; o `onPicked` despacha pelo propósito).
  - `Q_INVOKABLE void scanFolder();` — como `start()`, mas a lista vem de `mediaUnder(folder)` dentro do worker; `total` é publicado quando a caminhada acaba.
  - `signals: void folderRefused(); void scanEnded();`
- Por arquivo (os dois modos): tags com tipo no banco → pula; `tagsReadAt(path) != modified` → `reader(path)` e `putFileTags`; com tipo agora → `tagged`; senão, só com `hasKey()`, o caminho de hoje (`keyOf`/`lookUp`/`importPost`). No modo pasta, cada arquivo achado também vai para `putFiles` (em lotes de 200, o `KeptFile` como o do `MediaIndex`), para a busca achar os arquivos fundos.

- [ ] **Step 1: Write the failing tests** (`tst_tagscan`, `MediaDb` num `QTemporaryDir`, `BoardLogins` sem chave, um leitor falso que dá `character:y` para `deep/1/2/3/4/a.mp4` e nada para os outros):
  - `folderScanReadsEmbeddedTags`: `setFolder(tmp)`, `scanFolder()`, `QTRY_VERIFY(!scan.running())`; `total == 3`, `checked == 3`, `tagged == 1`; `db.tagsOf({a})` tem `character:y`; `db.candidates(<query "y">, "", 10)` acha `a.mp4`.
  - `withoutKeyNoLookup`: os dois outros ficam sem tags e `tagged == 1` (nenhum pedido: sem chave o `lookUp` nem é chamado).
  - `stopDuringWalk`: 2.000 pastas vazias e um arquivo; `scanFolder(); stop();` → `QTRY_VERIFY_WITH_TIMEOUT(!scan.running(), 1000)`.
  - `vanishedFileCountsAsChecked`: o leitor falso apaga o arquivo antes de ler → `checked` conta, sem tag, sem log de erro.
  - `refusesForeignTree`: `setFolderFromTree("content://com.android.externalstorage.documents/tree/1234-5678%3A")` → `false`, `folderRefused` emitido, `folder()` igual.
  - `folderIsRemembered`: `setFolder(p)`; um `TagScan` novo lê `folder() == p`.
- [ ] **Step 2:** os testes falham (os membros não existem).
- [ ] **Step 3:** Implementar; o `start()` de hoje continua com o `Source`.
- [ ] **Step 4:** `tst_tagscan`, `tst_ui_scriptbridge` e `tst_mediaindex` passam.
- [ ] **Step 5:** Commit "TagScan: varrer uma pasta inteira, com as tags de dentro dos arquivos".

### Task 4: "Refazer tudo"

**Files:**
- Modify: `src/jobs/tagscan.{h,cpp}`, `src/main.cpp`
- Test: `tests/tst_tagscan.cpp`

**Interfaces:**
- Consumes: `MediaDb::reset()` (Task 2), `scanFolder()` (Task 3), `MediaIndex::rescan()` e o sinal `walked()`.
- Produces: `void setIndex(owl::library::database::MediaIndex* index);` e `Q_INVOKABLE void redoAll();` — para o worker, no worker faz `MediaDb::instance()->reset()`; de volta à interface, `index->rescan()` e, no próximo `walked()` (uma vez só), `scanFolder()`. Log: "tag scan: redo all, old database kept as media.db.bak".

- [ ] **Step 1: Write the failing test** `redoAllStartsOver`: banco com `artist:old` noutro arquivo; `redoAll()`; `QTRY_VERIFY(scanEnded)`; `allTags()` não tem `artist:old`, tem `character:y`; existe `media.db.bak`. Sem índice (`setIndex(nullptr)`) a varredura começa logo depois do `reset()`.
- [ ] **Step 2:** falha.
- [ ] **Step 3:** Implementar.
- [ ] **Step 4:** `tst_tagscan` passa.
- [ ] **Step 5:** Commit "TagScan: Refazer tudo com um banco novo".

### Task 5: A seção em Configurações → Arquivos

**Files:**
- Create: `MediaPlayer/TagScanSettings.qml` (no `CMakeLists.txt` do módulo)
- Modify: `MediaPlayer/SettingsPanel.qml` (no fim de `page-files`), `MediaPlayer/ScriptBridgeSettings.qml` (só o rótulo do botão segue o `running` compartilhado; nada sai), `i18n/qtmediaplayer_pt_BR.ts`
- Test: `tests/tst_ui_tagscansettings.cpp`, `tests/CMakeLists.txt` (`add_ui_test(tagscansettings …)` com os fontes da Task 3)

**Interfaces:**
- Consumes: as propriedades e invokables das Tasks 3 e 4.
- objectNames: `tagFolderRow` (texto: `folderName` ou "Whole storage"; toque → `chooseFolder()`), `deepScanButton` ("Fetch tags"/"Stop"), `deepScanStatus` ("%1 of %2 files · %3 tagged"; sem chave, mais a linha "No rule34 key: only the tags inside the files"), `redoAllButton` ("Redo all"), `redoAllDialog` com `redoAllYes`/`redoAllNo` (texto: "Start over with a new database? The old one is kept as media.db.bak.").

- [ ] **Step 1: Write the failing tests** (no molde do `tst_ui_thumbsettings`, carregando `TagScanSettings`):
  - `buttonStartsAndStops`: tocar `deepScanButton` → `running` e o texto vira "Stop"; tocar de novo → para.
  - `statusCounts`: com uma pasta de 2 arquivos, o `deepScanStatus` termina em "2 of 2 files · …".
  - `redoAllAsksFirst`: tocar `redoAllButton` abre `redoAllDialog`; `redoAllNo` fecha sem `media.db.bak`; `redoAllYes` cria o `.bak`.
  - `noKeyLineShows`: sem chave, a linha "No rule34 key…" está visível.
- [ ] **Step 2:** falham (o QML não existe).
- [ ] **Step 3:** Implementar o QML com os componentes de Configurações que já existem (`SettingsChoice`/`DialogButton`, o diálogo como os de `SettingsPanel`); traduzir no `.ts`.
- [ ] **Step 4:** `xvfb-run -a build/build-tests/tst_ui_tagscansettings` passa; o qmllint (categoria compiler) limpo.
- [ ] **Step 5:** Commit "Configurações → Arquivos: buscar tags numa pasta e Refazer tudo".

### Task 6: As tags do banco na Info

**Files:**
- Modify: `src/media/info/inforeader.cpp`
- Test: `tests/tst_inforeader.cpp`, `tests/tst_ui_infowindow.cpp`

**Interfaces:**
- Consumes: `MediaDb::instance()->tagsOf({path})`.
- Produces: no `InfoReader::read`, para um arquivo local, `answer.tags` passa a ter também as tags do banco que o arquivo não tem (o par tipo+nome), depois das de dentro do arquivo; sem tags de dentro, o `TagData` é criado só com as do banco; sem `MediaDb`, como hoje.

- [ ] **Step 1: Write the failing tests:**
  - `tst_inforeader::mergesDatabaseTags`: um arquivo com `artist:a` dentro e `artist:a`, `character:b` no banco → a Info mostra `artist:a` uma vez e `character:b`.
  - `tst_ui_infowindow`: a seção de tags da janela mostra o chip `character:b` de um arquivo sem tags dentro.
- [ ] **Step 2:** falham.
- [ ] **Step 3:** Implementar no `read()` (já fora da thread da interface).
- [ ] **Step 4:** os dois passam.
- [ ] **Step 5:** Commit "Info: as tags que o app guardou no banco".

### Task 7: Fechamento

- [ ] `VERSION` +1 no patch (depois do merge da `main`, acima do que o #56 usou); `docs/file-index.md`; uma linha em `src/CLAUDE.md` sobre o modo pasta e o `reset()`.
- [ ] Push no `claude/project-thread-axifd6` (PR #55); Tests, X11 e Build APK verdes (o `gh api …/dispatches` do Build APK no branch).
- [ ] Os prints do X11 de Configurações → Arquivos para o usuário.
