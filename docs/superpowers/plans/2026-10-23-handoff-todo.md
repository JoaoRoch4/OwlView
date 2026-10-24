# Handoff 2026-10-23 (TODO): plano de implementação

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Levar ao app o handoff do Claude Design de 2026-10-23: várias playlists, tela inicial, botão X com painel Settings, Info para imagens, barra para vídeo em pé, e os refinamentos das telas que já existem.

**Architecture:** A lógica nova fica em C++ (regra do projeto: QML só mostra e repassa toques). `PlaylistLibrary` é dona de vários `PlaylistModel` e de `playlists.json`; `MediaIndex` varre as pastas de mídia numa thread; `HomeFeed` monta as listas da tela inicial a partir do índice, das posições salvas e das playlists; `Preferences` guarda as opções do painel Settings em QSettings. O QML novo (`HomeScreen.qml`, `SettingsPanel.qml`, `Toast.qml`, diálogos) só liga essas peças.

**Tech Stack:** Qt 6.12 (Quick, Controls Material, Multimedia), C++23, reflect-cpp + `StateFile` para JSON, Qt Test (novo), GitHub Actions (`build-apk.yml`).

**Spec:** `docs/handoff/2026-10-23-todo/README.md` (medidas, cores, textos, comportamento) e `docs/handoff/2026-10-23-todo/PROMPT.md` (ordem e regras). O protótipo é `docs/handoff/2026-10-23-todo/QtMediaPlayer.dc.html` (`npx serve docs/handoff/2026-10-23-todo`).

## Global Constraints

- Visual: chão `#121212`, superfícies escuras Material, destaque `#9E9E9E`, Roboto; **não aplicar o design system "Industry"**; sem preto puro.
- Tela de referência: 360×760 dp em retrato, 800×360 dp em paisagem; todas as medidas do README são dp.
- Textos em inglês, exatamente como no README (a tradução pt-BR é outro item do TODO); todo texto visível passa por `qsTr`.
- QML só para UI e I/O; decisões, listas, persistência e regras em C++ (expostas como modelos, propriedades, `Q_INVOKABLE`, sinais).
- Estado durável em JSON pelo `StateFile` (reflect-cpp, `rfl::DefaultIfMissing`, escrita fora da thread da interface); QSettings só para preferências pequenas.
- C++: estilo Google (`.clang-format`), `clangd --check` sem diagnóstico, `.clang-tidy` sem avisos novos (nada de `int(x)`: `static_cast`; `if` de duas linhas com chaves; `reinterpret_cast` só com `NOLINT` e motivo).
- Novo QML/ícone listado no `CMakeLists.txt` do módulo (`QML_FILES`/`RESOURCES`); `qmllint` com `MaxWarnings=0`.
- Verificação por tarefa na nuvem: commit com caminhos explícitos, push no `main`, run do `build-apk.yml` verde (APK, `all_qmllint`, testes de host da Tarefa 1); build no celular (`./buildApk.py --max-optimization`) só na Tarefa 16.
- Um commit por tarefa, que marca o item no `TODO.md` e atualiza o `CLAUDE.md` (seção Architecture) com o que mudou.
- Pré-requisito: as correções do clang-tidy (branch do agente e patch `tidy-fixes` da nuvem) já estão no `main` antes da Tarefa 2.

## Review Focus

- **Atualizar a partir de uma playlist só:** quem abre esta versão com o `playlist.json` antigo encontra a mesma lista, o mesmo item atual e as mesmas posições; uma migração interrompida no meio não perde nada (teste na Tarefa 2).
- **Fechar a playlist que está tocando, ou a última:** a última não fecha; fechar a que toca para o player e passa a tocar nada, sem apagar posições de itens que existem em outras playlists (testes nas Tarefas 2 e 3).
- **Renomear, mover ou apagar um arquivo que está em várias playlists:** todas as playlists e as posições seguem o arquivo (teste na Tarefa 3).
- **Tela inicial sem "Acesso a todos os arquivos", ou com milhares de arquivos:** a Home abre na hora com os estados vazios e "Browse storage"; a varredura nunca roda na thread da interface (testes na Tarefa 5).
- **Paisagem (800×360):** Home com as grades de 4–5 colunas, gavetas em tela cheia, cabeçalho reservando 136 dp à direita (print no Xvfb na Tarefa 7 e na 9).

---

### Task 1: Testes de host (Qt Test) na nuvem

**Files:**
- Create: `tests/CMakeLists.txt`, `tests/vcpkg.json`, `tests/vcpkg-configuration.json`, `tests/stubs/thumbservice_stub.cpp`, `tests/tst_playlistmodel.cpp`
- Modify: `.github/workflows/build-apk.yml` (passo "host tests" depois do clang-tidy), `CLAUDE.md` ("Build, install and open": como rodar os testes), `.gitignore` (`build-tests/`)

**Interfaces:**
- Produces: `add_qt_test(<name> <sources...>)` em `tests/CMakeLists.txt` (um executável Qt Test por arquivo, registrado no CTest, já linkado a `Qt6::Core Qt6::Gui Qt6::Test reflectcpp::reflectcpp` e às fontes do app de que precisa); `QStandardPaths::setTestModeEnabled(true)` em todo `initTestCase()`.

- [x] **Step 1: Escrever o teste que prova o arranjo**

```cpp
// tests/tst_playlistmodel.cpp
void TestPlaylistModel::appendThenNextWrapsOnlyWithLoop() {
  PlaylistModel model;
  model.append({QUrl::fromLocalFile("/m/a.mp4"), QUrl::fromLocalFile("/m/b.mp4")});
  model.setCurrentIndex(1);
  QCOMPARE(model.nextIndex(), -1);
  model.setLoop(true);
  QCOMPARE(model.nextIndex(), 0);
}
```

- [x] **Step 2: `tests/CMakeLists.txt` e o manifesto vcpkg próprio** (só `reflectcpp`; `vcpkg-configuration.json` igual ao da raiz), compilando `../src/playlistmodel.cpp`, `../src/statefile.cpp`, `../src/mediakind.cpp` e o stub. O stub define todo membro de `ThumbService` que o moc e as fontes testadas referenciam, com valores neutros (`instance()` → `nullptr`, `imageUrl()` → `QUrl()`).
- [x] **Step 3: Rodar localmente para ver compilar e passar**

Run: `cmake -S tests -B build-tests -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake && cmake --build build-tests -j 3 && ctest --test-dir build-tests --output-on-failure` (no Arch, com o Qt 6 do sistema se houver; senão só na nuvem)
Expected: `100% tests passed`

- [x] **Step 4: Passo "host tests" no workflow** com o Qt desktop que já está instalado (`$QT_HOST_PATH`) e vcpkg `x64-linux`; sem `continue-on-error` (teste falhando = run vermelho = `--cloud` não instala).
- [x] **Step 5: Commit, push e run verde**

```bash
git add tests/ .github/workflows/build-apk.yml CLAUDE.md .gitignore
git commit -m "Host tests: Qt Test on the desktop Qt in the cloud" -- tests .github/workflows/build-apk.yml CLAUDE.md .gitignore
git push origin main   # o run do push basta; ler o passo "host tests"
```

### Task 2: `PlaylistLibrary`, várias playlists em `playlists.json`

**Files:**
- Create: `src/playlistdata.h` (structs salvas), `src/playlistlibrary.h`, `src/playlistlibrary.cpp`, `tests/tst_playlistlibrary.cpp`
- Modify: `src/playlistmodel.h/.cpp` (sem `StateFile` próprio: `snapshot()`, `restore()`, sinal `changed()`), `CMakeLists.txt` (fontes), `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `PlaylistModel` atual.
- Produces:
  - `struct SavedEntry {std::string source; int64_t duration = -1; std::optional<std::string> title; std::optional<double> aspect;}` e `struct SavedPlaylist {std::string name; int current = -1; std::vector<SavedEntry> entries;}` em `playlistdata.h`; `struct SavedLibrary {int version = 1; int shown = 0; int playing = 0; std::vector<SavedPlaylist> playlists;}`.
  - `PlaylistModel`: `SavedPlaylist snapshot() const`, `void restore(const SavedPlaylist&)`, `QString title() const`/`void setTitle(const QString&)` (`Q_PROPERTY title`), sinal `void changed()` em toda mudança que antes chamava `save()`.
  - `class PlaylistLibrary : public QAbstractListModel` (`QML_ELEMENT`), roles `name`, `count`, `durationMs` (soma das conhecidas), `cover` (`ThumbService::imageUrl` do primeiro item), `isPlaying`; `Q_PROPERTY(PlaylistModel* shown …)`, `Q_PROPERTY(int shownIndex …)`, `Q_PROPERTY(PlaylistModel* playing …)`, `Q_PROPERTY(int playingIndex …)`; `Q_INVOKABLE int create()` (nome `"Playlist n"`, o menor `n` livre, devolve a linha), `Q_INVOKABLE bool close(int row)` (false para a última), `Q_INVOKABLE void show(int row)`, `Q_INVOKABLE void setPlaying(int row)`, `Q_INVOKABLE PlaylistModel* at(int row) const`; `bool containsAnywhere(const QUrl&) const`; `void relocateAll(const QUrl& from, const QUrl& to)`; `void removeAll(const QUrl&)`; sinal `playingChanged()`.

- [x] **Step 1: Testes que falham**

```cpp
void migratesTheSinglePlaylistJson();      // playlist.json {current:1, entries:[a,b]} → 1 playlist "Playlist 1", current 1, a e b; playlist.json fica até playlists.json existir
void createNamesTheSmallestFreeNumber();   // com "Playlist 1" e "Playlist 3": create() → "Playlist 2"
void closeRefusesTheLastOne();             // count()==1: QVERIFY(!close(0)); count continua 1
void closingThePlayingOneLeavesNothingPlaying(); // playingIndex vira -1 e playingChanged() é emitido; shownIndex vai para a vizinha
void savesAndRestoresEverything();         // nomes, ordem, current, shown, playing iguais depois de recriar a library no mesmo diretório
void unreadableFileIsSetAside();           // playlists.json inválido → playlists.json.bad, uma playlist vazia "Playlist 1"
```

- [x] **Step 2: Rodar e ver falhar** (`ctest -R playlistlibrary` → falha de compilação: `PlaylistLibrary` não existe)
- [x] **Step 3: Implementar** `playlistdata.h`, as mudanças no `PlaylistModel` e a `PlaylistLibrary` (snapshot de todas as playlists num só `StateFile("playlists.json")`, marcado sujo em todo `changed()`; migração: ler `playlist.json` com o struct antigo, escrever `playlists.json` com `flushAndWait()`, só então apagar o antigo).
- [x] **Step 4: Rodar e ver passar** (`ctest --test-dir build-tests -R playlist --output-on-failure` → todos passam, inclusive `tst_playlistmodel`)
- [x] **Step 5: Commit, push, run verde, item no `TODO.md`**

### Task 3: Ligar a biblioteca ao player e à gaveta (abas de playlist)

**Files:**
- Modify: `src/playersession.h/.cpp` (`Q_PROPERTY(PlaylistLibrary* library …)`; `playlist` segue `library.playing`; `fileMoved`/`fileRemoved`/`forgetRemoved` sobre todas as playlists), `MediaPlayer/Main.qml` (`PlaylistLibrary` no lugar do `PlaylistModel`), `MediaPlayer/PlaylistInfo.qml` (linha de abas), `MediaPlayer/CMakeLists.txt`, `tests/tst_playersession_positions.cpp` (novo)
- Create: `MediaPlayer/PlaylistTabs.qml`

**Interfaces:**
- Consumes: `PlaylistLibrary` (Tarefa 2).
- Produces: `PlayerSession::setLibrary(PlaylistLibrary*)`; `Q_INVOKABLE void PlayerSession::playPlaylist(int row)` (`setPlaying(row)` e toca do item 0; uma vazia só abre a gaveta: sinal `void emptyPlaylistChosen(int row)`); `PlaylistTabs.qml` com `required property PlaylistLibrary library`.

- [x] **Step 1: Testes que falham**

```cpp
void renamingAFileMovesItInEveryPlaylist();      // a.mp4 em P1 e P2; fileMoved(a, c) → P1 e P2 têm c, a posição salva de a está em c
void removingFromOnePlaylistKeepsThePositionIfAnotherHasIt(); // a em P1 e P2; P1.remove(a) → posição de a continua
void deletingAFileForgetsItEverywhere();          // fileRemoved(a) → a sai de P1 e P2 e das posições
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar** no `PlayerSession`; no QML, abas como README §8 "Playlist tabs": chips com nome (13px, maiúsculas), contagem (12px `#9a9a9a`), `EqualizerBars` na que toca, ✕ de 26px (some quando só há uma), `+` no fim (`library.create()`); a lista e o título `Playlist (n)` mostram `library.shown`.
- [x] **Step 4: Rodar e ver passar; `native cmake --build build --target all_qmllint` ou o passo qmllint da nuvem sem avisos**
- [x] **Step 5: Commit, push, run verde**

### Task 4: Posições com a hora em que foram salvas

**Files:**
- Modify: `src/playersession.h/.cpp`, `tests/tst_playersession_positions.cpp` (feito em `src/positionbook.{h,cpp}`, com o repasse `PlayerSession::resumable`, testado em `tests/tst_positionbook.cpp`; `Resumable` também guarda `duration_ms`, para o progresso e o "left" da Tarefa 6)

**Interfaces:**
- Produces: `positions.json` como `std::map<std::string, SavedPosition>` com `struct SavedPosition {int64_t ms = 0; int64_t at = 0;}` (`at` em segundos desde 1970); `struct Resumable {QUrl source; qint64 position_ms; qint64 at;}`; `QList<Resumable> PlayerSession::resumable(int limit) const` (mais recentes primeiro).

- [x] **Step 1: Testes que falham**

```cpp
void readsTheOldPositionsFormat();   // {"file:///m/a.mp4": 61000} → resumable(10) tem a com 61000 ms e at == 0
void resumableIsNewestFirst();       // notas em a (at 100), b (at 300), c (at 200) → b, c, a
void resumableHonoursTheLimit();     // 30 posições, resumable(20).size() == 20
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar** (ler o formato novo; se falhar, o antigo; gravar sempre o novo).
- [x] **Step 4: Rodar e ver passar**
- [x] **Step 5: Commit, push, run verde**

### Task 5: `MediaIndex`, as mídias do aparelho numa thread

**Files:**
- Create: `src/mediaindex.h`, `src/mediaindex.cpp`, `tests/tst_mediaindex.cpp`
- Modify: `CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `mediaKindOf()` (`src/mediakind.h`), `FileBrowser::storagePath()`.
- Produces: `struct IndexedMedia {QUrl source; QString name; QString folder; QDateTime modified; qint64 size; MediaKind kind;}`; `class MediaIndex : public QObject` com `explicit MediaIndex(QStringList roots, QObject* parent = nullptr)`, `void rescan()` (thread própria; uma varredura por vez, uma nova pedida no meio roda depois), `QList<IndexedMedia> media() const` (cópia sob mutex, mais novos primeiro), `bool scanning() const`, sinal `void changed()`. Raízes no Android: Movies, Download, DCIM, Pictures, Music do storage; profundidade máxima 3; pastas ocultas e `Android/` ficam de fora.

- [x] **Step 1: Testes que falham** (em `QTemporaryDir`, `QFile::setFileTime` para as datas)

```cpp
void findsOnlyMediaNewestFirst();     // a.mp4 (ontem), b.txt, c.jpg (hoje) → c, a
void skipsHiddenFoldersAndDepthPastThree(); // .x/a.mp4 e 1/2/3/4/b.mp4 ficam de fora
void missingRootIsEmptyNotAnError();  // raiz inexistente → media() vazio, changed() emitido uma vez
void rescanDoesNotBlockTheCaller();   // rescan() volta em menos de 50 ms com 2000 arquivos; QTRY_VERIFY(!scanning())
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar** com `QDirListing` numa `QThread::create` (o padrão do `DownloadManager`).
- [x] **Step 4: Rodar e ver passar**
- [x] **Step 5: Commit, push, run verde**

### Task 6: `HomeFeed`, as listas da tela inicial

**Files:**
- Create: `src/homefeed.h`, `src/homefeed.cpp`, `tests/tst_homefeed.cpp`
- Modify: `CMakeLists.txt`, `tests/CMakeLists.txt`, `src/main.cpp` (cria o `MediaIndex`) (feito; a `HomeFeed` lê as posições do `PositionBook`, que o `PlayerSession` expõe como `positions`, e não do `PlayerSession`, que não linka nos testes de host; o `MediaIndex` chega por `MediaIndex::instance()`)

**Interfaces:**
- Consumes: `MediaIndex::media()`, `PlayerSession::resumable()`, `PlaylistLibrary`, `ThumbService::facts()`/`imageUrl()`.
- Produces: `class HomeFeed : public QObject` (`QML_ELEMENT`), propriedades `QVariantList continueWatching`, `recentlyAdded`, `recommended`, `folders` (todas `NOTIFY feedChanged`), `bool scanning`; `Q_INVOKABLE QVariantList folder(const QUrl&) const`; `Q_INVOKABLE QVariantList search(const QString&) const`; `Q_INVOKABLE void refresh()` (no máximo uma varredura a cada 30 s). Cada item é um mapa `{source, name, subtitle, thumbnail, aspect, durationMs, progress (0–1, ou -1), isNew}`; cada pasta, `{url, name, count, sizeBytes, isNew}`.
- Regras simples (anotar no `TODO.md` como provisórias, como o PROMPT pede): continuar assistindo = `resumable(20)`, subtítulo `"{mm:ss} left"`; recentes = os 20 mais novos do índice, subtítulo `"Today"`/`"Yesterday"`/`"MMM d"` em inglês, `isNew` nos dois primeiros; recomendados = até 8 arquivos sem posição salva das pastas dos itens de "continuar assistindo", completados pelos mais novos sem posição, subtítulo = nome da pasta; pasta nova = tem arquivo dos últimos 7 dias sem posição salva; busca = nome contém o texto, sem diferenciar caixa, sobre o índice e as entradas de todas as playlists, sem repetir fonte.

- [x] **Step 1: Testes que falham**

```cpp
void subtitlesSayTodayYesterdayOrTheDate(); // agora fixo 2026-10-23 12:00: hoje → "Today", 22/10 → "Yesterday", 21/10 → "Oct 21"
void continueWatchingSaysTimeLeft();     // posição 61 s de 300 s → subtitle "03:59 left", progress ≈ 0.2033
void onlyTheTwoNewestAreNew();           // 5 recentes → isNew true, true, false, false, false
void recommendedSkipsWhatHasAPosition();
void searchFindsAcrossIndexAndPlaylistsOnce(); // a.mp4 no índice e em P1 → um resultado
void emptyIndexGivesEmptyListsNotNulls();      // sem acesso: QVariantList vazias, folders vazia
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar** (o relógio injetável: `void setNowForTesting(QDateTime)`).
- [x] **Step 4: Rodar e ver passar**
- [x] **Step 5: Commit, push, run verde**

### Task 7: `HomeScreen.qml`

**Files:**
- Create: `MediaPlayer/HomeScreen.qml`, `MediaPlayer/HomeTile.qml`, `MediaPlayer/HomeNavBar.qml`, `MediaPlayer/icons/house.svg`, `MediaPlayer/icons/x.svg` (do handoff)
- Modify: `MediaPlayer/Main.qml` (Home por cima do player ao abrir, abaixo só dos diálogos), `MediaPlayer/CMakeLists.txt` (feito, em mais arquivos: `HomeForYou`, `HomeRow`, `HomeGrid`, `HomeFolders`, `HomePlaylists`, `HomeBrowseRow`, `SectionLabel`, `NewBadge`, `CircleButton`; o Back do Android volta do player para a Home, porque o X só chega na Tarefa 8; `PlayerSession::playSource` + `PlaylistLibrary::locate` para um toque na Home não duplicar a entrada)

**Interfaces:**
- Consumes: `HomeFeed`, `PlaylistLibrary`, `PlayerSession::open()`/`playPlaylist()`, `FileBrowserPanel` (abrir em Storage).
- Produces: `HomeScreen.qml` com `property string tab` (`"foryou"`, `"folders"`, `"playlists"`), `function show(tab)`, sinais `mediaChosen(url source)`, `playlistChosen(int row)`, `browseStorage()`; `Main.qml` esconde a Home em `mediaChosen`.

- [x] **Step 1: Montar a Home pelo README §0**, exatamente: barra superior 56 dp (padding `0 4 0 16`, título 22px/500, busca 44×44); modo busca (campo 40 dp `rgba(255,255,255,0.09)`, borda inferior 2 dp branca, "Search all media", "{n} results", "Nothing matches"; 2 colunas, 5 em paisagem); rótulos de seção 13px/500 maiúsculos, `letter-spacing 0.06em`, `#9a9a9a`; `HomeTile` (16:9, raio 6, `#2a2a2a`, chip de duração 20 dp `rgba(0,0,0,0.7)`, NEW 18 dp `#9E9E9E`/`#121212` 10px/700, linha de progresso 3 dp, nome 14px (13 nas grades de pasta) e subtítulo 12px, pressionado opacidade 0.7); For you (linhas horizontais de 200/220 e 150/180 dp, grade 2/4 colunas com gap 16×12); Folders (linhas de 64 dp, ícone 36 dp `#9E9E9E`, nome 16px, contagem 13px, NEW; último "Browse storage" / "Every folder on the phone"; pasta aberta: voltar, "{n} files · {size}", grade 3/5); Playlists (capa 120 dp 16:9, faixa empilhada 4 dp `#3a3a3a` recuada 8, painel direito 42% `rgba(0,0,0,0.72)` com contagem 16px/700 e ícone 18 dp; "{n} items · {total duration}"; caixa tracejada "New playlist"); barra inferior 64 dp `#1b1b1b`, borda `rgba(255,255,255,0.08)`, pílula 56×28 raio 14 `rgba(255,255,255,0.14)` na selecionada, rótulo 12px/500, `#ffffff`/`#9a9a9a`; tocar de novo em Folders volta à lista.
- [x] **Step 2: Ligar no `Main.qml`** (visível ao iniciar; `mediaChosen` → `session.open(source)` e esconde; `playlistChosen` → `session.playPlaylist(row)`; `browseStorage` → gaveta de arquivos em Storage).
- [x] **Step 3: qmllint sem avisos** (`native cmake --build build --target all_qmllint` com `build/` configurado, ou o passo da nuvem)
- [ ] **Step 4: Print no Xvfb em 720×1604 e 1600×720 com `QT_SCALE_FACTOR=2`** (procedimento "UI checks without the phone's screen" do `CLAUDE.md`): For you, Folders, uma pasta aberta, Playlists, busca com e sem resultado. Comparar com o protótipo nas mesmas telas.
- [ ] **Step 5: Commit, push, run verde, item 1 do PROMPT marcado no `TODO.md`**

### Task 8: Botão X, cantos superiores e barra de 5 colunas

**Files:**
- Modify: `MediaPlayer/Main.qml`, `MediaControls/PlaybackControl.qml` (sem o botão Info) (feito; o teste do `close()` ficou no `PlaylistModel`, `noCurrentEntryKeepsThemAll`, porque o `PlayerSession` não linka nos testes de host; a engrenagem entra com o painel na Tarefa 9, e até lá o Info fica em `right:56`; em retrato os botões do canto somem com uma gaveta aberta, porque o cabeçalho da playlist não tem 136 dp sobrando), `MediaPlayer/FileBrowserPanel.qml` e `MediaPlayer/PlaylistInfo.qml` (reservar 136 dp à direita quando o cabeçalho divide a borda com os botões), `src/playersession.h/.cpp`, `tests/tst_playersession_positions.cpp`

**Interfaces:**
- Produces: `Q_INVOKABLE void PlayerSession::close()` (anota e salva a posição, para o player, esvazia a fonte e a imagem, `playing->setCurrentIndex(-1)` sem tirar itens); `PlaylistModel::setCurrentIndex(-1)` aceito.

- [x] **Step 1: Teste que falha**

```cpp
void closeKeepsTheEntriesAndThePosition(); // tocando a em 61 s; close() → count igual, currentIndex -1, posição de a == 61000
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar** `close()`; no QML, README §1: X em `right:8`, engrenagem em `right:56`, Info em `right:104`, todos `top:8`, círculos 44×44 com ícone 22 dp (X 24 dp), ativo `rgba(255,255,255,0.14)`, somem com os controles; X → `session.close()` e Home na aba Folders. Barra de baixo em retrato com 5 colunas iguais de 52 dp: Menu · velocidade · volume · tela cheia · playlist. Botões de ícone pressionados (`BarButton`, `HeaderButton` e os três de cima) com o destaque radial `rgba(255,255,255,0.12)` em círculo (closest-side).
- [ ] **Step 4: Rodar e ver passar; qmllint; print no Xvfb em retrato e paisagem**
- [ ] **Step 5: Commit, push, run verde, item 2 do PROMPT marcado**

### Task 9: `Preferences` e o painel Settings

**Files:**
- Create: `src/preferences.h`, `src/preferences.cpp`, `MediaPlayer/SettingsPanel.qml`, `tests/tst_preferences.cpp`
- Modify: `Config/Config.qml` (`menuHoldSeconds` passa a ler `Preferences.holdSeconds`) (feito de outro jeito: o módulo `Config` não pode importar o do app, então os quatro usos leem `Preferences.holdSeconds` direto e `menuHoldSeconds` saiu; `notOfferingSkipsTheReducePrompt` não entrou, porque o `ReduceManager` não linka nos testes de host: o `shouldAsk` só lê `Preferences::instance()`; a engrenagem entrou aqui, e o Info foi para `right:104`), `src/playersession.cpp` (`keepScreenOn`, `resume`), `src/reducemanager.h/.cpp` e `MediaPlayer/ReducePrompt.qml` (`offerReduce`, destino), `MediaPlayer/Main.qml`, `MediaPlayer/CMakeLists.txt`, `CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces: `class Preferences : public QObject` (`QML_ELEMENT QML_SINGLETON`), cada uma com `NOTIFY` próprio e guardada em QSettings `prefs/<nome>`: `bool resume` (true), `bool keepScreenOn` (true), `double holdSeconds` (0.6; aceita só 0.4, 0.6, 1.0), `bool offerReduce` (true), `ReduceDestination reduceDestination` (`AskEachTime` padrão, `Beside`, `Replace`, `OwnFolder`), `QString language` (`"en"`; `"pt_BR"`). O `main.cpp` cria a única instância antes do engine; `static Preferences* instance()` a entrega ao C++ e `static Preferences* create(QQmlEngine*, QJSEngine*)` ao QML (`QJSEngine::setObjectOwnership(…, CppOwnership)`), como o `ThumbService` faz com o C++. Velocidade, "Show hidden files" e qualidade de download continuam em `PlaybackControl`, `FileBrowser::showHidden` e `DownloadManager::quality`; o painel só liga a eles.

- [x] **Step 1: Testes que falham**

```cpp
void defaultsMatchTheHandoff();          // resume, keepScreenOn, offerReduce true; holdSeconds 0.6; AskEachTime; "en"
void holdSecondsRejectsOtherValues();    // setHoldSeconds(0.5) → continua 0.6, sem sinal
void valuesSurviveARestart();            // muda tudo, novo objeto no mesmo QSettings → mesmos valores
void notOfferingSkipsTheReducePrompt();  // offerReduce false → ReduceManager::shouldAsk(heavy) == false
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar** a classe e os consumidores; `SettingsPanel.qml` pelo README §5 (cartão `right:5, top:56`, 90% da largura, fundo `rgba(18,18,23,0.94)`, raio 16, a sombra dada; título 18px em 56 dp; seções Playback, Files, Downloads, Conversions, Language com os textos exatos do README; toggle 36×20, trilho 14 dp raio 7, bolinha 20 dp, 0.15 s; linha de escolha que abre opções em rádio de 40 dp). Settings e Info se excluem, e abrir qualquer um fecha as gavetas. O idioma só é guardado; o `QTranslator` entra com o item de tradução (anotar no `TODO.md`).
- [ ] **Step 4: Rodar e ver passar; qmllint; print no Xvfb do painel com uma escolha aberta**
- [ ] **Step 5: Commit, push, run verde**

### Task 10: Info para imagens e o novo cartão Info

**Files:**
- Modify: `src/mediainfo.h/.cpp` (seções quando `PlayerSession::image` não está vazia) (feito com `imageSections()` livre em `src/imageinfo.{h,cpp}`, sem Qt Multimedia, para o teste de host; a seção Rendering continua vindo do `MediaInfo`, que tem a janela; teste em `tests/tst_imageinfo.cpp`), `MediaPlayer/SettingsInfo.qml` (geometria do README §6), `MediaPlayer/MetadataInfo.qml` ("Copy all", "Copied", rótulo 36%), `tests/tst_mediainfo_image.cpp` (novo)

**Interfaces:**
- Produces: `static QVariantList MediaInfo::imageSections(const QUrl& image, bool animated)` com as seções `File` (Name, Format, Size, Folder), `Picture` (Resolution, Orientation, Animated) e `Rendering`.

- [x] **Step 1: Testes que falham** (PNG 640×480 gerado no `QTemporaryDir`)

```cpp
void imageSectionsNameTheFileAndPicture(); // títulos "File", "Picture", "Rendering"; Resolution "640 × 480"; Animated "No"; Format "PNG"
void exifRotatedPhotoSaysAsTaken();         // JPEG com Orientation 6 → Orientation "As taken (EXIF)", Resolution com a largura e a altura já viradas
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar**; cartão Info com fundo `rgba(18,18,23,0.72)`, abaixo dos controles na ordem z, título `Info`, "Copied" por 1,5 s, "Copy all" 36 dp raio 18, tocar numa linha copia.
- [ ] **Step 4: Rodar e ver passar; qmllint; print no Xvfb com uma foto e com um vídeo**
- [ ] **Step 5: Commit, push, run verde, item "Aba Info para imagens" marcado**

### Task 11: Barra para vídeo em pé

**Files:**
- Modify: `MediaPlayer/Main.qml`

**Interfaces:**
- Consumes: `PlayerSession.videoWide`, `compactControls`, `pokeControls()`. (Feito com `PlayerSession.videoTall`, novo: "não deitado" incluiria a forma ainda desconhecida e a barra pularia ao abrir cada vídeo.)

- [x] **Step 1: Implementar** README §3: com vídeo em pé, a imagem ocupa a altura toda e os controles ficam por cima; uma faixa `#121212` atrás deles aparece e some junto (a mesma animação de 1 s de `hideControls`/`showControls`). Vídeo deitado e sem mídia continuam como hoje.
- [ ] **Step 2: qmllint; print no Xvfb com um vídeo 1080×1920 (controles visíveis e escondidos) e um 1920×1080**
- [ ] **Step 3: Commit, push, run verde; item "Vídeos em pé" do `TODO.md` marcado**

### Task 12: Diálogos, toast e menu do item

**Files:**
- Create: `MediaPlayer/Toast.qml`, `MediaPlayer/ConfirmDialog.qml`, `MediaPlayer/RenameDialog.qml`
- Modify: `MediaPlayer/ItemActions.qml`, `MediaPlayer/SmoothMenu.qml` (feito; a base `AppDialog.qml`, `DialogButton.qml` e `OutlinedField.qml` entraram para os diálogos não repetirem cartão e botões; a ordem do `actionsFor` já era a do §11, só o "Reduce to 1080p" passou a exigir vídeo medido e pesado, `ReduceManager::knownHeavy`), `MediaPlayer/UrlPopup.qml`, `MediaPlayer/PlaylistInfo.qml` (limpar a playlist), `src/fileactions.cpp` (item "Reduce to 1080p" só para vídeo pesado, a ordem do README §11), `MediaPlayer/CMakeLists.txt`

**Interfaces:**
- Produces: `Toast.qml` com `function show(text)` (dentro do painel, `bottom:20`, recuo 12, `rgba(0,0,0,0.8)`, raio 8, 14px, 2,6–3,2 s conforme o tamanho do texto); `ConfirmDialog.qml` com `question`, `confirmText`, sinal `confirmed()`; `RenameDialog.qml` com `name`, sinal `renamed(string)`.

- [x] **Step 1: Implementar** pelo README §11, §16 e §17: menu 280 dp `#424242`, raio 4, cabeçalho com o nome 16px bold `rgba(255,255,255,0.38)` e divisor, itens de 48 dp com coluna de ícone de 56; vibração ao abrir; confirmar com botão `#d32f2f` (pressionado `#b71c1c`); renomear com campo contornado de 56 dp (2 dp `#9E9E9E`) e Enter; "Open a link" com "That is not a link." em `#FF6B6B`; "Clear the playlist?".
- [x] **Step 2: Ordem dos itens conferida com o README §11** nos três casos (navegador, playlist, link): conferir lendo `FileActions::actionsFor` e o protótipo.
- [ ] **Step 3: qmllint; print no Xvfb do menu num vídeo, do confirmar e do renomear**
- [ ] **Step 4: Commit, push, run verde; item "Menu de contexto" do `TODO.md` atualizado**

### Task 13: Gavetas: adicionar pasta, prévia de cenas, miniaturas de links

**Files:**
- Modify: `MediaPlayer/FileBrowserPanel.qml`, `MediaPlayer/FolderRow.qml` (feito; o teste ficou em `tests/tst_foldermedia.cpp`, sobre `mediaInFolder()` tirado do `PlayerSession`, que não linka nos testes de host; a vista continua com as três do usuário, Masonry, Fileira dupla e Lista, e não as quatro do README; o selo `mp4` dos links veio do `PlaylistModel`), `MediaPlayer/SceneThumbnail.qml`, `MediaPlayer/MediaTile.qml`, `MediaPlayer/MediaLine.qml`, `MediaPlayer/PlaylistInfo.qml`, `MediaPlayer/HeaderButton.qml`, `src/playersession.h/.cpp`

**Interfaces:**
- Consumes: `Toast.qml` (Tarefa 12), `PlaylistLibrary.shown`.
- Produces: `PlayerSession::addFolder` emite `void folderAdded(const QUrl& folder, int count, const QString& playlistName)` ao terminar (para o spinner virar ✓ e o toast).

- [x] **Step 1: Teste que falha** (`tst_playersession_positions.cpp` ou novo `tst_addfolder.cpp`)

```cpp
void addFolderReportsHowManyCameIn(); // pasta com 3 vídeos e 1 txt → folderAdded(pasta, 3, "Playlist 1")
```

- [x] **Step 2: Rodar e ver falhar**
- [x] **Step 3: Implementar** README §8–§10 e §15. Gavetas: retrato 90% com raio `0 16 16 0` / `16 0 0 16`, fundo `rgba(18,18,23,0.94)` e as sombras dadas; paisagem em tela cheia `#121217`; `translateX ±105% → 0` em 250 ms `cubic-bezier(0.215,0.61,0.355,1)` (`Easing.Bezier`); padding `6 12 12` / `6 20 0`, filhos a 6 dp; cabeçalho de 36 dp com botões de 32 a 24 dp e ícone 20 dp (`#ffffff`, `#9a9a9a` inativo, 0.45 desabilitado), aba ativa `rgba(255,255,255,0.08)`, a ordem dos botões do README; chips de lugares de 30 dp (Storage, Movies, Download, Pictures, Music, DCIM, Termux), o escolhido `rgba(255,255,255,0.14)`; vista em ciclo large → medium → small → list com as alturas do README; anel branco de 2 dp no item atual. Adicionar pasta: `+` → spinner de 20 dp (borda 2,5, `#9E9E9E` em cima e à direita, 0,9 s) → `✓`; toast `{n} files from {Folder} added to "{Playlist}"`; "Add folder" do cabeçalho da playlist abre o navegador em Movies com `Tap + on a folder to add it to "{Playlist}"`; badges de 14 dp nas abas; chip de tempo (11px) e linha de 3 dp na prévia de cenas; links com miniatura, chip de duração e selo `mp4`; textos de lista vazia exatos.
- [ ] **Step 4: Rodar e ver passar; qmllint; print no Xvfb (pasta adicionando, prévia de cenas, playlist em Medium com um link)**
- [ ] **Step 5: Commit, push, run verde; itens "Adicionar pasta" e "Prévia de cenas" do `TODO.md` atualizados**

### Task 14: Downloads, Conversões e a pergunta de 1080p

**Files:**
- Modify: `MediaPlayer/DownloadsView.qml`, `MediaPlayer/ReductionsView.qml` (feito; as duas abas já seguiam o §13–14, salvo "Done · …" e "0:44 left" no `DownloadManager`; a pausa enquanto a pergunta está aberta ficou no `PlayerSession`, `continueAfterPrompt()`, porque um seek de retomada chamaria `play()` por cima de uma pausa feita no QML), `MediaPlayer/ReducePrompt.qml`, `src/reducemanager.cpp` (textos do detalhe), `src/downloadmanager.cpp` (textos do detalhe)

**Interfaces:**
- Consumes: `Preferences.reduceDestination` e `offerReduce` (Tarefa 9), `Toast.qml`.

- [x] **Step 1: Implementar** README §12–§14 com os textos exatos. Abrir um vídeo pesado **pausa** o player enquanto a pergunta está aberta ("Play it as it is" toca e não pergunta mais por aquele arquivo). Títulos e corpo da pergunta, "Where should the copy go?" com as três pílulas (40 dp, raio 20) ou só a escolhida nas Settings, botões "Play it as it is" / "Keep it as it is" / "Cancel"; linhas de conversão de 64 dp com miniatura 72×44, barra de 4 dp e os detalhes `37% · 0.61× · 11 min left` / `Waiting` / `3840 × 2160, 60 fps → 1920 × 1080` / `Cancelled` / erro em `#FF6B6B`; lista vazia com o texto do README; Downloads com o campo de link (pasta dentro, botão 40×40), "That isn't a link." em `#ff8a80`, qualidade em menu `#424242` de 44 dp, rodapé, miniaturas grandes (200 dp no modo Large), detalhes `42% of 312.4MiB · 4.12MiB/s · 0:44 left` / `Waiting` (opacidade 0.55) / `Done · 48.2 MB`.
- [ ] **Step 2: qmllint; print no Xvfb das duas abas com itens em cada estado** (o `yt-dlp` falso de `build-termux/testmedia/bin` para os downloads)
- [ ] **Step 3: Commit, push, run verde; itens "Reduzir vídeos", "Downloads" do `TODO.md` atualizados**

### Task 15: Sobreposições do player

**Files:**
- Modify: `MediaPlayer/Main.qml` (bolha da barra), `MediaControls/PlaybackSeekControl.qml` (feito; a barra, a bolha e os dois popups já seguiam o §1–7 desde o redesenho de 2026-10-18, salvo o tempo da bolha em 14 dp; o que faltava era manter os controles com algo aberto, `holdControls`), `MediaControls/PlaybackRateControl.qml`, `MediaControls/AudioControl.qml`, `MediaControls/CustomSlider.qml`

- [x] **Step 1: Implementar** README §1, §2, §4 e §7: barra compacta de 40 dp (trilho 10 dp raio 5 `rgba(158,158,158,0.25)`, recuo 6, bolinha branca 20 dp, tempos 13px bold); paisagem com `posição — trilho — duração` 14px bold e o grupo da direita (mudo, volume horizontal de 76 dp); bolha de 168 dp raio 8 `rgba(0,0,0,0.8)` com quadro 160×90 e tempo 14px bold, presa às bordas, 48 dp acima da barra em retrato e 44 em paisagem; velocidade em lista de 96 dp `#2b2b2b` raio 4 com linhas de 40 dp; volume vertical 56×200 `rgba(18,18,23,0.95)` raio 12 em `bottom:56`; os controles ficam visíveis enquanto algum painel, popup ou menu está aberto, ou durante a busca.
- [ ] **Step 2: qmllint; print no Xvfb arrastando a barra perto de cada borda, e com os dois popups abertos**
- [ ] **Step 3: Commit, push, run verde**

### Task 16: Build no celular e conferência final

**Files:**
- Modify: `TODO.md` (o que foi conferido no celular), `CLAUDE.md` (o que foi conferido)

- [ ] **Step 1: `./buildApk.py --max-optimization`** (pelo usuário ou com a autorização dele; checar temperatura e memória antes, como o `CLAUDE.md` manda)
- [ ] **Step 2: Conferir no celular, em retrato e paisagem:** atualização com a playlist antiga (Review Focus 1), Home ao abrir, tocar da Home, X, Settings mudando o tempo do toque, várias playlists, Info de foto, vídeo em pé, adicionar pasta, um download e uma conversão
- [ ] **Step 3: `native clang-tidy --quiet -p build src/haptics.cpp`** depois do build (a prova do PCH que libera o `MEDIAPLAYER_TIDY_ON_BUILD`)
- [ ] **Step 4: Commit do `TODO.md` e do `CLAUDE.md` com o que foi visto no celular**
